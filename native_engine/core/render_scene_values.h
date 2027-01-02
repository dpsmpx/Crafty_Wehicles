#pragma once
#include "collision.h"
#include "physics_ids.h"
#include "legacy_catalog.h"
#include <string_view>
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
    double barrel_elevation{}; // Local view only. CRF3/LAN encode yaw only.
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
    // Local presentation only. Never count decorative treads against
    // authoritative body, network instance or replay frame limits.
    std::vector<Box> track_links{};
};
inline double alpha_value(double a){return std::isfinite(a)?std::clamp(a,0.0,1.0):1.0;}
inline Quat interpolate(Quat a,Quat b,double t){
    if(a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z<0)b={-b.w,-b.x,-b.y,-b.z};
    return normalized(Quat{a.w+(b.w-a.w)*t,a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t}).value_or(b);
}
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
    scene.instances.clear();scene.ropes.clear();scene.springs.clear();scene.actuator_rods.clear();scene.wheel_mounts.clear();scene.track_links.clear();
}
} // namespace cv::render
