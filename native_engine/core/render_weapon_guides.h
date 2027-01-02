#pragma once
#include "render_links.h"
#include "render_camera.h"

namespace cv::render {
// Camera-facing geometry in the regular depth-tested pass. Units scale with
// view depth, so the marks remain legible as the vehicle moves or zooms.
struct SightPlane {
    Vec3 right,up,back;
    explicit SightPlane(const OrbitCamera& camera){
        right={std::cos(camera.yaw),0,-std::sin(camera.yaw)};
        back=(camera.eye()-camera.target)/camera.distance;
        up=cross(back,right);
    }
    double scale(const OrbitCamera& camera,Vec3 at)const{
        return dot(camera.eye()-at,back)*std::tan(camera.fov*0.5)/360;
    }
    void strip(Batches& out,Vec3 center,double width,double height,double unit,Vec3 tint)const{
        const Box box{center,{width*unit/2,height*unit/2,unit*0.25},{right,up,back}};
        out.boxes.push_back(pack(Instance{{},0,box,tint}));
    }
};

// A hollow crosshair at the actual impact point. The arms close up during
// cooldown. Boost only the marker tint to compensate for ambient shading.
inline Vec3 sight_tint(const TurretSight& sight,bool on_target){
    return !sight.ready?Vec3{1,0.58,0.08}:on_target?Vec3{0.42,1,0.19}:Vec3{0.2,0.88,1};
}
inline void append_crosshair(Batches& out,const SightPlane& plane,Vec3 center,double unit,const TurretSight& sight,bool on_target){
    const auto tint=sight_tint(sight,on_target);
    const auto offset=(10+std::min(sight.remaining,2.0)*6)*unit;
    for(double side:{-1.0,1.0}){
        const auto h=center+plane.right*(side*offset),v=center+plane.up*(side*offset);
        plane.strip(out,h,11,5,unit,{0.025,0.04,0.06});
        plane.strip(out,v,5,11,unit,{0.025,0.04,0.06});
        plane.strip(out,h+plane.back*unit,9,3,unit,tint*2.35);
        plane.strip(out,v+plane.back*unit,3,9,unit,tint*2.35);
    }
}

template<class IsEnemy>
inline void append_weapon_guides(Batches& out,const Vehicle& vehicle,unsigned group,
                                 const Ground& ground,const OrbitCamera& camera,IsEnemy enemy){
    for(const auto& [a,b]:vehicle.pulse_guides(group,false))
        append_link(out,a,b,0.018,{0.25,0.9,0.9});
    if(!vehicle.has_turret(group))return;
    const SightPlane plane(camera);
    for(const auto& sight:vehicle.turret_sights(group,ground)){
        const auto& ray=sight.ray;
        const auto on_target=enemy(ray.target);
        append_link(out,ray.start,ray.end,0.025,sight_tint(sight,on_target));
        const auto unit=plane.scale(camera,ray.end);
        if(unit<=0)continue;
        const auto center=ray.end+plane.back*(4*unit);
        append_crosshair(out,plane,center,unit,sight,on_target);
    }
}

// One marker per lock. Drills use one segment per remaining hit, while
// ordinary matches have continuous cab health and per-part damage.
inline void append_target_lock(Batches& out,const OrbitCamera& camera,Vec3 top,double health,unsigned segments){
    const SightPlane plane(camera);
    const auto unit=plane.scale(camera,top);
    if(unit<=0||!segments||health<=0)return;
    const auto center=top+plane.up*(32*unit);
    plane.strip(out,center,88,10,unit,{0.04,0.05,0.08});
    const double pitch=84.0/segments;
    for(unsigned i=0;i<segments;++i){
        const auto fill=std::clamp(health*segments-i,0.0,1.0);
        if(fill<=0)break;
        const auto width=(pitch-2)*fill;
        const auto at=center+plane.right*((-41+i*pitch+width/2)*unit)+plane.back*unit;
        plane.strip(out,at,width,6,unit,{2.4,0.42,0.24});
    }
    const auto tip=center-plane.up*(19*unit);
    for(double side:{-1.0,1.0})
        append_link(out,tip,tip+plane.right*(side*9*unit)+plane.up*(7*unit),1.8*unit,{2.5,1.95,0.28});
}
}
