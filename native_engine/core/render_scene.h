#pragma once
#include "vehicle_physics.h"
namespace cv::render {
using namespace cv::physics;
enum class Kind {part,beam,wheel,prop,obstacle,flex};
struct Key {Kind kind{};std::uint32_t id{};std::uint32_t piece{};std::uint32_t player{};auto operator<=>(const Key&)const=default;};
struct Instance {
    Key key;
    BodyId owner{};
    Box shape;
    Vec3 color{0.6,0.6,0.6};
    // Render-only catalog identity. Points into the immutable catalog;
    // old snapshots and network/replay decoders default to legacy geometry.
    std::string_view visual_id{};
    std::array<Vec3,3> visual_axes{{{1,0,0},{0,1,0},{0,0,1}}};
    bool grip_closed=false;
    double visual_health=1.0;
    // Electrical state: -1 means an unrecorded/catalog preview.
    // CRF3 and LAN visual-state envelopes quantize it to one byte.
    double electrical_level=-1.0;
    // Angle normalized from [-pi,pi] to [0,1]; -1 is unknown.
    // Rotating parts and electrical parts share a single wire byte.
    double motion_level=-1.0;
};
inline constexpr std::string_view rock_visual="map_boulder";
inline constexpr Vec3 rock_color{0.51,0.49,0.45};
inline bool rotating_model(std::string_view id){return id=="turret"||id=="servo"||id=="servo_heavy";}
inline double angle_level(double angle){
    const auto pi=std::acos(-1.0);
    return std::isfinite(angle)?(std::clamp(angle,-pi,pi)+pi)/(2*pi):-1.0;
}
inline double model_angle(double level){
    return std::isfinite(level)&&level>=0?(2*std::clamp(level,0.0,1.0)-1)*std::acos(-1.0):0.0;
}
struct Segment {Vec3 a,b;};
// Actual chassis face, suspension tower and interpolated rotating hub.
// Local presentation data; never creates a second rigid body or collider.
struct WheelMountVisual {Vec3 attachment,mount,hub;Key key{Kind::wheel,0,0,0};};
struct Scene {
    std::vector<Instance> instances;
    std::vector<Segment> ropes;
    std::vector<Segment> springs;
    // Presentation metadata; visual replay and LAN envelopes carry it.
    // Base snapshots intentionally omit it.
    std::vector<Segment> actuator_rods;
    std::vector<WheelMountVisual> wheel_mounts;
};
inline double alpha_value(double a){return std::isfinite(a)?std::clamp(a,0.0,1.0):1.0;}
inline Quat interpolate(Quat a,Quat b,double t){
    if(a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z<0)b={-b.w,-b.x,-b.y,-b.z};
    return normalized(Quat{a.w+(b.w-a.w)*t,a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t}).value_or(b);
}
inline Pose interpolated(const Body& body,double alpha){
    const auto& a=body.previous_pose();const auto& b=body.pose();
    const auto t=alpha_value(alpha);
    return {a.center+(b.center-a.center)*t,interpolate(a.rotation,b.rotation,t)};
}
inline Vec3 at_local(const Pose& pose,Vec3 p){return pose.center+rotate(pose.rotation,p);}
inline Vec3 at_design(const Body& body,const Pose& pose,Vec3 p){return at_local(pose,body.local_point(body.world_point(p)));}
inline std::array<Vec3,3> axes(Quat q){return {rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1})};}
inline std::array<Vec3,3> part_visual_axes(unsigned yaw,Quat q={}){
    const auto& b=domain::bases.at(yaw);
    const auto v=[](vehicle::Cell c){return Vec3{double(c.x),double(c.y),double(c.z)};};
    return {rotate(q,v(b.x)),rotate(q,v(b.y)),rotate(q,v(b.z))};
}
inline Vec3 health_color(Vec3 c,double h){return c*(0.35+0.65*std::clamp(h,0.0,1.0));}
inline Vec3 surface_color(Surface s){
    switch(s){
        case Surface::grass:return {0.25,0.43,0.17};
        case Surface::gravel:return {0.52,0.48,0.4};
        case Surface::mud:return {0.38,0.24,0.13};
        case Surface::ice:return {0.62,0.78,0.86};
        case Surface::sand:return {0.76,0.61,0.35};
        default:return {0.30,0.31,0.33};
    }
}
// Owned CPU snapshot: no pointers into physics, no GL calls. The caller
// captures at a tick boundary, then transfers it to the graphics consumer.
inline std::map<BodyId,Pose> capture_poses(const World& world,double alpha){
    std::map<BodyId,Pose> poses;
    for(const auto& [id,b]:world.bodies())poses.emplace(id,interpolated(b,alpha));
    return poses;
}
// Flat sorted pose table: bounded by actual body count, never by ID.
// World::bodies() is ordered by BodyId.
class PoseTable {
    std::vector<std::pair<BodyId,Pose>> rows_;
    auto find(BodyId id)const{
        return std::lower_bound(rows_.begin(),rows_.end(),id,[](const auto& row,BodyId key){return row.first<key;});
    }
public:
    void rebuild(const World& world,double alpha){
        rows_.clear();rows_.reserve(world.bodies().size());
        for(const auto& [id,body]:world.bodies())rows_.emplace_back(id,interpolated(body,alpha));
    }
    const Pose* get(BodyId id)const{
        const auto p=find(id);return p!=rows_.end()&&p->first==id?&p->second:nullptr;
    }
    bool contains(BodyId id)const{return get(id)!=nullptr;}
    const Pose& at(BodyId id)const{
        const auto* p=get(id);if(!p)throw std::out_of_range("render pose ID");
        return *p;
    }
    std::size_t capacity()const{return rows_.capacity();}
};
inline const Pose* pose_if(const PoseTable& poses,BodyId id){return poses.get(id);}
inline const Pose* pose_if(const std::map<BodyId,Pose>& poses,BodyId id){
    const auto p=poses.find(id);return p==poses.end()?nullptr:&p->second;
}
struct CaptureScratch {
    PoseTable poses;
    std::vector<BodyId> owned;
    std::vector<const WheelState*> wheels;
    void rebuild(const World& world,double alpha){
        poses.rebuild(world,alpha);owned.clear();wheels.clear();
    }
};
// Sorted unique ownership index; retain capacity without tree nodes.
class BodyMarks {
    std::vector<BodyId>& ids_;
public:
    explicit BodyMarks(std::vector<BodyId>& ids):ids_(ids){}
    void insert(BodyId id){
        auto it=std::lower_bound(ids_.begin(),ids_.end(),id);
        if(it==ids_.end()||*it!=id)ids_.insert(it,id);
    }
    bool contains(BodyId id)const{return std::binary_search(ids_.begin(),ids_.end(),id);}
};
template<class Poses,class Marks>
inline void capture_vehicle(Scene& scene,const Vehicle& v,const Poses& poses,double t,Marks& vehicle_bodies,std::uint32_t player=0,
                            std::vector<const WheelState*>* scratch=nullptr){
    const auto& world=v.world();
    // Cache the last rigid cluster only for this capture call. Many
    // adjacent parts share it; no body/pose pointers survive the frame.
    BodyId last_id{};
    const Body* body=nullptr;
    const Pose* body_pose=nullptr;
    std::optional<std::array<Vec3,3>> body_basis,visual_basis;
    unsigned last_yaw{};
    const auto select_body=[&](BodyId id){
        if(body&&last_id==id)return true;
        body=world.body(id);body_pose=nullptr;
        body_basis.reset();visual_basis.reset();
        if(!body)return false;
        last_id=id;body_pose=&poses.at(id);
        vehicle_bodies.insert(id);
        return true;
    };
    std::vector<const WheelState*> local;
    auto& wheels=scratch?*scratch:local;
    wheels.clear();wheels.reserve(v.wheels().size());
    for(const auto& w:v.wheels())wheels.push_back(&w);
    std::sort(wheels.begin(),wheels.end(),[](const auto* a,const auto* b){
        return a->id<b->id||(a->id==b->id&&a<b);
    });
    for(const auto& p:v.design().parts){
        auto id=v.part_owner(p.id);if(!id||!select_body(*id))continue;
        const auto& pose=*body_pose;
        const auto& spec=*domain::find_spec(p.kind);
        auto wheel=std::lower_bound(wheels.begin(),wheels.end(),p.id,[](const auto* w,PartId id){return w->id<id;});
        if(wheel!=wheels.end()&&(*wheel)->id==p.id){
            const auto& w=**wheel;
            const double length=w.previous_length+(w.suspension_length-w.previous_length)*t;
            const double steer=w.previous_angle+(w.angle-w.previous_angle)*t;
            const double spin=w.previous_rotation+std::remainder(w.rotation-w.previous_rotation,2*std::acos(-1.0))*t;
            const auto orientation=pose.rotation*rotation_delta({0,1,0},steer)*rotation_delta({1,0,0},spin);
            const auto a=axes(orientation);
            const auto mount=at_design(*body,pose,w.mount);
            auto center=mount-rotate(pose.rotation,{0,1,0})*length;
            if(w.attached)scene.wheel_mounts.push_back({at_design(*body,pose,w.attachment),mount,center,{Kind::wheel,p.id,0,player}});
            scene.instances.push_back({{Kind::wheel,p.id,0,player},*id,{center,{w.radius,tire_half_width,w.radius},{a[2],a[0],a[1]},ShapeKind::prism24},domain::paint_color({0.12,0.13,0.15},p.settings),spec.id,a,false,v.damage().health(p.id)});
            continue;
        }
        const auto grip=spec.equipment=="gripper"?v.grip_state(p.id):std::optional<GripTelemetry>{};
        double electrical_level=-1;
        if(spec.id=="switch")electrical_level=v.energy().switch_closed(p.id)?1:0;
        else if(spec.id=="lamp")electrical_level=v.energy().alive(p.id)?v.energy().powered(p.id):0;
        else if(spec.capacity>0)electrical_level=std::clamp(v.energy().charge(p.id)/spec.capacity,0.0,1.0);
        double motion_level=-1;
        if(rotating_model(spec.id)){
            const auto angle=spec.id=="turret"?v.turret_angle(p.id):v.actuator_position(p.id);
            if(angle)motion_level=angle_level(*angle);
        }
        if(!body_basis)body_basis=axes(pose.rotation);
        if(!visual_basis||last_yaw!=p.yaw){
            visual_basis=part_visual_axes(p.yaw,pose.rotation);last_yaw=p.yaw;
        }
        const auto& body_axes=*body_basis;
        const auto& visual_axes=*visual_basis;
        const auto health=v.damage().health(p.id);
        const auto color=health_color(domain::paint_color(spec.color,p.settings),health);
        std::uint32_t piece=0;
        domain::for_each_footprint(spec,p.anchor,p.yaw,[&](vehicle::Cell cell){
            const auto center=at_design(*body,pose,{double(cell.x),double(cell.y),double(cell.z)});
            scene.instances.push_back({{Kind::part,p.id,piece++,player},*id,{center,{0.5,0.5,0.5},body_axes},color,spec.id,visual_axes,grip&&grip->attached,health,electrical_level,motion_level});
        });
    }
    if(v.hybrid_design()){
        for(const auto& g:v.beam_geometry()){
            auto id=v.beam_owner(g.id);if(!id||!select_body(*id))continue;
            const auto& pose=*body_pose;
            auto a=g.shape.axes;for(auto& x:a)x=rotate(pose.rotation,x);
            const auto center=at_design(*body,pose,g.shape.center);
            const auto health=v.beam_health(g.id);
            scene.instances.push_back({{Kind::beam,g.id,0,player},*id,{center,g.shape.half,a},health_color({0.65,0.7,0.74},health),{},a,false,health});
        }
    }
    // Do not retain pointers to wheel state across ticks.
    wheels.clear();
}
template<class Poses,class Marks>
inline void capture_environment(Scene& scene,const World& world,const Poses& poses,const Marks& vehicle_bodies){
    for(const auto& [id,b]:world.bodies())if(!vehicle_bodies.contains(id)){
        const auto& pose=poses.at(id);
        const auto body_axes=axes(pose.rotation);
        for(std::size_t i=0;i<b.local_cells().size();++i){
            auto a=body_axes;
            if(!b.local_axes().empty())for(std::size_t k=0;k<3;++k)a[k]=rotate(pose.rotation,b.local_axes()[i][k]);
            scene.instances.push_back({{Kind::prop,id,static_cast<std::uint32_t>(i)},id,{at_local(pose,b.local_cells()[i]),b.local_half_extents()[i],a,b.shape_kind()},world.rock_object(id)?rock_color:Vec3{0.6,0.42,0.24},world.rock_object(id)?rock_visual:std::string_view{}});
        }
    }
    for(const auto& [id,box]:world.obstacles())scene.instances.push_back({{Kind::obstacle,id,0},0,box,world.rock_object(id)?rock_color:world.tree_obstacle(id)?Vec3{0.25,0.14,0.07}:world.moving_platform(id)?Vec3{0.25,0.55,0.8}:Vec3{0.48,0.49,0.51},world.rock_object(id)?rock_visual:std::string_view{}});
    // Resolve each endpoint once; a zero second ID for rope/spring
    // is the original world-space anchor, not a missing body.
    const auto append_segment=[&](auto& out,const auto& joint){
        const auto* a=pose_if(poses,joint.a);
        const auto* b=joint.b?pose_if(poses,joint.b):nullptr;
        if(!a||(joint.b&&!b))return;
        out.push_back({at_local(*a,joint.local_a),b?at_local(*b,joint.local_b):joint.local_b});
    };
    for(const auto& r:world.ropes())if(!r.broken)append_segment(scene.ropes,r);
    for(const auto& s:world.springs())if(!s.broken)append_segment(scene.springs,s);
    for(const auto& j:world.actuators())if(!j.broken&&j.kind==JointKind::slider){
        const auto* pa=pose_if(poses,j.a);const auto* pb=pose_if(poses,j.b);
        if(!pa||!pb)continue;
        const auto a=at_local(*pa,j.local_a),b=at_local(*pb,j.local_b);
        if(finite(a)&&finite(b)&&norm(b-a)>1e-7)scene.actuator_rods.push_back({a,b});
    }
}
inline void sort_scene(Scene& scene){
    std::sort(scene.instances.begin(),scene.instances.end(),[](const auto& a,const auto& b){return a.key<b.key;});
    std::sort(scene.wheel_mounts.begin(),scene.wheel_mounts.end(),[](const auto& a,const auto& b){return a.key<b.key;});
}
// Match the exact geometry decision used by both snapshot consumers.
// For wheels a change of visual model is also a discrete topology change.
inline bool blendable_instance(const Instance& base,const Instance& other,bool require_visual=false){
    return base.key==other.key&&base.owner==other.owner&&
        (!(require_visual||base.key.kind==Kind::wheel)||base.visual_id==other.visual_id)&&
        base.shape.kind==other.shape.kind&&norm(base.shape.half-other.shape.half)<=0.001&&
        norm(base.shape.center-other.shape.center)<=5;
}
// Interpolate direction and length independently: lerping endpoints
// directly shrinks the rigid bracket when the chassis rotates. A nearly
// opposite direction has no unique path, so keep a discrete direction.
inline Vec3 blend_mount_offset(Vec3 a,Vec3 b,double t){
    const double na=norm(a),nb=norm(b);
    if(na<1e-8||nb<1e-8)return a+(b-a)*t;
    const auto direction=a/na*(1-t)+b/nb*t;
    const double n=norm(direction);
    const auto unit=n>1e-6?direction/n:(t<0.5?a/na:b/nb);
    return unit*(na+(nb-na)*t);
}
// Call before changing instance centers. Walk sorted sequences without
// a lookup allocation; preserve the base frame's discrete attachment
// presence and owner (earlier for replay, newest for LAN).
inline void blend_wheel_mounts(Scene& out,const Scene& other,double weight){
    const auto t=alpha_value(weight);
    if(t<=0)return;
    auto next=other.wheel_mounts.begin();
    auto hub=out.instances.begin();
    auto other_hub=other.instances.begin();
    for(auto& wheel:out.wheel_mounts){
        while(hub!=out.instances.end()&&hub->key<wheel.key)++hub;
        while(other_hub!=other.instances.end()&&other_hub->key<wheel.key)++other_hub;
        if(hub==out.instances.end()||other_hub==other.instances.end()||hub->key!=wheel.key||
           other_hub->key!=wheel.key||!blendable_instance(*hub,*other_hub))continue;
        const auto center=hub->shape.center+(other_hub->shape.center-hub->shape.center)*t;
        while(next!=other.wheel_mounts.end()&&next->key<wheel.key)++next;
        if(next==other.wheel_mounts.end()||next->key!=wheel.key){
            // A legacy/base packet has no mount metadata. Keep the known
            // bracket shape rigidly attached to the blended hub.
            const auto delta=center-wheel.hub;
            wheel.attachment=wheel.attachment+delta;wheel.mount=wheel.mount+delta;
        }else{
            const auto shaft=blend_mount_offset(wheel.mount-wheel.hub,next->mount-next->hub,t);
            const auto bracket=blend_mount_offset(wheel.attachment-wheel.mount,next->attachment-next->mount,t);
            wheel.mount=center+shaft;wheel.attachment=wheel.mount+bracket;
        }
        wheel.hub=center;
    }
}
inline void clear_scene(Scene& scene){
    scene.instances.clear();scene.ropes.clear();scene.springs.clear();scene.actuator_rods.clear();scene.wheel_mounts.clear();
}
inline void capture_into(Scene& scene,const Vehicle& v,double alpha=1,CaptureScratch* reuse=nullptr){
    clear_scene(scene);const auto t=alpha_value(alpha);
    CaptureScratch local;auto& scratch=reuse?*reuse:local;
    scratch.rebuild(v.world(),t);
    BodyMarks bodies(scratch.owned);
    capture_vehicle(scene,v,scratch.poses,t,bodies,0,&scratch.wheels);
    capture_environment(scene,v.world(),scratch.poses,bodies);
    sort_scene(scene);
}
inline Scene capture(const Vehicle& v,double alpha=1){
    Scene scene;capture_into(scene,v,alpha);return scene;
}
} // namespace cv::render
