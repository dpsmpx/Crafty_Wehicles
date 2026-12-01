#pragma once
#include "vehicle_physics.h"
#include "blueprint_json.h"
namespace cv::maps {
using namespace cv::physics;
// IDs 1000+ reserve the vehicle/fracture ID space. No executable scripts.
struct Terrain {
    unsigned nx=2,nz=2;
    double x=-16,z=-16,spacing=4;
    std::vector<double> heights{0,0,0,0};
    std::vector<Surface> materials{Surface::asphalt};
};
struct Object {PropDesc prop;bool fixed=false;std::optional<PlatformMotion> motion{};};
struct Link {
    BodyId a{},b{};
    Vec3 pa{},pb{};
    frame::FlexKind kind=frame::FlexKind::rope;
    double rest=1,stiffness=0,damping=0,max_force=4000,break_force=8000;
};
enum class CargoCondition {any,attached,released};
struct Goal {
    BodyId body{}; // zero means vehicle reference center
    Vec3 center{};
    double radius=2,vertical=2,max_speed=100,dwell=0;
    CargoCondition condition=CargoCondition::any;
};
struct Target {BodyId body{};double health=50;unsigned points=100;};
struct Definition {
    Vec3 spawn{0,1,0};
    Terrain terrain;
    std::vector<Object> objects;
    std::vector<BridgeDesc> bridges;
    std::vector<Link> links;
    std::vector<Goal> goals;
    double time_limit=0;
    std::vector<Target> targets;
};
inline bool location(Vec3 p){return finite(p)&&std::abs(p.x)<=1000&&std::abs(p.y)<=100&&std::abs(p.z)<=1000;}
inline bool id(BodyId i){return i>=1000&&i<=1000000;}
inline bool range(double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;}
inline std::optional<Ground> ground(const Definition& d){
    if(d.terrain.nx>33||d.terrain.nz>33)return std::nullopt;
    auto h=Heightfield::create(d.terrain.nx,d.terrain.nz,d.terrain.x,d.terrain.z,d.terrain.spacing,d.terrain.heights,d.terrain.materials);
    if(!h)return std::nullopt;
    Ground g;g.field=std::make_shared<const Heightfield>(std::move(*h));return g;
}
inline std::optional<World> compile_world(const Definition& d){
    if(!location(d.spawn)||!ground(d)||d.objects.size()>128||d.bridges.size()>8||d.links.size()>128||d.goals.size()>64||d.targets.size()>32||!range(d.time_limit,0,3600))return std::nullopt;
    World w;
    for(const auto& o:d.objects){
        const auto& p=o.prop;
        if(!id(p.id)||!location(p.center)||!range(p.mass,0.1,100000)||static_cast<unsigned>(p.kind)>static_cast<unsigned>(PropKind::barrel))return std::nullopt;
        if(o.motion){
            if(o.fixed||p.kind!=PropKind::platform||!location(p.center+o.motion->travel)||!w.add_platform(p.id,p.center,p.half,p.rotation,*o.motion))return std::nullopt;
        }else if(o.fixed){
            if(p.kind==PropKind::barrel){
                if(std::abs(p.half.x-p.half.z)>1e-8||!w.add_static_cylinder(p.id,p.center,p.half.x,p.half.y,p.rotation))return std::nullopt;
            }else if(!w.add_obstacle(p.id,p.center,p.half,p.rotation))return std::nullopt;
        }else if(!add_prop(w,p))return std::nullopt;
    }
    for(const auto& b:d.bridges){
        if(!id(b.first_id)||b.segments>32||b.first_id+b.segments>1000001||!location(b.start)||!location(b.end)||!add_bridge(w,b))return std::nullopt;
    }
    if(w.body_count()>48)return std::nullopt; // reserve room for construction and fragments
    for(const auto& l:d.links){
        frame::Flex f;f.kind=l.kind;f.rest=l.rest;f.stiffness=l.stiffness;f.damping=l.damping;f.max_force=l.max_force;f.break_force=l.break_force;
        if(w.moving_platform(l.a)||w.moving_platform(l.b)||!frame::valid_flex(f)||!location(l.pa)||!location(l.pb)||!w.body(l.a)||(l.b&&!w.body(l.b)))return std::nullopt;
        auto j=l.kind==frame::FlexKind::rope?w.force_rope(l.a,l.b,l.pa,l.pb,l.rest,l.max_force,l.break_force):w.spring(l.a,l.b,l.pa,l.pb,l.rest,l.stiffness,l.damping,l.max_force,l.break_force);
        if(!j)return std::nullopt;
    }
    for(const auto& g:d.goals){
        if((g.body&&!w.body(g.body))||!location(g.center)||!range(g.radius,0.1,100)||!range(g.vertical,0.1,100)||!range(g.max_speed,0,100)||!range(g.dwell,0,60)||static_cast<unsigned>(g.condition)>2)return std::nullopt;
        if(g.condition!=CargoCondition::any&&std::none_of(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==g.body&&!o.fixed&&o.prop.kind!=PropKind::platform;}))return std::nullopt;
    }
    std::set<BodyId> targets;
    for(const auto& t:d.targets){
        if(!range(t.health,1,1000)||t.points==0||t.points>10000||!targets.insert(t.body).second||
           std::none_of(d.objects.begin(),d.objects.end(),[&](const auto& o){
               return o.prop.id==t.body&&!o.motion&&o.prop.kind!=PropKind::platform;
           }))return std::nullopt;
    }
    return w;
}
inline bool valid(const Definition& d){return compile_world(d).has_value();}
// Construct a disposable candidate. Failure never mutates the active session.
inline std::optional<Vehicle> instantiate(const Definition& d,const frame::Design& design){
    if(!valid(d))return std::nullopt;
    auto v=Vehicle::create_hybrid(design,d.spawn);if(!v)return std::nullopt;
    for(const auto& o:d.objects){
        const auto& p=o.prop;
        bool ok=o.motion?v->add_platform(p,*o.motion):o.fixed?(p.kind==PropKind::barrel?v->add_static_cylinder(p.id,p.center,p.half.x,p.half.y,p.rotation):v->add_obstacle(p.id,p.center,p.half,p.rotation)):v->add_prop(p);
        if(!ok)return std::nullopt;
    }
    for(const auto& b:d.bridges)if(!v->add_bridge(b))return std::nullopt;
    for(const auto& l:d.links){
        auto j=l.kind==frame::FlexKind::rope?v->add_force_rope(l.a,l.b,l.pa,l.pb,l.rest,l.max_force,l.break_force):v->add_spring(l.a,l.b,l.pa,l.pb,l.rest,l.stiffness,l.damping,l.max_force,l.break_force);
        if(!j)return std::nullopt;
    }
    return v;
}
inline Definition proving_ground(){
    Definition d;
    d.terrain.nx=9;d.terrain.nz=33;d.terrain.x=-16;d.terrain.z=-16;d.terrain.spacing=2;
    d.terrain.heights.clear();d.terrain.materials.clear();
    for(unsigned z=0;z<33;++z)for(unsigned x=0;x<9;++x){
        (void)x;const double world_z=-16+2*double(z);
        d.terrain.heights.push_back(world_z>=16&&world_z<=28?-2.0:0);
    }
    for(unsigned z=0;z<32;++z)for(unsigned x=0;x<8;++x){
        (void)x;d.terrain.materials.push_back(z>24?Surface::gravel:Surface::asphalt);
    }
    d.objects={{{1000,PropKind::crate,{-3,0.6,6},{0.5,0.5,0.5},25,{}},false},
               {{1001,PropKind::barrel,{3,0.7,6},{0.5,0.7,0.5},35,{}},false},
               {{1002,PropKind::crate,{-3,0.6,10},{0.5,0.5,0.5},25,{}},false},
               {{1003,PropKind::barrel,{3,0.7,10},{0.5,0.7,0.5},35,{}},false}};
    BridgeDesc b;b.first_id=1100;b.start={0,0.14,14};b.end={0,0.14,30};b.segments=8;b.width=6;b.segment_mass=180;b.cable_height=2;b.cable_slack=1.03;
    d.bridges.push_back(b);
    d.goals={{0,{0,0,10},3,3,100,0},{0,{0,0,22},3,3,100,0},{0,{0,0,34},3,3,2,1}};
    d.time_limit=180;return d;
}
inline Definition moving_yard(){
    Definition d;
    d.terrain.nx=d.terrain.nz=17;d.terrain.x=d.terrain.z=-16;d.terrain.spacing=2;
    d.terrain.heights.assign(17*17,0);d.terrain.materials.assign(16*16,Surface::asphalt);
    d.objects.push_back({{1000,PropKind::platform,{0,0.25,8},{3,0.25,3},100,{}},false,PlatformMotion{{0,2,0},10}});
    d.objects.push_back({{1001,PropKind::platform,{-8,0.25,18},{3,0.25,3},100,{}},false,PlatformMotion{{16,0,0},32}});
    d.objects.push_back({{1002,PropKind::crate,{0,1.05,9},{0.5,0.5,0.5},20,{}},false});
    return d;
}
inline Definition stress_yard(){
    Definition d=proving_ground();
    // Extend the original bridge course sideways. Retain the drive lane.
    d.terrain.nx=25;d.terrain.x=-24;
    d.terrain.heights.clear();d.terrain.materials.clear();
    for(unsigned z=0;z<33;++z)for(unsigned x=0;x<25;++x){
        const double wz=-16+2*double(z);
        d.terrain.heights.push_back(wz>=16&&wz<=28?-2.0:0);
    }
    for(unsigned z=0;z<32;++z)for(unsigned x=0;x<24;++x)
        d.terrain.materials.push_back(z>24?Surface::gravel:Surface::asphalt);
    BodyId id=1200;
    for(int x:{-12,12})for(int z:{4,9,13}){
        d.objects.push_back({{id++,PropKind::crate,{double(x),0.5,double(z)},{1,0.5,1},40,{}},false});
        d.objects.push_back({{id++,PropKind::crate,{double(x),1.5,double(z)},{0.5,0.5,0.5},20,{}},false});
    }
    for(int i=0;i<12;++i)d.objects.push_back({{id++,PropKind::barrel,{i%2?7.0:-7.0,0.6,double(2+i)}, {0.4,0.6,0.4},25,{}},false});
    d.objects.push_back({{id++,PropKind::platform,{12,0.25,34},{3,0.25,3},100,{}},false,PlatformMotion{{0,2,0},10}});
    d.objects.push_back({{id++,PropKind::platform,{-16,0.25,38},{3,0.25,3},100,{}},false,PlatformMotion{{8,0,0},20}});
    for(int i=0;i<16;++i)d.objects.push_back({{id++,PropKind::container,{i%2?20.0:-20.0,1.0,double(2+2*i)},{0.5,1,0.75},100,{}},true});
    d.goals.clear();d.time_limit=0;
    return d;
}
enum class Result {running,success,timeout,failed};
class Mission {
    std::vector<Goal> goals_;
    double limit_{},elapsed_{},hold_{};
    std::size_t next_{};
    Result result_=Result::running;
public:
    explicit Mission(const Definition& d):goals_(d.goals),limit_(d.time_limit){}
    Result result()const{return result_;}
    std::size_t completed()const{return next_;}
    std::size_t total()const{return goals_.size();}
    double elapsed()const{return elapsed_;}
    double hold()const{return hold_;}
    const Goal* active_goal()const{return result_==Result::running&&next_<goals_.size()?&goals_[next_]:nullptr;}
    Result tick(const Vehicle& v,double dt){
        if(result_!=Result::running||!range(dt,0,1.0/30))return result_;
        elapsed_+=dt;
        if(limit_>0&&elapsed_>=limit_){result_=Result::timeout;return result_;}
        if(next_==goals_.size())return result_; // sandbox without objectives
        if(!v.cab_operational()){result_=Result::failed;return result_;}
        const auto& g=goals_[next_];
        const Body* b=g.body?v.world().body(g.body):&v.body();
        if(!b){result_=Result::failed;return result_;}
        const auto delta=b->pose().center-g.center;
        const bool condition=g.condition==CargoCondition::any||
            (g.condition==CargoCondition::attached?v.cargo_attached(g.body):v.cargo_free(g.body));
        if(condition&&std::hypot(delta.x,delta.z)<=g.radius&&std::abs(delta.y)<=g.vertical&&norm(b->velocity())<=g.max_speed){
            hold_+=dt;
            if(hold_+1e-9>=g.dwell){hold_=0;if(++next_==goals_.size())result_=Result::success;}
        }else hold_=0;
        return result_;
    }
};
}
