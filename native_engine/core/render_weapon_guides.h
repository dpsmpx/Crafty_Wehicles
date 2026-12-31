#pragma once
#include "render_links.h"
#include "render_camera.h"

namespace cv::render {
// Billboards at the actual impact point, sized in proportion to eye distance.
// The four arms close up during cooldown. The hollow center keeps a small
// moving target visible, and the guide never extends through cover.
template<class IsEnemy>
inline void append_weapon_guides(Batches& out,const Vehicle& vehicle,unsigned group,
                                 const Ground& ground,const OrbitCamera& camera,IsEnemy enemy){
    for(const auto& [a,b]:vehicle.pulse_guides(group,false))
        append_link(out,a,b,0.018,{0.25,0.9,0.9});
    if(!vehicle.has_turret(group))return;
    const Vec3 right{std::cos(camera.yaw),0,-std::sin(camera.yaw)};
    const auto eye=camera.eye();
    const auto up=cross(eye-camera.target,right)/camera.distance;
    for(const auto& sight:vehicle.turret_sights(group,ground)){
        const auto& ray=sight.ray;
        const auto tint=!sight.ready?Vec3{1,0.63,0.1}:
            enemy(ray.target)?Vec3{0.45,1,0.22}:Vec3{0.2,0.88,1};
        append_link(out,ray.start,ray.end,0.025,tint);
        const auto depth=norm(eye-ray.end);
        if(depth<0.1)continue;
        const auto scale=depth*0.012;
        const auto center=ray.end+(eye-ray.end)*0.004;
        const auto gap=0.36+std::min(sight.remaining,2.0)*0.55;
        for(auto axis:{right,up})for(double side:{-1.0,1.0})
            append_link(out,center+axis*(side*scale*gap),center+axis*(side*scale*(gap+0.72)),scale*0.10,tint);
    }
}
}
