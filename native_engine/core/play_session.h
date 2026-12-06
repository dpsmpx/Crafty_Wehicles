#pragma once
#include "fixed_step.h"
#include "performance_monitor.h"
#include "render_links.h"
#include "render_camera.h"
#include "map_json.h"
#include "training_mode.h"
#include "audio_frame.h"
namespace cv::play {
using namespace cv::physics;
// Small playable vertical slice, independent of OS, GL and wall clock.
struct Frame {
    unsigned ticks{},dropped{};
    double alpha{};
    render::Batches batches;
    AudioFrame audio{};
    std::optional<render::Scene> replay_scene{};
};
inline bool add_demo_props(Vehicle& v){
    if(!v.add_prop({80,PropKind::crate,{0,0.6,6},{0.5,0.5,0.5},25,{}})||
       !v.add_prop({81,PropKind::barrel,{3,0.8,7},{0.5,0.7,0.5},35,{}})||
       !v.add_prop({82,PropKind::crate,{-4,2,4},{0.4,0.4,0.4},20,{}})||
       !v.add_spring(82,0,{-4,2.4,4},{-4,4.4,4},1.6,800,80,4000,8000)||
       !v.add_prop({83,PropKind::crate,{4,2,4},{0.4,0.4,0.4},20,{}})||
       !v.add_rope(83,0,{4,2.4,4},{4,4.4,4},2))return false;
    return true;
}
inline std::optional<Vehicle> demo_vehicle(){
    domain::Blueprint b;
    const auto add=[&](const char* kind,vehicle::Cell p){return domain::add_part(b,kind,p)==domain::Fault::none;};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)if(!add("block",{x,0,z}))return std::nullopt;
    if(!add("cab",{0,1,0})||!add("motor",{0,1,1}))return std::nullopt;
    for(int x:{-2,2})
        if(!add("wheel_drive",{x,0,-1})||!add("wheel_drive",{x,0,0})||!add("wheel_steer",{x,0,1}))return std::nullopt;
    auto v=Vehicle::create(b);if(!v)return std::nullopt;
    if(!add_demo_props(*v))return std::nullopt;
    return v;
}
struct DraftTrial {
    std::uint64_t ticks{};
    double seconds{},peak_longitudinal_speed{},peak_heat{},requested_energy{},delivered_energy{};
    bool automatic{};
    Surface surface=Surface::asphalt;
    static std::optional<Surface> standard_surface(std::string_view key){
        if(key=="standard_v1")return Surface::asphalt;
        if(key=="standard_v1_grass")return Surface::grass;
        if(key=="standard_v1_gravel")return Surface::gravel;
        if(key=="standard_v1_mud")return Surface::mud;
        if(key=="standard_v1_ice")return Surface::ice;
        return std::nullopt;
    }
    static const char* surface_name(Surface value){
        switch(value){
            case Surface::grass:return "Grass";
            case Surface::gravel:return "Gravel";
            case Surface::mud:return "Mud";
            case Surface::ice:return "Ice";
            default:return "Asphalt";
        }
    }
    // Sample the controlled chassis at physics cadence, not render cadence.
    double path{},brake_path{},accel_start_speed{},accel_end_speed{},
        brake_start_speed{},brake_end_speed{},peak_turn_tilt{};
    static constexpr unsigned auto_ticks=720;
    static double planar_speed(Vec3 velocity){return std::hypot(velocity.x,velocity.z);}
    void observe_motion(Vec3 before,Vec3 after,Vec3 velocity_before,Vec3 velocity_after,Vec3 up){
        const double segment=std::hypot(after.x-before.x,after.z-before.z);
        path+=segment;
        if(ticks==120)accel_start_speed=planar_speed(velocity_before);
        if(ticks>=120&&ticks<480)accel_end_speed=planar_speed(velocity_after);
        if(ticks>=480&&ticks<600)
            peak_turn_tilt=std::max(peak_turn_tilt,std::acos(std::clamp(up.y,-1.0,1.0))*180.0/std::acos(-1.0));
        if(ticks==600)brake_start_speed=planar_speed(velocity_before);
        if(ticks>=600&&ticks<auto_ticks){brake_path+=segment;brake_end_speed=planar_speed(velocity_after);}
    }
    bool complete()const{return automatic&&ticks>=auto_ticks;}
    DriverInput scripted_input()const{
        if(ticks<120)return {0,0,true};
        if(ticks<480)return {1,0,false};
        if(ticks<600)return {0.5,0.5,false};
        return {0,0,true};
    }
    void observe(const VehicleReport& report,double dt){
        ++ticks;seconds+=dt;requested_energy+=report.requested_energy;delivered_energy+=report.delivered_energy;
        peak_longitudinal_speed=std::max(peak_longitudinal_speed,std::abs(report.speed));
        peak_heat=std::max(peak_heat,report.heat);
    }
};
struct SandboxObject {
    BodyId id{};
    bool fixed{}; // runtime removal path, including kinematic platforms
    maps::Object definition; // original placement, independent of subsequent simulation
    std::optional<BridgeDesc> bridge{};
};
inline constexpr unsigned sandbox_object_limit=12;
// Bounded canonical decimal tokens; reject empty, signed, padded or oversized input.
inline std::optional<unsigned> sandbox_unsigned(std::string_view token,unsigned lo,unsigned hi){
    if(token.empty()||token.size()>3||(token.size()>1&&token.front()=='0'))return std::nullopt;
    unsigned value=0;
    for(char c:token){
        if(c<'0'||c>'9')return std::nullopt;
        value=value*10+static_cast<unsigned>(c-'0');
    }
    if(value<lo||value>hi)return std::nullopt;
    return value;
}
inline bool sandbox_placement_clear(const World& world,Vec3 center,Vec3 half,Quat rotation={},Vec3 travel={}){
    auto box=make_box(center,half+Vec3{0.25,0.25,0.25},rotation);
    if(!box)return false;
    const auto initial=bounds(*box);
    box->center=box->center+travel;
    const auto area=unite(initial,bounds(*box));
    for(const auto& [id,b]:world.bodies()){(void)id;if(overlaps(area,collider(b).bounds))return false;}
    for(const auto& [id,b]:world.obstacles()){
        const auto path=world.platform_path_bounds(id);
        if(overlaps(area,path.value_or(bounds(b))))return false;
    }
    return true;
}
// Conservative terrain extrema: every vertex of every heightfield cell touched
// by the swept AABB is included, including clamped edge extensions.
inline std::optional<double> sandbox_platform_ground(const Ground& ground,Vec3 center,Vec3 half,Quat rotation,Vec3 travel,bool require_level=true){
    auto box=make_box(center,half,rotation);
    if(!box||!finite(travel)||!ground.valid())return std::nullopt;
    const auto initial=bounds(*box);
    box->center=box->center+travel;
    const auto area=unite(initial,bounds(*box));
    if(!maps::location({area.low.x,0,area.low.z})||!maps::location({area.high.x,0,area.high.z}))return std::nullopt;
    if(!ground.field)return ground.height;
    const auto& f=*ground.field;
    const auto index=[&](double p,double origin,std::size_t n,bool upper){
        const double t=std::clamp((p-origin)/f.spacing(),0.0,static_cast<double>(n-1));
        return static_cast<std::size_t>(upper?std::ceil(t):std::floor(t));
    };
    const auto x0=index(area.low.x,f.x_origin(),f.width(),false),x1=index(area.high.x,f.x_origin(),f.width(),true);
    const auto z0=index(area.low.z,f.z_origin(),f.depth(),false),z1=index(area.high.z,f.z_origin(),f.depth(),true);
    double low=f.heights()[z0*f.width()+x0],high=low;
    for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
        const auto h=f.heights()[z*f.width()+x];
        low=std::min(low,h);high=std::max(high,h);
    }
    if(require_level&&high-low>0.25)return std::nullopt;
    return ground.height+high;
}
class Session {
    Vehicle vehicle_;
    core::FixedStep clock_;
    render::Scene scene_storage_;
    render::CaptureScratch capture_storage_;
    Ground ground_;
    std::optional<maps::Mission> mission_;
    std::optional<VehicleReport> last_report_;
    std::optional<DraftTrial> draft_trial_;
    std::optional<Training> training_;
    std::optional<CombinedObjective> combined_;
    unsigned selected_group_=1;
    bool guide_=true;
    bool sandbox_=true;
    BodyId sandbox_next_=900000;
    std::vector<SandboxObject> sandbox_objects_;
    std::optional<maps::Definition> sandbox_base_map_;
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    bool detailed_models=false;
    explicit Session(Vehicle v):vehicle_(std::move(v)){camera.distance=12;camera.pitch=0.48;}
    static std::optional<Session> create(){auto v=demo_vehicle();if(!v)return std::nullopt;return Session(std::move(*v));}
    static std::optional<Session> from_map(const maps::Definition& map,const frame::Design& design){
        auto v=maps::instantiate(map,design);auto g=maps::ground(map);
        if(!v||!g)return std::nullopt;
        Session s(std::move(*v));s.ground_=std::move(*g);s.mission_.emplace(map);if(!map.targets.empty())s.training_.emplace(map);
        if(!map.targets.empty()&&!map.goals.empty())s.combined_.emplace(map);
        s.sandbox_=map.goals.empty()&&map.targets.empty()&&!map.rules.enabled()&&map.time_limit==0;
        if(s.sandbox_)s.sandbox_base_map_=map;
        return s;
    }
    const std::optional<maps::Mission>& mission()const{return mission_;}
    const std::optional<VehicleReport>& report()const{return last_report_;}
    const Vehicle& vehicle()const{return vehicle_;}
    void enable_draft_trial(bool automatic=false,Surface surface=Surface::asphalt){
        draft_trial_.emplace();draft_trial_->automatic=automatic;draft_trial_->surface=surface;
        if(automatic)ground_.base=surface;
    }
    const std::optional<DraftTrial>& draft_trial()const{return draft_trial_;}
    const std::optional<Training>& training()const{return training_;}
    const std::optional<CombinedObjective>& combined()const{return combined_;}
    unsigned selected_group()const{return selected_group_;}
    std::string winch_command(std::string_view action,std::optional<PartId> selected={}){
        auto id=selected?selected:vehicle_.first_winch();if(!id)return "Install a winch part first";
        auto state=vehicle_.winch_state(*id);if(!state)return "Winch unavailable";
        if(action=="winch_attach")return vehicle_.winch_attach(*id)?"Cargo attached":"No reachable unbound cargo";
        if(action=="winch_release")return vehicle_.winch_release(*id)?"Cargo released":"No attached cargo";
        if(!state->attached)return "Attach cargo first";
        double length=state->target;
        if(action=="winch_in")length-=1;
        else if(action=="winch_out")length+=1;
        else if(action=="winch_stop")length=state->length;
        else return "Unknown winch command";
        return vehicle_.winch_target(*id,std::clamp(length,0.6,8.0))?"Winch target updated":"Winch unavailable";
    }
    std::string shift(int direction){return vehicle_.shift(direction)?"Gear shifted":"Shift unavailable or automatic transmission";}
    std::string weapon_command(std::string_view action,std::string_view payload){
        if(action=="weapon_selected")return vehicle_.fire_group(selected_group_)?"Pulse requested":"No available group";
        if(action=="weapon_reload_selected")return vehicle_.reload_group(selected_group_)?"Reload requested":"No charges needed or remaining";
        if(action=="weapon_guide"){guide_=!guide_;return guide_?"Direction guide ON":"Direction guide OFF";}
        json::Value value;int id=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id))return "Invalid selection";
        if(action=="weapon_select"){
            if(id>4)return "Invalid group";
            selected_group_=static_cast<unsigned>(id);return "Pulse group "+std::to_string(id);
        }
        if(action=="weapon_group")return id<=4&&vehicle_.fire_group(static_cast<unsigned>(id))?"Pulse requested":"No available group";
        for(const auto& w:vehicle_.weapon_states())if(w.part==static_cast<PartId>(id)&&w.available){
            if(action=="weapon_fire")return vehicle_.fire_group(w.group)?"Pulse requested":"Unavailable group";
            if(action=="weapon_reload")return vehicle_.reload_group(w.group)?"Reload requested":"No charges needed or remaining";
            const double step=std::acos(-1.0)/12;
            double yaw=w.aim;
            if(action=="weapon_left")yaw+=step;
            else if(action=="weapon_right")yaw-=step;
            else if(action=="weapon_center")yaw=0;
            else return "Unknown weapon command";
            return vehicle_.aim_weapon(w.part,std::clamp(yaw,-std::acos(-1.0),std::acos(-1.0)))?"Aim updated":"Fixed module";
        }
        return "Module unavailable";
    }
    std::string equipment_list()const{
        std::string out="EQUIPMENT\n";
        for(auto id:vehicle_.winch_ids())out+=std::to_string(id)+"\twinch\n";
        for(auto id:vehicle_.gripper_ids())out+=std::to_string(id)+"\tgripper\n";
        for(const auto& m:vehicle_.mechanism_states())out+=std::to_string(m.part)+"\t"+(m.kind==JointKind::hinge?"servo":"piston")+(m.automatic?" (logic)":"")+"\n";
        for(const auto& w:vehicle_.weapon_states())if(w.available)out+=std::to_string(w.part)+"\t"+(w.turret?"pulse turret":"pulse")+"\n";
        return out;
    }
    std::string logic_command(std::string_view action,std::string_view payload){
        if(action=="logic_list"){
            std::string out="LOGIC CHANNELS\n";
            for(unsigned ch=1;ch<=16;++ch)
                out+=std::to_string(ch)+"\t"+std::to_string(vehicle_.logic().manual(ch))+"\t"+std::to_string(vehicle_.logic().read(ch))+"\n";
            return out;
        }
        json::Value value;
        if(!json::Parser(payload).parse(value))return "Invalid logic command";
        if(action=="logic_drive"){
            const auto* flag=value.as<bool>();if(!flag)return "Invalid drive flag";
            vehicle_.logic().set_drive_enabled(*flag);return *flag?"Logic driving enabled":"Logic driving disabled";
        }
        if(action=="logic_manual"){
            const auto* row=value.as<json::Value::Array>();int channel=0;
            if(!row||row->size()!=2||!domain::integer(&(*row)[0],1,16,channel))return "Invalid channel";
            const auto* level=(*row)[1].as<double>();
            return level&&vehicle_.logic().set_manual(static_cast<unsigned>(channel),*level)?"Input updated":"Invalid signal";
        }
        return "Unknown logic command";
    }
    std::string equipment_command(std::string_view action,std::string_view payload){
        if(action=="equipment_list")return equipment_list();
        json::Value value;int id=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id))return "Invalid part ID";
        const auto part=static_cast<PartId>(id);
        if(action.starts_with("winch_"))return winch_command(action,part);
        if(action=="grip_close")return vehicle_.grip_close(part)?"Grip requested; check power and cargo":"No reachable cargo or logic-controlled gripper";
        if(action=="grip_open")return vehicle_.grip_open(part)?"Grip released":"No manual grip";
        if(action=="mechanism_hold")return vehicle_.mechanism_hold(part)?"Position held":"Mechanism unavailable or logic-controlled";
        double fraction=0;
        if(action=="mechanism_mid")fraction=0.5;
        else if(action=="mechanism_max")fraction=1;
        else if(action!="mechanism_min")return "Unknown equipment command";
        return vehicle_.mechanism_fraction(part,fraction)?"Target updated":"Mechanism unavailable or logic-controlled";
    }
    bool sandbox_enabled()const{return sandbox_&&!draft_trial_&&!training_&&!combined_;}
    std::size_t sandbox_count()const{return sandbox_objects_.size();}
    bool remove_sandbox_item(const SandboxObject& item){
        if(item.bridge)return vehicle_.remove_sandbox_bridge(*item.bridge);
        return item.fixed?vehicle_.remove_sandbox_obstacle(item.id):vehicle_.remove_free_prop(item.id);
    }
    std::string sandbox_command(std::string_view action,std::string_view payload={}){
        if(!sandbox_enabled())return "Sandbox tools unavailable in this mode";
        if(action=="sandbox_export"){
            if(!payload.empty())return "Invalid sandbox command";
            if(sandbox_objects_.empty())return "No temporary objects";
            // Default demo scenery is not a map document. Export new placements
            // on a clean flat map; existing custom map documents are preserved.
            auto map=sandbox_base_map_.value_or(maps::Definition{});
            for(const auto& item:sandbox_objects_){
                if(item.bridge)map.bridges.push_back(*item.bridge);
                else map.objects.push_back(item.definition);
            }
            const auto bytes=maps::encode(map);
            return bytes?"SANDBOX MAP JSON\n"+*bytes:"Sandbox map export failed";
        }
        if(action=="sandbox_remove"){
            if(!payload.empty())return "Invalid sandbox command";
            if(sandbox_objects_.empty())return "No temporary objects";
            const auto last=sandbox_objects_.back();
            if(!remove_sandbox_item(last))
                return "Release attached object before removal";
            sandbox_objects_.pop_back();return "Temporary object removed";
        }
        if(action=="sandbox_clear"){
            if(!payload.empty())return "Invalid sandbox command";
            if(sandbox_objects_.empty())return "No temporary objects";
            auto it=sandbox_objects_.begin();
            while(it!=sandbox_objects_.end()){
                const bool removed=remove_sandbox_item(*it);
                if(removed)it=sandbox_objects_.erase(it);
                else ++it;
            }
            return sandbox_objects_.empty()?"Temporary objects cleared":"Attached temporary objects retained";
        }
        if(action!="sandbox_spawn")return "Invalid sandbox command";
        const auto separator=payload.find(':');
        auto direction=separator==std::string_view::npos?std::string_view("front"):payload.substr(separator+1);
        unsigned distance=10,yaw=0;
        bool relative_rotation=false;
        const auto settings=direction.find(':');
        if(settings!=std::string_view::npos){
            const auto options=direction.substr(settings+1);
            const auto split=options.find(':');
            if(split==std::string_view::npos)return "Invalid placement direction";
            const auto d=sandbox_unsigned(options.substr(0,split),5,30);
            const auto a=sandbox_unsigned(options.substr(split+1),0,345);
            if(!d||!a||*a%15!=0)return "Invalid placement distance or rotation";
            distance=*d;yaw=*a;relative_rotation=true;
            direction=direction.substr(0,settings);
        }
        if(direction!="front"&&direction!="back"&&direction!="left"&&direction!="right"&&
            direction!="front_left"&&direction!="front_right"&&direction!="back_left"&&direction!="back_right")
            return "Invalid placement direction";
        payload=payload.substr(0,separator);
        PropKind kind=PropKind::crate;Vec3 half{0.6,0.6,0.6};double mass=30;bool fixed=false;
        const bool moving=payload=="platform_slide"||payload=="platform_cross"||payload=="platform_lift";
        const bool bridge=payload=="bridge_short"||payload=="bridge_long";
        if(payload=="barrel"){kind=PropKind::barrel;half={0.45,0.7,0.45};mass=35;}
        else if(payload=="container"){kind=PropKind::container;half={1,0.8,1.5};mass=150;}
        else if(payload=="plank"){kind=PropKind::plank;half={0.5,0.15,1.5};mass=20;}
        else if(payload=="platform"||moving){kind=PropKind::platform;half={1.5,0.5,1.5};mass=100;fixed=true;}
        else if(payload!="crate"&&!bridge)return "Invalid sandbox object";
        const auto& world=vehicle_.world();
        if(sandbox_objects_.size()>=sandbox_object_limit||(!fixed&&world.body_count()>=48))return "Sandbox object limit reached";
        const auto& body=vehicle_.body();
        auto forward=rotate(body.pose().rotation,{0,0,1});forward.y=0;
        if(!vehicle_.cab_operational()||!finite(forward)||norm(forward)<1e-6||norm(body.velocity())>0.5||
            norm(body.angular_velocity())>0.3)return "Stop vehicle before placing objects";
        forward=forward/norm(forward);
        const Vec3 right{forward.z,0,-forward.x};
        const double longitudinal=direction.starts_with("front")?1.0:direction.starts_with("back")?-1.0:0.0;
        const double lateral=direction.ends_with("right")?1.0:direction.ends_with("left")?-1.0:0.0;
        const auto offset=forward*longitudinal+right*lateral;
        auto center=body.pose().center+offset*(static_cast<double>(distance)/norm(offset));
        Quat rotation{};
        if(relative_rotation){
            constexpr double pi=3.14159265358979323846;
            const double angle=std::atan2(forward.x,forward.z)+static_cast<double>(yaw)*pi/180.0;
            rotation={std::cos(angle*0.5),0,std::sin(angle*0.5),0};
        }
        if(bridge){
            BridgeDesc d;
            d.segments=payload=="bridge_short"?4u:6u;
            d.width=6;d.segment_mass=180;d.cable_height=2;
            const double span=2.0*d.segments;
            const auto base_count=sandbox_base_map_?sandbox_base_map_->bridges.size():0;
            const auto live_count=std::count_if(sandbox_objects_.begin(),sandbox_objects_.end(),[](const SandboxObject& item){return item.bridge.has_value();});
            if(base_count+static_cast<std::size_t>(live_count)>=8||world.body_count()+d.segments>48||
               world.pins().size()+d.segments+1>128||world.ropes().size()+2*(d.segments+1)>256)
                return "Sandbox object limit reached";
            const auto axis=rotate(rotation,{0,0,1}),side=rotate(rotation,{1,0,0});
            d.start=center-axis*(span*0.5);d.end=center+axis*(span*0.5);
            // Equal-height anchored deck; allow a valley between the ends,
            // but never put the deck through a ridge or existing obstruction.
            double low=ground_.sample(d.start).height,high=low;
            for(const auto end:{d.start,d.end})for(double x:{-d.width*0.5,0.0,d.width*0.5}){
                const auto p=end+side*x;
                const double h=ground_.sample(p).height;
                low=std::min(low,h);high=std::max(high,h);
            }
            const auto maximum=sandbox_platform_ground(ground_,center,{d.width*0.5,d.thickness*0.5,span*0.5},rotation,{},false);
            if(!maximum||high-low>0.25||*maximum>high+0.01)return "Bridge needs clear level banks";
            d.start.y=d.end.y=high+0.14;
            center.y=d.start.y+d.cable_height*0.5;
            if(!maps::location(d.start)||!maps::location(d.end)||
               !maps::location(center+Vec3{0,d.cable_height*0.5+d.thickness*0.5,0})||
               !sandbox_placement_clear(world,center,{d.width*0.5,d.cable_height*0.5+d.thickness*0.5,span*0.5},rotation))
                return "Bridge needs clear level banks";
            // Find a contiguous fresh ID range without aliasing old joint slots.
            while(sandbox_next_<=904096-d.segments){
                bool available=true;
                for(unsigned i=0;i<d.segments;++i)if(!world.id_available(sandbox_next_+i)){
                    sandbox_next_+=i+1;available=false;break;
                }
                if(available)break;
            }
            if(sandbox_next_>904096-d.segments)return "Sandbox object limit reached";
            d.first_id=sandbox_next_;
            if(!vehicle_.add_bridge(d))return "Sandbox placement failed";
            sandbox_next_+=d.segments;
            sandbox_objects_.push_back({d.first_id,false,{},d});
            return "Temporary object placed";
        }
        PlatformMotion motion{};
        if(moving){
            if(payload=="platform_lift")motion={{0,2,0},8};
            else motion={rotate(rotation,payload=="platform_slide"?Vec3{0,0,4}:Vec3{4,0,0}),12};
            const auto height=sandbox_platform_ground(ground_,center,half,rotation,motion.travel);
            if(!height)return "Moving platform needs a level clear path";
            center.y=*height+half.y;
            if(!maps::location(center)||!maps::location(center+motion.travel)||
                !sandbox_placement_clear(world,center,half,rotation,motion.travel))
                return "Moving platform needs a level clear path";
        }
        // Sample corners, edge midpoints and center of the actual rotated footprint.
        if(!moving){
        double height=ground_.sample(center).height;
        for(double x:{-half.x,0.0,half.x})for(double z:{-half.z,0.0,half.z}){
            const auto sample=center+rotate(rotation,{x,0,z});
            if(!maps::location({sample.x,0,sample.z}))return "Placement blocked; move vehicle";
            height=std::max(height,ground_.sample(sample).height);
        }
        center.y=height+half.y+(fixed?0.0:0.1);
        if(!maps::location(center)||!sandbox_placement_clear(world,center,half,rotation))return "Placement blocked; move vehicle";
        }
        while(sandbox_next_<904096&&!world.id_available(sandbox_next_))++sandbox_next_;
        if(sandbox_next_>=904096)return "Sandbox object limit reached";
        const auto id=sandbox_next_;
        const bool placed=moving?vehicle_.add_platform({id,kind,center,half,mass,rotation},motion):
            fixed?vehicle_.add_obstacle(id,center,half,rotation):vehicle_.add_prop({id,kind,center,half,mass,rotation});
        if(!placed)return "Sandbox placement failed";
        const maps::Object definition{{id,kind,center,half,mass,rotation},fixed&&!moving,
            moving?std::optional<PlatformMotion>(motion):std::nullopt};
        ++sandbox_next_;sandbox_objects_.push_back({id,fixed,definition});return "Temporary object placed";
    }
    const Ground& ground()const{return ground_;}
    void resume(){clock_.reset_phase();}
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input,bool record_scene=false,render::Batches* reuse=nullptr){
        if(!std::isfinite(input.throttle)||!std::isfinite(input.steer))return std::nullopt;
        const auto before=clock_.dropped_ticks();
        auto n=clock_.advance(elapsed);
        if(draft_trial_&&draft_trial_->automatic)
            n=std::min(n,static_cast<unsigned>(DraftTrial::auto_ticks-draft_trial_->ticks));
        AudioFrame audio;
        for(unsigned i=0;i<n;++i){
            const auto controls=draft_trial_&&draft_trial_->automatic?draft_trial_->scripted_input():input;
            const bool measure=draft_trial_&&draft_trial_->automatic;
            const auto before_position=measure?vehicle_.body().pose().center:Vec3{};
            const auto before_velocity=measure?vehicle_.body().velocity():Vec3{};
            auto report=vehicle_.step(clock_.step_seconds(),controls,ground_);if(!report)return std::nullopt;
            if(measure)draft_trial_->observe_motion(before_position,vehicle_.body().pose().center,before_velocity,
                vehicle_.body().velocity(),rotate(vehicle_.body().pose().rotation,{0,1,0}));
            if(draft_trial_)draft_trial_->observe(*report,clock_.step_seconds());
            audio.observe(report->motor_force,report->speed,report->pulse_activations>0,report->damage_events>0);
            if(combined_&&combined_->result()!=maps::Result::running){last_report_=std::move(report);continue;}
            if(training_){
                const auto before_targets=training_->completed();const auto previous=training_->result();
                training_->tick(clock_.step_seconds(),vehicle_.cab_operational(),report->pulse_events);
                audio.objective(static_cast<unsigned>(before_targets),static_cast<unsigned>(training_->completed()),!combined_&&previous==TrainingResult::running&&training_->result()!=TrainingResult::running,training_->result()==TrainingResult::complete);
            }
            last_report_=std::move(report);
            if(mission_){
                const auto before_goals=mission_->completed();const auto previous=mission_->result();
                mission_->tick(vehicle_,clock_.step_seconds());
                if(mission_->total()>0)audio.objective(static_cast<unsigned>(before_goals),static_cast<unsigned>(mission_->completed()),!combined_&&previous==maps::Result::running&&mission_->result()!=maps::Result::running,mission_->result()==maps::Result::success);
            }
            if(combined_){
                const auto prior=combined_->result();
                combined_->tick(clock_.step_seconds(),vehicle_.cab_operational(),vehicle_.block_integrity(),*mission_,*training_);
                audio.objective(0,0,prior==maps::Result::running&&combined_->result()!=maps::Result::running,combined_->result()==maps::Result::success);
            }
        }
        const double alpha=draft_trial_&&draft_trial_->complete()?1.0:clock_.alpha();
        const auto pose=render::interpolated(vehicle_.body(),alpha);
        camera.target=pose.center+Vec3{0,0.6,0};
        const auto dropped=clock_.dropped_ticks()-before;
        auto& scene=scene_storage_;
        render::capture_into(scene,vehicle_,alpha,&capture_storage_);
        if(training_)for(auto& i:scene.instances){
            if(i.key.kind!=render::Kind::prop&&i.key.kind!=render::Kind::obstacle)continue;
            auto t=training_->targets().find(i.key.id);if(t==training_->targets().end())continue;
            const double h=t->second.health/t->second.maximum;
            i.color=h<=0?Vec3{0.25,0.27,0.30}:Vec3{0.9,0.25+0.5*h,0.15};
        }
        // Optional caller-owned storage is transferred into this owned frame.
        // Existing callers without a reuse buffer retain value semantics.
        auto batches=reuse?std::move(*reuse):render::Batches{};
        render::scene_batches_into(batches,scene,spring_style,detailed_models);
        render::PulseEffectBudget pulse_budget;
        render::append_pulse_effects(batches,vehicle_,alpha,pulse_budget);
        if(guide_)for(const auto& [a,b]:vehicle_.pulse_guides(selected_group_))render::append_link(batches,a,b,0.018,{0.25,0.9,0.9});
        if(training_)for(const auto& [id,t]:training_->targets()){
            if(t.health<=0)continue;
            Vec3 center;double height=1;
            if(const auto* body=vehicle_.world().body(id)){center=body->pose().center;height=collider(*body).bounds.high.y-center.y;}
            else if(auto it=vehicle_.world().obstacles().find(id);it!=vehicle_.world().obstacles().end()){center=it->second.center;height=bounds(it->second).high.y-center.y;}
            else continue;
            const auto left=center+Vec3{-0.5,height+0.3,0};
            render::append_link(batches,left,left+Vec3{1,0,0},0.045,{0.2,0.2,0.2});
            render::append_link(batches,left,left+Vec3{t.health/t.maximum,0,0},0.055,{0.25,0.85,0.35});
        }
        if(mission_)if(const auto* g=mission_->active_goal()){
            const double r=g->radius,y=ground_.sample(g->center).height+0.07;
            const Vec3 p{g->center.x,y,g->center.z},color{0.25,0.85,0.35};
            const std::array<Vec3,4> corners{p+Vec3{-r,0,-r},p+Vec3{r,0,-r},p+Vec3{r,0,r},p+Vec3{-r,0,r}};
            for(std::size_t i=0;i<corners.size();++i)render::append_link(batches,corners[i],corners[(i+1)%corners.size()],0.04,color);
            render::append_link(batches,p,p+Vec3{0,1.5,0},0.04,color);
        }
        return Frame{n,static_cast<unsigned>(std::min<std::uint64_t>(dropped,UINT32_MAX)),alpha,std::move(batches),audio,record_scene?std::optional<render::Scene>(std::move(scene)):std::nullopt};
    }
};
}
