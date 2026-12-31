#pragma once
#include "scene_wheel_contact.h"
namespace cv::physics {
// Fictional arcade pulse: finite-range game ray, no real-world ballistic model.
struct PulseTrace {Vec3 start{},end{};BodyId target{};bool blocked{};double damage{},life{};};
// Shared first-contact query. An observer can look out of its own chassis.
// Actual pulses always include every body in the scene.
inline PulseTrace trace_scene(const World& world,const Ground& ground,Vec3 start,Vec3 direction,double range,BodyId observer){
    PulseTrace result{start,start,0,false,0,0.12};
    if(!finite(start)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(range)||range<=0||range>100)return result;
    double nearest=range;
    auto cast=[&](BodyId id,const Box& box){
        if(auto h=ray_box(box,start,direction,nearest);h&&h->distance<nearest){
            nearest=h->distance;result.target=id;result.blocked=true;
        }
    };
    for(const auto& [id,box]:world.obstacles())cast(id,box);
    for(const auto& [id,body]:world.bodies()){
        if(id==observer)continue;
        auto shape=collider(body);
        const Vec3 end=start+direction*nearest;
        const Aabb ray{{std::min(start.x,end.x),std::min(start.y,end.y),std::min(start.z,end.z)},
                       {std::max(start.x,end.x),std::max(start.y,end.y),std::max(start.z,end.z)}};
        if(!overlaps(ray,shape.bounds))continue;
        for(const auto& box:shape.boxes)cast(id,box);
    }
    const auto gap=[&](double t){const auto p=start+direction*t;return p.y-ground.sample(p).height;};
    if(gap(0)<=0){nearest=0;result.target=0;result.blocked=true;}
    else{
        const double limit=nearest;
        for(unsigned i=1;i<=128;++i){
            const double t=limit*double(i)/128;
            if(gap(t)<=0){
                double lo=limit*double(i-1)/128,hi=t;
                for(int k=0;k<12;++k){const auto mid=(lo+hi)*0.5;if(gap(mid)>0)lo=mid;else hi=mid;}
                nearest=hi;result.target=0;result.blocked=true;break;
            }
        }
    }
    result.end=start+direction*nearest;return result;
}
inline PulseTrace trace_pulse(const World& world,const Ground& ground,Vec3 start,Vec3 direction,double range,double damage){
    auto trace=trace_scene(world,ground,start,direction,range,0);
    trace.damage=damage;
    return trace;
}
// Visible fictional energy packet with abstract game travel, independent
// of the physical body solver. Resolves at most one contact per packet.
struct PulseOrb {
    Vec3 previous{},position{},direction{};
    double remaining{},damage{};
};
inline std::optional<PulseTrace> advance_orb(PulseOrb& orb,const World& world,const Ground& ground,double dt){
    if(!std::isfinite(dt)||dt<=0||dt>1.0/30||orb.remaining<=0)return std::nullopt;
    constexpr double game_speed=18.0;
    orb.previous=orb.position;
    const auto length=std::min(orb.remaining,game_speed*dt);
    auto hit=trace_pulse(world,ground,orb.position,orb.direction,length,orb.damage);
    orb.position=hit.end;orb.remaining=std::max(0.0,orb.remaining-length);
    if(hit.blocked||orb.remaining<=1e-8){orb.remaining=0;return hit;}
    return std::nullopt;
}
}
