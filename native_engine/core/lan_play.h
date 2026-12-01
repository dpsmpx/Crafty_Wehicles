#pragma once
#include "lan_session.h"
#include "convoy_session.h"
#include <random>
namespace cv::play {
class LanPlay {
    // Winsock lifetime extends beyond the listener and client sockets.
    std::unique_ptr<net::SocketRuntime> runtime_;
    std::optional<net::LanHost> server_;
    net::LanClient client_;
    Ground ground_;
    core::FixedStep clock_;
    PartId cab_{};
    bool hosting_{},terrain_ready_{};
    std::uint16_t port_{};
    double since_input_{1},snapshot_age_{},connecting_time_{};
    std::optional<std::uint64_t> snapshot_tick_;
    LanPlay(std::unique_ptr<net::SocketRuntime> runtime,std::optional<net::LanHost> server,net::LanClient client,PartId cab,std::uint16_t port)
        :runtime_(std::move(runtime)),server_(std::move(server)),client_(std::move(client)),cab_(cab),hosting_(server_.has_value()),port_(port){}
    static PartId cab(const frame::Design& d){
        for(const auto& p:d.blocks.parts)if(p.kind=="cab")return p.id;
        return 0;
    }
    void disconnect(){client_.close();server_.reset();}
    void receive(){
        if(!client_.poll()){disconnect();return;}
        if(!terrain_ready_&&client_.greeting()){
            auto g=maps::ground(client_.greeting()->map);
            if(!g){disconnect();return;}
            ground_=std::move(*g);terrain_ready_=true;
        }
        if(client_.replica()&&client_.replica()->current()){
            const auto tick=client_.replica()->current()->tick;
            if(snapshot_tick_!=tick){snapshot_tick_=tick;snapshot_age_=0;}
        }
    }
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    static std::optional<LanPlay> host(const frame::Design& design,std::uint16_t port,std::string_view bind="127.0.0.1",bool cooperative=false,unsigned capacity=8,const maps::Definition* selected_map=nullptr,bool discover=false){
        const auto map=selected_map?*selected_map:cooperative?convoy_yard():match_yard();
        if(!cab(design)||!Vehicle::create_hybrid(design)||!maps::admission(map,design).empty())return std::nullopt;
        auto runtime=std::make_unique<net::SocketRuntime>();if(!runtime->ready())return std::nullopt;
        std::random_device random;
        const auto epoch=(std::uint64_t(random())<<32)^std::uint64_t(random())^
            static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        auto server=net::LanHost::create(map,epoch?epoch:1,bind,port,cooperative,capacity,selected_map!=nullptr);
        if(!server||!server->port())return std::nullopt;
        const auto actual=*server->port();
        if(discover)server->enable_discovery(bind);
        auto client=net::LanClient::connect("127.0.0.1",actual,design);
        if(!client)return std::nullopt;
        LanPlay p(std::move(runtime),std::move(server),std::move(*client),cab(design),actual);
        p.camera.distance=14;p.camera.pitch=0.48;p.camera.yaw=std::acos(-1.0);return p;
    }
    static std::optional<LanPlay> join(const frame::Design& design,std::string_view ip,std::uint16_t port){
        if(!cab(design)||!Vehicle::create_hybrid(design))return std::nullopt;
        auto runtime=std::make_unique<net::SocketRuntime>();if(!runtime->ready())return std::nullopt;
        auto client=net::LanClient::connect(ip,port,design);if(!client)return std::nullopt;
        LanPlay p(std::move(runtime),{},std::move(*client),cab(design),port);
        p.camera.distance=14;p.camera.pitch=0.48;p.camera.yaw=std::acos(-1.0);return p;
    }
    const Ground& ground()const{return ground_;}
    bool terrain_ready()const{return terrain_ready_;}
    bool connected()const{return client_.open()&&client_.greeting().has_value()&&snapshot_tick_.has_value();}
    bool hosting()const{return hosting_;}
    bool discoverable()const{return server_&&server_->discovery_endpoint().has_value();}
    std::uint16_t port()const{return port_;}
    PlayerId player()const{return client_.greeting()?client_.greeting()->player:0;}
    std::uint64_t snapshot_tick()const{return snapshot_tick_.value_or(0);}
    std::size_t shapes()const{return client_.replica()&&client_.replica()->current()?client_.replica()->current()->scene.instances.size():0;}
    const char* status()const{return !client_.open()?"disconnected":client_.resyncing()?"resynchronizing":connected()?"connected":"connecting";}
    const std::optional<net::Modules>& modules()const{return client_.modules();}
    const std::optional<net::CargoProgress>& cargo()const{return client_.cargo();}
    const std::optional<net::Roster>& roster()const{return client_.roster();}
    const net::LinkTelemetry& telemetry()const{return client_.telemetry();}
    std::uint64_t keyframes()const{return client_.keyframes();}
    std::uint64_t deltas()const{return client_.deltas();}
    std::uint64_t state_bytes()const{return client_.state_bytes();}
    std::uint64_t recoveries()const{return client_.recoveries();}
    std::uint64_t host_state_bytes()const{return server_?server_->state_bytes():0;}
    std::uint64_t host_full_equivalent()const{return server_?server_->full_equivalent_bytes():0;}
    std::size_t pending_bytes()const{return client_.pending_bytes();}
    std::uint64_t replaced_inputs()const{return client_.replaced_inputs();}
    std::uint64_t replaced_snapshots()const{return server_?server_->replaced_snapshots():0;}
    std::size_t host_peak_pending()const{return server_?server_->peak_pending():0;}
    std::uint64_t slow_disconnects()const{return server_?server_->slow_disconnects():0;}
    const std::optional<net::Receipt>& receipt()const{return client_.receipt();}
    std::string command(std::string_view action,std::string_view payload={}){
        if(action=="equipment_list"){
            std::string out="EQUIPMENT\n";
            if(modules())for(const auto& m:modules()->entries){
                const char* type=m.kind==net::ModuleKind::winch?"winch":m.kind==net::ModuleKind::gripper?"gripper":m.kind==net::ModuleKind::servo?"servo":"piston";
                out+=std::to_string(m.part)+"\t"+type+"\n";
            }
            return out;
        }
        using A=net::EquipmentAction;
        if(!connected())return "LAN not connected";
        if(client_.resyncing())return "LAN resynchronizing";
        if(action=="shift_up"||action=="shift_down")return client_.equipment(action=="shift_up"?A::shift_up:A::shift_down,0)?"Request queued":"Request failed";
        const std::map<std::string_view,A> actions{{"winch_attach",A::attach},{"winch_release",A::release},{"winch_in",A::reel_in},{"winch_out",A::reel_out},{"winch_stop",A::reel_stop},
            {"grip_close",A::grip_close},{"grip_open",A::grip_open},{"mechanism_min",A::mechanism_min},{"mechanism_mid",A::mechanism_mid},{"mechanism_max",A::mechanism_max},{"mechanism_hold",A::mechanism_hold}};
        const auto it=actions.find(action);
        if(it==actions.end())return "Command unavailable in LAN";
        json::Value value;int part=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,part))return "Select equipment";
        return client_.equipment(it->second,static_cast<PartId>(part))?"Request queued; check host receipt":"Request failed";
    }
    void resume(){clock_.reset_phase();since_input_=1;}
    void suspend(){disconnect();}
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input){
        if(!std::isfinite(input.throttle)||!std::isfinite(input.steer)||std::abs(input.throttle)>1||std::abs(input.steer)>1)return std::nullopt;
        const double seconds=std::max(0.0,std::chrono::duration<double>(elapsed).count());
        since_input_+=seconds;snapshot_age_+=seconds;connecting_time_+=seconds;
        const auto before=clock_.dropped_ticks();
        unsigned ticks=0;
        if(client_.open()){
            receive();
            if(client_.open()&&client_.greeting()&&!client_.resyncing()&&since_input_>=0.05){
                if(!client_.input(input))disconnect();
                since_input_=0;
            }
            if(server_){
                const auto n=clock_.advance(elapsed);
                for(unsigned i=0;i<n;++i){
                    if(!server_->tick()){disconnect();break;}
                    ++ticks;
                }
            }
            if(client_.open())receive();
            if((!connected()&&connecting_time_>5)||(connected()&&snapshot_age_>5))disconnect();
        }
        const auto gap=client_.replica()?client_.replica()->interval_ticks():0;
        const double interval=gap?double(gap)/120:0.05;
        const double alpha=std::clamp(snapshot_age_/interval,0.0,1.0);
        render::Scene scene;
        if(client_.replica())scene=client_.replica()->scene(alpha);
        for(const auto& i:scene.instances)if(i.key.player==player()&&i.key.kind==render::Kind::part&&i.key.id==cab_){
            camera.target=i.shape.center+Vec3{0,0.3,0};break;
        }
        auto batches=render::scene_batches(scene,spring_style);
        if(client_.open()&&cargo()&&cargo()->result==maps::Result::running&&client_.greeting()&&cargo()->completed<cargo()->total){
            const auto& goal=client_.greeting()->map.goals[cargo()->completed];
            const Vec3 point{goal.center.x,ground_.sample(goal.center).height+0.07,goal.center.z};
            const double radius=goal.radius;
            const std::array<Vec3,4> corners{point+Vec3{-radius,0,-radius},point+Vec3{radius,0,-radius},point+Vec3{radius,0,radius},point+Vec3{-radius,0,radius}};
            for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.04,{0.25,0.85,0.35});
        }
        return Frame{ticks,static_cast<unsigned>(std::min<std::uint64_t>(clock_.dropped_ticks()-before,UINT32_MAX)),alpha,std::move(batches)};
    }
};
}
