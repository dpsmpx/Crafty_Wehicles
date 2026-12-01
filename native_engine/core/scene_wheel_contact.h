#pragma once
#include "physics_world.h"
namespace cv::physics {
struct RayHit {double distance{};Vec3 point{},normal{};};
// Slab intersection in the oriented box basis. Only entering surfaces
// are returned; an origin already inside does not create an exit contact.
inline std::optional<RayHit> ray_box(const Box& box,Vec3 origin,Vec3 direction,double max_distance){
    if(!finite(origin)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(max_distance)||max_distance<0)return std::nullopt;
    const auto offset=origin-box.center;
    if(box.kind==ShapeKind::prism24){
        double enter=0,exit=max_distance;Vec3 normal{};
        const auto plane=[&](Vec3 n,double h){
            const double o=dot(offset,n)-h,d=dot(direction,n);
            if(std::abs(d)<1e-10)return o<=0;
            const double t=-o/d;
            if(d<0){if(t>=enter){enter=t;normal=n;}}
            else exit=std::min(exit,t);
            return enter<=exit;
        };
        if(!plane(box.axes[1],box.half.y)||!plane(box.axes[1]*(-1),box.half.y))return std::nullopt;
        for(auto n:prism_normals())if(!plane(radial_world(box,n),prism_apothem(box.half.x)))return std::nullopt;
        if(norm(normal)<0.5)return std::nullopt;
        return RayHit{enter,origin+direction*enter,normal};
    }
    const std::array<double,3> half{box.half.x,box.half.y,box.half.z};
    double near=0,far=max_distance;Vec3 normal{};
    for(std::size_t i=0;i<3;++i){
        double o=dot(offset,box.axes[i]),d=dot(direction,box.axes[i]);
        if(std::abs(d)<1e-10){if(std::abs(o)>half[i])return std::nullopt;continue;}
        double lo=(-half[i]-o)/d,hi=(half[i]-o)/d;
        auto n=box.axes[i]*(-1);
        if(lo>hi){std::swap(lo,hi);n=box.axes[i];}
        if(lo>=near){near=lo;normal=n;}
        far=std::min(far,hi);
        if(near>far)return std::nullopt;
    }
    if(norm(normal)<0.5)return std::nullopt;
    return RayHit{near,origin+direction*near,normal};
}
// Forward proximity sensor: nearest solid surface or terrain. No detection
// through obstacles, no dependence on object IDs. Heightfield crossing uses
// bounded sampling rather than exact triangle traversal.
inline double proximity(const World& world,const Ground& ground,Vec3 start,Vec3 direction,double range=8){
    if(!finite(start)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(range)||range<=0||range>20||!ground.valid())return 0;
    double nearest=range;
    auto cast=[&](const Box& box){if(auto h=ray_box(box,start,direction,nearest))nearest=h->distance;};
    for(const auto& [id,box]:world.obstacles()){(void)id;cast(box);}
    for(const auto& [id,b]:world.bodies()){(void)id;for(const auto& box:collider(b).boxes)cast(box);}
    auto gap=[&](double t){const auto p=start+direction*t;return p.y-ground.sample(p).height;};
    if(gap(0)<=0)return 1;
    const double limit=nearest;
    for(unsigned i=1;i<=64;++i){
        const double t=limit*double(i)/64;
        if(gap(t)<=0){
            double lo=limit*double(i-1)/64,hi=t;
            for(int k=0;k<12;++k){const double mid=(lo+hi)*0.5;if(gap(mid)>0)lo=mid;else hi=mid;}
            nearest=hi;break;
        }
    }
    return std::clamp(1-nearest/range,0.0,1.0);
}
// Match the existing vertical radius approximation: cast from one
// radius above the fully compressed wheel's bottom, along suspension.
inline std::optional<WheelHit> scene_wheel_contact(const World& world,const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length){
    auto best=wheel_contact(ground,mount,up,radius,max_length);
    if(!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return best;
    const auto origin=mount+up*radius-Vec3{0,radius,0};
    for(const auto& [id,box]:world.obstacles()){
        (void)id;
        auto hit=ray_box(box,origin,up*(-1),max_length+radius);
        if(!hit||hit->normal.y<0.15)continue;
        const double length=hit->distance-radius;
        if(!best||length<best->length)best=WheelHit{length,hit->point,hit->normal,Surface::asphalt};
    }
    return best;
}
struct SceneWheelHit {WheelHit hit;BodyId dynamic_body{};Vec3 surface_velocity{};};
// Only explicit map props participate. Own vehicle clusters are excluded.
inline std::optional<SceneWheelHit> dynamic_wheel_contact(const World& world,const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length,const std::vector<BodyId>& props){
    std::optional<SceneWheelHit> best;
    if(auto h=wheel_contact(ground,mount,up,radius,max_length))best=SceneWheelHit{*h,0,{}};
    if(!finite(mount)||!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return best;
    const auto origin=mount+up*radius-Vec3{0,radius,0};
    for(const auto& [id,box]:world.obstacles()){
        auto hit=ray_box(box,origin,up*(-1),max_length+radius);
        if(!hit||hit->normal.y<0.15)continue;
        const double length=hit->distance-radius;
        if(!best||length<best->hit.length)best=SceneWheelHit{{length,hit->point,hit->normal,Surface::asphalt},0,world.kinematic_velocity(id).value_or(Vec3{})};
    }
    for(auto id:props){
        auto* body=world.body(id);if(!body)continue;
        // Map props currently have one convex primitive. Compound vehicle raycasts are not
        // performed here.
        for(const auto& box:collider(*body).boxes){
            auto hit=ray_box(box,origin,up*(-1),max_length+radius);
            if(!hit||hit->normal.y<0.15)continue;
            const auto length=hit->distance-radius;
            if(!best||length<best->hit.length)best=SceneWheelHit{{length,hit->point,hit->normal,Surface::asphalt},id,{}};
        }
    }
    return best;
}
} // namespace cv::physics
