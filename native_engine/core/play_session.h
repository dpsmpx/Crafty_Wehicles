#pragma once
#include "fixed_step.h"
#include "performance_monitor.h"
#include "render_links.h"
#include "render_camera.h"
#include "map_json.h"
namespace cv::play {
using namespace cv::physics;
// Small playable vertical slice, independent of OS, GL and wall clock.
struct Frame {
    unsigned ticks{},dropped{};
    double alpha{};
    render::Batches batches;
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
class Session {
    Vehicle vehicle_;
    core::FixedStep clock_;
    Ground ground_;
    std::optional<maps::Mission> mission_;
    std::optional<VehicleReport> last_report_;
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    explicit Session(Vehicle v):vehicle_(std::move(v)){camera.distance=12;camera.pitch=0.48;}
    static std::optional<Session> create(){auto v=demo_vehicle();if(!v)return std::nullopt;return Session(std::move(*v));}
    static std::optional<Session> from_map(const maps::Definition& map,const frame::Design& design){
        auto v=maps::instantiate(map,design);auto g=maps::ground(map);
        if(!v||!g)return std::nullopt;
        Session s(std::move(*v));s.ground_=std::move(*g);s.mission_.emplace(map);return s;
    }
    const std::optional<maps::Mission>& mission()const{return mission_;}
    const std::optional<VehicleReport>& report()const{return last_report_;}
    const Vehicle& vehicle()const{return vehicle_;}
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
        json::Value value;int id=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id))return "Invalid selection";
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
    const Ground& ground()const{return ground_;}
    void resume(){clock_.reset_phase();}
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input){
        if(!std::isfinite(input.throttle)||!std::isfinite(input.steer))return std::nullopt;
        const auto before=clock_.dropped_ticks();
        const auto n=clock_.advance(elapsed);
        for(unsigned i=0;i<n;++i){
            auto report=vehicle_.step(clock_.step_seconds(),input,ground_);if(!report)return std::nullopt;
            last_report_=std::move(report);
            if(mission_)mission_->tick(vehicle_,clock_.step_seconds());
        }
        const auto pose=render::interpolated(vehicle_.body(),clock_.alpha());
        camera.target=pose.center+Vec3{0,0.6,0};
        const auto dropped=clock_.dropped_ticks()-before;
        auto batches=render::scene_batches(render::capture(vehicle_,clock_.alpha()),spring_style);
        for(const auto& p:vehicle_.pulse_traces())render::append_link(batches,p.start,p.end,0.025,p.blocked?Vec3{1,0.65,0.2}:Vec3{0.6,0.35,1});
        if(mission_)if(const auto* g=mission_->active_goal()){
            const double r=g->radius,y=ground_.sample(g->center).height+0.07;
            const Vec3 p{g->center.x,y,g->center.z},color{0.25,0.85,0.35};
            const std::array<Vec3,4> corners{p+Vec3{-r,0,-r},p+Vec3{r,0,-r},p+Vec3{r,0,r},p+Vec3{-r,0,r}};
            for(std::size_t i=0;i<corners.size();++i)render::append_link(batches,corners[i],corners[(i+1)%corners.size()],0.04,color);
            render::append_link(batches,p,p+Vec3{0,1.5,0},0.04,color);
        }
        return Frame{n,static_cast<unsigned>(std::min<std::uint64_t>(dropped,UINT32_MAX)),clock_.alpha(),std::move(batches)};
    }
};
}
