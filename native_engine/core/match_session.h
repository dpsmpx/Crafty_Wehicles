#pragma once
#include "play_session.h"
#include "arena_scene.h"
#include "engineering_presets.h"
namespace cv::play {
using namespace cv::physics;
enum class MatchMode {duel,teams,service_duel};
enum class MatchResult {running,win,loss,draw};
struct MatchStats {
    std::uint64_t ticks{},activations{},contacts{},damage_received{};
    unsigned friendly_alive{},enemy_alive{};
    MatchResult result=MatchResult::running;
    unsigned credits{},service_actions{};
    double restored{};
};
inline MatchResult match_result(unsigned friendly,unsigned enemy,bool timeout){
    if(friendly==0&&enemy==0)return MatchResult::draw;
    if(enemy==0)return MatchResult::win;
    if(friendly==0)return MatchResult::loss;
    if(!timeout)return MatchResult::running;
    if(friendly==enemy)return MatchResult::draw;
    return friendly>enemy?MatchResult::win:MatchResult::loss;
}
inline maps::Definition match_yard(){
    maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
    d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::asphalt);
    // Closed, simple arcade course with space for large hybrid drafts.
    d.objects={{{1000,PropKind::platform,{-32,1,0},{0.5,1,32},100,{}},true},
               {{1001,PropKind::platform,{32,1,0},{0.5,1,32},100,{}},true},
               {{1002,PropKind::platform,{0,1,-32},{31,1,0.5},100,{}},true},
               {{1003,PropKind::platform,{0,1,32},{31,1,0.5},100,{}},true}};
    return d;
}
// A deliberately simple fictional arcade controller. It only emits normal
// driver input, cannot teleport, repair, change charge or bypass cooldown.
inline DriverInput bot_drive(const Vehicle& v,Vec3 destination){
    if(!v.cab_operational()||!finite(destination))return {0,0,true};
    const auto& b=v.body();auto delta=destination-b.pose().center;delta.y=0;
    const auto length=norm(delta);if(length<3)return {0,0,true};
    auto f=rotate(b.pose().rotation,{0,0,1});f.y=0;
    if(norm(f)<1e-6)return {0,0,true};
    f=f/norm(f);delta=delta/length;
    const Vec3 right{f.z,0,-f.x};
    const double turn=std::atan2(dot(delta,right),dot(delta,f));
    const auto throttle=std::abs(turn)>1.2?0.35:0.65;
    return {throttle,std::clamp(turn*1.5,-1.0,1.0),false};
}
class MatchSession {
    Arena arena_;
    MatchMode mode_;
    core::FixedStep clock_;
    std::optional<VehicleReport> report_;
    MatchStats stats_;
    unsigned group_=1;
    static constexpr Vec3 station_{0,1,-12};
    bool guide_=true;
    std::uint64_t limit_ticks_=120*180;
    explicit MatchSession(Arena arena,MatchMode mode):arena_(std::move(arena)),mode_(mode){}
    unsigned team(PlayerId id)const{return id==1||id==3?1u:2u;}
    void count_alive(){
        stats_.friendly_alive=stats_.enemy_alive=0;
        for(const auto& [id,v]:arena_.vehicles())if(v.cab_operational()){
            if(team(id)==1)++stats_.friendly_alive;else ++stats_.enemy_alive;
        }
    }
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    static std::optional<MatchSession> create(const frame::Design& player,MatchMode mode,unsigned seconds=180){
        if(seconds<1||seconds>600)return std::nullopt;
        auto map=match_yard();auto arena=Arena::create(map);
        auto bot=engineering::preset("pulse_rover");
        if(!arena||!bot||!arena->spawn(1,player,{0,1,-12})||!arena->spawn(2,*bot,{0,1,12}))return std::nullopt;
        if(mode==MatchMode::teams&&(!arena->spawn(3,*bot,{-12,1,-8})||!arena->spawn(4,*bot,{12,1,8})))return std::nullopt;
        MatchSession m(std::move(*arena),mode);
        for(const auto& [id,v]:m.arena_.vehicles()){(void)v;if(!m.arena_.set_team(id,m.team(id)))return std::nullopt;}
        m.limit_ticks_=std::uint64_t(seconds)*120;m.count_alive();
        if(mode==MatchMode::service_duel)m.stats_.credits=100;
        m.camera.distance=14;m.camera.pitch=0.48;m.camera.yaw=std::acos(-1.0);
        return m;
    }
    const Arena& arena()const{return arena_;}
    const Vehicle& vehicle()const{return *arena_.vehicle(1);}
    const Ground& ground()const{return arena_.ground();}
    const std::optional<VehicleReport>& report()const{return report_;}
    const MatchStats& stats()const{return stats_;}
    MatchMode mode()const{return mode_;}
    unsigned selected_group()const{return group_;}
    double remaining()const{return double(limit_ticks_-std::min(limit_ticks_,stats_.ticks))/120;}
    const char* status()const{
        switch(stats_.result){case MatchResult::win:return "WIN";case MatchResult::loss:return "LOSS";case MatchResult::draw:return "DRAW";default:return "running";}
    }
    bool service_enabled()const{return mode_==MatchMode::service_duel;}
    const char* mode_name()const{
        switch(mode_){case MatchMode::teams:return "Team match";case MatchMode::service_duel:return "Service duel";default:return "Duel";}
    }
    void resume(){clock_.reset_phase();}
    bool tick(DriverInput human){
        if(stats_.result!=MatchResult::running)return true;
        if(!std::isfinite(human.throttle)||!std::isfinite(human.steer)||std::abs(human.throttle)>1||std::abs(human.steer)>1)return false;
        std::map<PlayerId,DriverInput> input{{1,vehicle().cab_operational()?human:DriverInput{0,0,true}}};
        // NPCs drive to successive waypoints in the small arcade arena.
        // Periodic activation uses exactly the same group request as a player.
        constexpr std::array<Vec3,4> route{{{-15,0,-15},{15,0,-15},{15,0,15},{-15,0,15}}};
        for(const auto& [id,v]:arena_.vehicles())if(id!=1){
            const auto waypoint=route[(stats_.ticks/480+id)%route.size()];
            input.emplace(id,bot_drive(v,waypoint));
            if(v.cab_operational()&&(stats_.ticks+id*31)%120==0)arena_.fire_group(id,1);
        }
        auto r=arena_.step(input);if(!r)return false;
        ++stats_.ticks;
        report_=std::move(r->vehicles.at(1));report_->world=std::move(r->world);
        stats_.activations+=report_->pulse_activations;stats_.contacts+=report_->pulse_hits;stats_.damage_received+=report_->damage_events;
        count_alive();
        stats_.result=match_result(stats_.friendly_alive,stats_.enemy_alive,stats_.ticks>=limit_ticks_);
        return true;
    }
    std::string command(std::string_view action,std::string_view payload={}){
        if(action=="match_result"){
            if(stats_.result==MatchResult::running)return "Finish the match first";
            return std::string("MATCH RESULT\n")+status()+"\t"+std::to_string(stats_.ticks)+"\t"+
                std::to_string(stats_.activations)+"\t"+std::to_string(stats_.contacts)+"\t"+
                std::to_string(stats_.service_actions);
        }
        if(action=="equipment_list"){
            std::string out="EQUIPMENT\n";
            for(const auto& w:vehicle().weapon_states())if(w.available)
                out+=std::to_string(w.part)+"\t"+(w.turret?"pulse turret":"pulse")+"\n";
            return out;
        }
        if(action=="weapon_guide"){guide_=!guide_;return guide_?"Direction guide ON":"Direction guide OFF";}
        if(stats_.result!=MatchResult::running)return "Match finished; return to EDIT to restart";
        if(action=="match_service"){
            if(!service_enabled())return "Service mode not enabled";
            if(stats_.credits==0)return "No service credits";
            const auto restored=arena_.service(1,station_,std::min(25.0,double(stats_.credits)));
            if(restored<=0)return "Stop on the green service pad with damaged attached parts";
            const auto cost=static_cast<unsigned>(std::ceil(restored));
            stats_.credits-=std::min(cost,stats_.credits);stats_.restored+=restored;++stats_.service_actions;
            return "Service completed; credits "+std::to_string(stats_.credits);
        }
        if(action=="weapon_selected")return arena_.fire_group(1,group_)?"Pulse requested":"No available group";
        if(action=="weapon_reload_selected")return arena_.reload_group(1,group_)?"Reload requested":"No charges needed or remaining";
        json::Value value;int n=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,n))return "Match: select a pulse group in TOOLS";
        if((action=="weapon_select"||action=="weapon_group")&&n>4)return "Match: select a pulse group in TOOLS";
        if(action=="weapon_select"){group_=static_cast<unsigned>(n);return "Pulse group "+std::to_string(n);}
        if(action=="weapon_group")return arena_.fire_group(1,static_cast<unsigned>(n))?"Pulse requested":"No available group";
        for(const auto& w:vehicle().weapon_states())if(w.part==static_cast<PartId>(n)&&w.available){
            if(action=="weapon_fire")return arena_.fire_group(1,w.group)?"Pulse requested":"Unavailable group";
            if(action=="weapon_reload")return arena_.reload_group(1,w.group)?"Reload requested":"No charges needed or remaining";
            const double step=std::acos(-1.0)/12;
            const double angle=action=="weapon_left"?w.aim+step:action=="weapon_right"?w.aim-step:0;
            if(action=="weapon_left"||action=="weapon_right"||action=="weapon_center")
                return arena_.aim_weapon(1,w.part,std::clamp(angle,-std::acos(-1.0),std::acos(-1.0)))?"Aim updated":"Fixed module";
        }
        return "Unavailable in this match prototype";
    }
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input){
        const auto before=clock_.dropped_ticks();
        const auto n=stats_.result==MatchResult::running?clock_.advance(elapsed):0u;
        unsigned ran=0;
        AudioFrame audio;
        for(unsigned i=0;i<n&&stats_.result==MatchResult::running;++i){
            if(!tick(input))return std::nullopt;
            ++ran;
            if(report_)audio.observe(report_->motor_force,report_->speed,report_->pulse_activations>0,report_->damage_events>0);
            if(stats_.result!=MatchResult::running)audio.objective(0,0,true,stats_.result==MatchResult::win);
        }
        const double alpha=stats_.result==MatchResult::running?clock_.alpha():1.0;
        camera.target=render::interpolated(vehicle().body(),alpha).center+Vec3{0,0.6,0};
        auto scene=render::capture(arena_,alpha);
        for(auto& inst:scene.instances)if(inst.key.player&&inst.key.player!=1)
            inst.color=inst.color*0.55+(team(inst.key.player)==1?Vec3{0.12,0.32,0.45}:Vec3{0.45,0.13,0.1});
        auto batches=render::scene_batches(scene,spring_style);
        if(service_enabled()){
            const Vec3 p{station_.x,0.06,station_.z};
            constexpr unsigned sides=24;
            for(unsigned k=0;k<sides;++k){
                const double a=2*std::acos(-1.0)*k/sides,b=2*std::acos(-1.0)*(k+1)/sides;
                render::append_link(batches,p+Vec3{4*std::cos(a),0,4*std::sin(a)},
                    p+Vec3{4*std::cos(b),0,4*std::sin(b)},0.04,{0.2,0.9,0.4});
            }
        }
        for(const auto& [id,v]:arena_.vehicles()){
            (void)id;
            for(const auto& p:v.pulse_traces())render::append_link(batches,p.start,p.end,0.025,{0.8,0.4,1});
            for(const auto& o:v.pulse_orbs()){
                const auto p=o.previous+(o.position-o.previous)*alpha;
                render::append_link(batches,p-o.direction*0.18,p+o.direction*0.18,0.12,{0.6,0.35,1});
            }
        }
        if(guide_)for(const auto& [a,b]:vehicle().pulse_guides(group_))render::append_link(batches,a,b,0.018,{0.25,0.9,0.9});
        return Frame{ran,static_cast<unsigned>(std::min<std::uint64_t>(clock_.dropped_ticks()-before,UINT32_MAX)),alpha,std::move(batches),audio};
    }
};
}
