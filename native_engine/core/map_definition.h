#pragma once
#include "vehicle_physics.h"
#include "blueprint_json.h"
namespace cv::maps {
using namespace cv::physics;
// IDs 1000+ reserve the vehicle/fracture ID space. No executable scripts.
// 65x65 remains within the existing JSON node/byte and replay terrain budgets.
inline constexpr unsigned max_map_dimension=65;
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
struct Rules {
    unsigned max_components{};
    double max_mass{},min_block_integrity{},gold_seconds{},silver_seconds{};
    bool enabled()const{return max_components||max_mass||min_block_integrity||gold_seconds||silver_seconds;}
};
// Ground-relative X/Z coordinates. The ordinary map spawn remains the player start.
struct TankScenario {
    unsigned seconds=120,profile=0;
    bool survive=false;
    std::vector<Vec3> rivals,patrol,cover;
    static constexpr double cover_radius=3;
    static constexpr unsigned cover_limit=6;
    bool valid()const{
        const auto point=[](Vec3 p){return finite(p)&&p.y==0&&std::abs(p.x)<=1000&&std::abs(p.z)<=1000;};
        return seconds>=30&&seconds<=120&&profile<=3&&rivals.size()<=3&&patrol.size()<=8&&
            cover.size()<=cover_limit&&std::all_of(cover.begin(),cover.end(),point)&&
            std::all_of(rivals.begin(),rivals.end(),point)&&std::all_of(patrol.begin(),patrol.end(),point);
    }
};
struct Definition {
    Vec3 spawn{0,1,0};
    Terrain terrain;
    std::vector<Object> objects;
    std::vector<BridgeDesc> bridges;
    std::vector<Link> links;
    std::vector<Goal> goals;
    double time_limit=0;
    std::vector<Target> targets;
    Rules rules{};
    std::vector<WaterRegion> water{};
    std::vector<Plant> plants{};
    std::optional<TankScenario> tanks{};
};
inline bool location(Vec3 p){return finite(p)&&std::abs(p.x)<=1000&&std::abs(p.y)<=100&&std::abs(p.z)<=1000;}
inline bool id(BodyId i){return i>=1000&&i<=1000000;}
inline bool range(double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;}
inline bool valid_rules(const Definition& d){
    const auto& r=d.rules;
    if(r.max_components>1024||!range(r.max_mass,0,100000)||!range(r.min_block_integrity,0,1)||
       !range(r.gold_seconds,0,3600)||!range(r.silver_seconds,0,3600))return false;
    if(r.enabled()&&d.goals.empty())return false;
    if((r.gold_seconds==0)!=(r.silver_seconds==0)||r.gold_seconds>r.silver_seconds)return false;
    if(d.time_limit>0&&r.silver_seconds>d.time_limit)return false;
    return true;
}
inline std::string admission(const Definition& d,const frame::Design& design){
    if(!valid_rules(d))return "Invalid contract rules";
    if(!d.rules.enabled())return {};
    frame::Index ix;if(frame::inspect(design,ix)!=frame::Fault::none)return "Invalid construction";
    if(d.rules.max_components&&design.blocks.parts.size()+design.beams.size()>d.rules.max_components)
        return "Contract component limit exceeded";
    double mass=0;
    for(const auto& p:design.blocks.parts)mass+=domain::find_spec(p.kind)->mass;
    for(const auto& beam:ix.geometry)mass+=beam.shape.mass;
    if(d.rules.max_mass>0&&mass>d.rules.max_mass+1e-8)return "Contract mass limit exceeded";
    return {};
}
inline std::optional<Ground> ground(const Definition& d){
    if(d.terrain.nx>max_map_dimension||d.terrain.nz>max_map_dimension)return std::nullopt;
    auto h=Heightfield::create(d.terrain.nx,d.terrain.nz,d.terrain.x,d.terrain.z,d.terrain.spacing,d.terrain.heights,d.terrain.materials);
    if(!h)return std::nullopt;
    Ground g;g.field=std::make_shared<const Heightfield>(std::move(*h));g.water=d.water;
    if(!d.plants.empty()){
        auto plants=PlantSet::create(d.plants);if(!plants)return std::nullopt;
        g.vegetation=std::make_shared<const PlantSet>(std::move(*plants));
    }
    if(!g.valid())return std::nullopt;
    return g;
}
// Split each existing cell into four. The original (1,0)-(0,1) diagonal
// passes through the new center vertex; bilinear interpolation would change
// the collision surface. Keep old vertices and use the exact edge midpoints.
inline bool can_refine_terrain(const Terrain& t){
    return t.nx>=2&&t.nz>=2&&t.nx<=(max_map_dimension+1)/2&&t.nz<=(max_map_dimension+1)/2&&
        range(t.spacing,0.5,10)&&t.heights.size()==t.nx*t.nz&&t.materials.size()==(t.nx-1)*(t.nz-1);
}
inline std::optional<Terrain> refined_terrain(const Terrain& t){
    if(!can_refine_terrain(t)||!Heightfield::create(t.nx,t.nz,t.x,t.z,t.spacing,t.heights,t.materials))return std::nullopt;
    Terrain out;out.nx=2*(t.nx-1)+1;out.nz=2*(t.nz-1)+1;
    out.x=t.x;out.z=t.z;out.spacing=t.spacing*0.5;
    out.heights.resize(out.nx*out.nz);out.materials.resize((out.nx-1)*(out.nz-1));
    const auto h=[&](unsigned x,unsigned z){return t.heights[z*t.nx+x];};
    for(unsigned z=0;z<out.nz;++z)for(unsigned x=0;x<out.nx;++x){
        const auto ix=x/2,iz=z/2;double value=h(ix,iz);
        if((x%2)&&(z%2))value=(h(ix+1,iz)+h(ix,iz+1))*0.5;
        else if(x%2)value=(value+h(ix+1,iz))*0.5;
        else if(z%2)value=(value+h(ix,iz+1))*0.5;
        out.heights[z*out.nx+x]=value;
    }
    for(unsigned z=0;z+1<out.nz;++z)for(unsigned x=0;x+1<out.nx;++x)
        out.materials[z*(out.nx-1)+x]=t.materials[(z/2)*(t.nx-1)+x/2];
    return out;
}
// Rock formations are baked into the authoritative collision heightfield.
// Keep a full cell of support outside the footprint and change height and
// gravel material atomically. No decorative collider or new schema needed.
inline double rock_radius(const Terrain& t,bool ridge){return t.spacing*(ridge?3.0:2.0);}
inline bool sculpt_rock(Definition& d,Vec3 point,bool ridge,unsigned variant){
    const auto g=ground(d);if(!g||!location(point)||variant>15)return false;
    const auto& t=d.terrain;
    if(t.materials.size()!=(t.nx-1)*(t.nz-1))return false;
    const double fx=(point.x-t.x)/t.spacing,fz=(point.z-t.z)/t.spacing;
    if(fx<0||fz<0||fx>t.nx-1||fz>t.nz-1)return false;
    const double x=t.x+std::round(fx)*t.spacing,z=t.z+std::round(fz)*t.spacing;
    const double rx=rock_radius(t,ridge),rz=t.spacing*(ridge?1.5:2.0);
    const double extent=rx+1.5*t.spacing;
    if(x-extent<t.x||z-extent<t.z||x+extent>t.x+(t.nx-1)*t.spacing||
        z+extent>t.z+(t.nz-1)*t.spacing)return false;
    const auto near=[&](Vec3 p,double margin){return std::hypot(x-p.x,z-p.z)<extent+margin;};
    if(near(d.spawn,4))return false;
    for(const auto& goal:d.goals)if(near(goal.center,goal.radius+2))return false;
    for(const auto& o:d.objects)if(near(o.prop.center,norm(o.prop.half)+2+
        (o.motion?norm(o.motion->travel):0)))return false;
    for(const auto& b:d.bridges){
        const auto v=b.end-b.start;const double length=v.x*v.x+v.z*v.z;
        const double u=length>1e-12?std::clamp(((x-b.start.x)*v.x+(z-b.start.z)*v.z)/length,0.0,1.0):0.0;
        if(near(b.start+v*u,b.width*0.5+2))return false;
    }
    for(const auto& l:d.links)if(near(l.pa,1)||near(l.pb,1))return false;
    for(const auto& p:d.plants)if(near(plant_position(*g,p),2))return false;
    for(const auto& w:d.water){
        const double dx=x-std::clamp(x,w.x_min,w.x_max),dz=z-std::clamp(z,w.z_min,w.z_max);
        if(std::hypot(dx,dz)<extent)return false;
    }
    Terrain next=t;std::vector<bool> raised(t.heights.size(),false);
    const double angle=double(variant)*std::acos(-1.0)/8.0,c=std::cos(angle),s=std::sin(angle);
    const double amplitude=std::clamp(t.spacing*(ridge?1.35:0.9)*(0.85+0.02*variant),0.8,8.0);
    bool changed=false;
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double dx=t.x+ix*t.spacing-x,dz=t.z+iz*t.spacing-z;
        const double u=std::abs(c*dx+s*dz)/rx,v=std::abs(-s*dx+c*dz)/rz;
        const double q=std::max({u,v,0.75*(u+v)});
        if(q>=1)continue;
        // A broad faceted summit and steep tapered flanks, with a second
        // profile for elongated ridges. Round to stable millimetre samples.
        const double profile=q<0.30?1.0-0.12*q/0.30:0.88*(1-q)/0.70;
        const auto k=iz*t.nx+ix;
        const double delta=std::round(amplitude*profile*1000)/1000;
        if(delta<=0)continue;
        const double h=next.heights[k]+delta;
        if(!range(h,-20,20))return false;
        next.heights[k]=h;raised[k]=true;changed=true;
    }
    if(!changed)return false;
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const auto k=iz*t.nx+ix;
        if(raised[k]||raised[k+1]||raised[k+t.nx]||raised[k+t.nx+1])next.materials[iz*(t.nx-1)+ix]=Surface::gravel;
    }
    d.terrain=std::move(next);return true;
}
// Derive static trunks only after user objects and bridges reserve their
// IDs. The same ordered allocator is used for validation, solo and LAN.
namespace detail {
template<class Add>
inline bool add_map_tree_obstacles_with_ground(const Definition& d,const Ground& g,const World& world,Add add){
    BodyId next=800000;
    for(const auto& plant:d.plants)if(solid_tree(plant)){
        const auto p=plant_position(g,plant);
        // Keep placement records on unsuitable terrain, but disable both
        // collider and foliage until the ground is suitable again.
        if(!plant_visible_on_ground(g,p))continue;
        if(std::hypot(p.x-d.spawn.x,p.z-d.spawn.z)<4)return false;
        for(const auto& goal:d.goals)if(std::hypot(p.x-goal.center.x,p.z-goal.center.z)<goal.radius+2)return false;
        for(const auto& o:d.objects)if(std::hypot(p.x-o.prop.center.x,p.z-o.prop.center.z)<norm(o.prop.half)+2+
            (o.motion?norm(o.motion->travel):0))return false;
        for(const auto& bridge:d.bridges){
            const auto v=bridge.end-bridge.start;
            const double length=v.x*v.x+v.z*v.z;
            if(length<=1e-12)continue;
            const double t=std::clamp(((p.x-bridge.start.x)*v.x+(p.z-bridge.start.z)*v.z)/length,0.0,1.0);
            if(std::hypot(p.x-bridge.start.x-t*v.x,p.z-bridge.start.z-t*v.z)<bridge.width*0.5+2)return false;
        }
        const double s=plant_scale(plant),radius=0.19*s,half=1.125*s;
        // Reject intersecting trunks even for externally authored maps.
        for(const auto& [id,shape]:world.obstacles())if(world.tree_obstacle(id)&&
            std::hypot(p.x-shape.center.x,p.z-shape.center.z)<radius+shape.half.x+0.05)return false;
        while(next<801024&&!world.id_available(next))++next;
        if(next>=801024||!add(next++,p+Vec3{0,0.975*s,0},radius,half))return false;
    }
    return true;
}
inline std::optional<World> compile_world_with_ground(const Definition& d,const Ground& terrain_ground){
    if((d.tanks&&!d.tanks->valid())||!location(d.spawn)||!valid_rules(d)||d.objects.size()>128||d.bridges.size()>8||d.links.size()>128||d.goals.size()>64||d.targets.size()>32||!range(d.time_limit,0,3600))return std::nullopt;
    World w;
    for(const auto& o:d.objects){
        const auto& p=o.prop;
        if(!id(p.id)||!location(p.center)||!range(p.mass,0.1,100000)||static_cast<unsigned>(p.kind)>static_cast<unsigned>(PropKind::boulder))return std::nullopt;
        if(o.motion){
            if(o.fixed||p.kind!=PropKind::platform||!location(p.center+o.motion->travel)||!w.add_platform(p.id,p.center,p.half,p.rotation,*o.motion))return std::nullopt;
        }else if(o.fixed){
            if(round_prop(p.kind)){
                if(std::abs(p.half.x-p.half.z)>1e-8)return std::nullopt;
                const bool ok=p.kind==PropKind::boulder?w.add_static_rock(p.id,p.center,p.half.x,p.half.y,p.rotation):
                    w.add_static_cylinder(p.id,p.center,p.half.x,p.half.y,p.rotation);
                if(!ok)return std::nullopt;
            }else if(!w.add_obstacle(p.id,p.center,p.half,p.rotation))return std::nullopt;
        }else if(!add_prop(w,p))return std::nullopt;
    }
    for(const auto& b:d.bridges){
        if(!id(b.first_id)||b.segments>32||b.first_id+b.segments>1000001||!location(b.start)||!location(b.end)||!add_bridge(w,b))return std::nullopt;
    }
    if(!add_map_tree_obstacles_with_ground(d,terrain_ground,w,[&](BodyId id,Vec3 p,double r,double h){return w.add_tree_obstacle(id,p,r,h);}))return std::nullopt;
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
} // namespace detail
// Existing public callers still validate their own ground.
template<class Add>
inline bool add_map_tree_obstacles(const Definition& d,const World& world,Add add){
    if(std::none_of(d.plants.begin(),d.plants.end(),solid_tree))return true;
    const auto g=ground(d);if(!g)return false;
    return detail::add_map_tree_obstacles_with_ground(d,*g,world,add);
}
inline std::optional<World> compile_world(const Definition& d){
    const auto g=ground(d);if(!g)return std::nullopt;
    return detail::compile_world_with_ground(d,*g);
}
inline bool valid(const Definition& d){return compile_world(d).has_value();}
// Construct a disposable candidate. Failure never mutates the active session.
inline std::optional<Vehicle> instantiate(const Definition& d,const frame::Design& design){
    const auto g=ground(d);
    if(!g||!detail::compile_world_with_ground(d,*g)||!admission(d,design).empty())return std::nullopt;
    auto v=Vehicle::create_hybrid(design,d.spawn);if(!v)return std::nullopt;
    for(const auto& o:d.objects){
        const auto& p=o.prop;
        bool ok=o.motion?v->add_platform(p,*o.motion):o.fixed?(p.kind==PropKind::boulder?v->add_static_rock(p.id,p.center,p.half.x,p.half.y,p.rotation):p.kind==PropKind::barrel?v->add_static_cylinder(p.id,p.center,p.half.x,p.half.y,p.rotation):v->add_obstacle(p.id,p.center,p.half,p.rotation)):v->add_prop(p);
        if(!ok)return std::nullopt;
    }
    for(const auto& b:d.bridges)if(!v->add_bridge(b))return std::nullopt;
    if(!detail::add_map_tree_obstacles_with_ground(d,*g,v->world(),[&](BodyId id,Vec3 p,double r,double h){return v->add_tree_obstacle(id,p,r,h);}))return std::nullopt;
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
enum class Medal {none,bronze,silver,gold};
// All objective clocks receive positive simulation steps. The small absolute
// tolerance absorbs binary64 accumulation at the exact declared deadline.
inline bool objective_step(double dt){return std::isfinite(dt)&&dt>0&&dt<=1.0/30;}
inline bool objective_deadline(double elapsed,double limit){return limit>0&&elapsed+1e-9>=limit;}
class Mission {
    std::vector<Goal> goals_;
    double limit_{},elapsed_{},hold_{};
    std::size_t next_{};
    Result result_=Result::running;
    Rules rules_;
    Medal medal_=Medal::none;
    double integrity_=1;
public:
    explicit Mission(const Definition& d):goals_(d.goals),limit_(d.time_limit),rules_(d.rules){}
    Result result()const{return result_;}
    std::size_t completed()const{return next_;}
    std::size_t total()const{return goals_.size();}
    double elapsed()const{return elapsed_;}
    double hold()const{return hold_;}
    double integrity()const{return integrity_;}
    const Rules& rules()const{return rules_;}
    bool freight()const{return std::any_of(goals_.begin(),goals_.end(),[](const auto& g){return g.body!=0;});}
    std::optional<std::string> career_record()const{
        if(goals_.empty()||result_==Result::running||!std::isfinite(elapsed_)||elapsed_<0||elapsed_>86400)return std::nullopt;
        const char* outcome=result_==Result::success?"SUCCESS":result_==Result::timeout?"TIMEOUT":"FAILED";
        return std::string(freight()?"FREIGHT":"ENGINEERING")+"\t"+outcome+"\t"+std::to_string(std::llround(elapsed_*120))+
            "\t"+std::to_string(static_cast<unsigned>(medal_))+"\t"+std::to_string(next_)+"\t"+std::to_string(goals_.size())+"\t0";
    }
    Medal medal()const{return medal_;}
    const char* medal_name()const{switch(medal_){case Medal::gold:return "gold";case Medal::silver:return "silver";case Medal::bronze:return "bronze";default:return "none";}}
    const Goal* active_goal()const{return result_==Result::running&&next_<goals_.size()?&goals_[next_]:nullptr;}
    struct GoalStatus {double distance{},height_error{},speed{};bool condition{},inside{};};
    std::optional<GoalStatus> goal_status(const Vehicle& v)const{
        const auto* g=active_goal();if(!g)return std::nullopt;
        const Body* b=g->body?v.world().body(g->body):&v.body();
        if(!b)return std::nullopt;
        const auto delta=b->pose().center-g->center;
        const double distance=std::hypot(delta.x,delta.z),height=std::abs(delta.y),speed=norm(b->velocity());
        const bool condition=g->condition==CargoCondition::any||
            (g->condition==CargoCondition::attached?v.cargo_attached(g->body):v.cargo_free(g->body));
        return GoalStatus{distance,height,speed,condition,distance<=g->radius&&height<=g->vertical};
    }
    Result tick(const Vehicle& v,double dt,bool progress_allowed=true){
        if(result_!=Result::running||!objective_step(dt))return result_;
        elapsed_+=dt;
        if(objective_deadline(elapsed_,limit_)){result_=Result::timeout;return result_;}
        if(next_==goals_.size())return result_; // sandbox without objectives
        integrity_=v.block_integrity();
        if(!v.cab_operational()||integrity_+1e-9<rules_.min_block_integrity){result_=Result::failed;return result_;}
        if(!progress_allowed){hold_=0;return result_;}
        const auto& g=goals_[next_];
        const auto status=goal_status(v);
        if(!status){result_=Result::failed;return result_;}
        if(status->condition&&status->inside&&status->speed<=g.max_speed){
            hold_+=dt;
            if(hold_+1e-9>=g.dwell){hold_=0;if(++next_==goals_.size()){
                result_=Result::success;medal_=rules_.gold_seconds>0&&elapsed_<=rules_.gold_seconds?Medal::gold:
                    rules_.silver_seconds>0&&elapsed_<=rules_.silver_seconds?Medal::silver:Medal::bronze;
            }}
        }else hold_=0;
        return result_;
    }
};
}
