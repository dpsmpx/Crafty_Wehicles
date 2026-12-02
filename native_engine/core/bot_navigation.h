#pragma once
#include "arena.h"
#include <array>
namespace cv::play {
using namespace cv::physics;
// Bounded 2D route planner for the built-in 64 m arenas. Static
// obstacle bounds are expanded by the vehicle's conservative footprint.
// No collision response, position update, or network authority here.
struct NavRect {double x0{},z0{},x1{},z1{};};
inline bool nav_clear(Vec3 a,Vec3 b,const std::vector<NavRect>& obstacles){
    for(const auto& r:obstacles){
        double lo=0,hi=1;
        const auto clip=[&](double p,double q,double mn,double mx){
            if(std::abs(q-p)<1e-9)return p>=mn&&p<=mx;
            double u=(mn-p)/(q-p),v=(mx-p)/(q-p);
            if(u>v)std::swap(u,v);
            lo=std::max(lo,u);hi=std::min(hi,v);return lo<=hi;
        };
        if(clip(a.x,b.x,r.x0,r.x1)&&clip(a.z,b.z,r.z0,r.z1))return false;
    }
    return true;
}
inline std::optional<Vec3> navigation_waypoint(Vec3 from,Vec3 to,const std::vector<NavRect>& obstacles){
    if(!finite(from)||!finite(to)||std::abs(from.x)>30||std::abs(from.z)>30||
       std::abs(to.x)>30||std::abs(to.z)>30)return std::nullopt;
    if(nav_clear(from,to,obstacles))return to;
    constexpr int side=31,count=side*side;
    const auto point=[](int i){return Vec3{double(i%side*2-30),0,double(i/side*2-30)};};
    std::array<int,count> parent,queue;
    parent.fill(-1);
    // Find a reachable start cell near the actual continuous position.
    int start=-1;double distance=1e30;
    for(int i=0;i<count;++i){
        const auto p=point(i);const double d=std::hypot(p.x-from.x,p.z-from.z);
        if(d<distance&&d<=3&&nav_clear(from,p,obstacles)){distance=d;start=i;}
    }
    if(start<0)return std::nullopt;
    int read=0,write=0,finish=-1;queue[write++]=start;parent[start]=start;
    constexpr std::array<std::array<int,2>,4> steps{{{{1,0}},{{0,1}},{{-1,0}},{{0,-1}}}};
    while(read<write){
        const int i=queue[read++];const auto p=point(i);
        if(nav_clear(p,to,obstacles)){finish=i;break;}
        for(const auto& s:steps){
            const int x=i%side+s[0],z=i/side+s[1];
            if(x<0||x>=side||z<0||z>=side)continue;
            const int j=z*side+x;
            if(parent[j]>=0||!nav_clear(p,point(j),obstacles))continue;
            parent[j]=i;queue[write++]=j;
        }
    }
    if(finish<0)return std::nullopt;
    // Farthest visible point on the discovered route, reducing grid turns.
    for(int i=finish;;i=parent[i]){
        const auto p=point(i);
        if(nav_clear(from,p,obstacles)&&std::hypot(p.x-from.x,p.z-from.z)>0.5)return p;
        if(i==start)break;
    }
    return std::nullopt;
}
inline std::vector<NavRect> navigation_obstacles(const Arena& arena,const Vehicle& vehicle){
    const auto center=vehicle.body().pose().center;
    double clearance=2.2;
    for(auto id:vehicle.owned_bodies())if(const auto* body=arena.world().body(id))
        for(const auto& box:collider(*body).boxes){
            const auto b=bounds(box);
            clearance=std::max(clearance,std::hypot(std::max(std::abs(b.low.x-center.x),std::abs(b.high.x-center.x)),
                std::max(std::abs(b.low.z-center.z),std::abs(b.high.z-center.z)))+0.3);
        }
    std::vector<NavRect> out;
    for(const auto& [id,box]:arena.world().obstacles()){
        (void)id;const auto b=bounds(box);
        if(b.high.y<0.25||b.low.y>center.y+2.5)continue;
        out.push_back({b.low.x-clearance,b.low.z-clearance,b.high.x+clearance,b.high.z+clearance});
    }
    return out;
}
struct BotNavigation {
    std::optional<Vec3> waypoint;
    Vec3 destination{};
    std::uint64_t next_plan{};
    unsigned plans{},blocked{};
    bool detour()const{return waypoint&&std::hypot(waypoint->x-destination.x,waypoint->z-destination.z)>0.1;}
    std::optional<Vec3> update(const Arena& arena,const Vehicle& v,Vec3 target,std::uint64_t tick){
        if(tick>=next_plan||std::hypot(target.x-destination.x,target.z-destination.z)>3||
            (waypoint&&std::hypot(waypoint->x-v.body().pose().center.x,waypoint->z-v.body().pose().center.z)<1.5)){
            destination=target;next_plan=tick+30;++plans;
            waypoint=navigation_waypoint(v.body().pose().center,target,navigation_obstacles(arena,v));
            if(!waypoint)++blocked;
        }
        return waypoint;
    }
};
}
