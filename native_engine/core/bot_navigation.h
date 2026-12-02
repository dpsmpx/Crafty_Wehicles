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
inline std::vector<NavRect> navigation_obstacles(const Arena& arena,const Vehicle& vehicle,PlayerId ignore_target=0){
    const auto center=vehicle.body().pose().center;
    double clearance=2.2;
    const auto own=vehicle.owned_bodies();
    for(auto id:own)if(const auto* body=arena.world().body(id))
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
    // Dynamic bodies (including cargo and fragments) are sampled at the
    // normal planning cadence. The pursuit target alone is exempt from
    // route blocking; the local stop policy still applies near that car.
    const auto* target=ignore_target?arena.vehicle(ignore_target):nullptr;
    const auto ignored=target?target->owned_bodies():std::set<BodyId>{};
    for(const auto& [id,body]:arena.world().bodies()){
        if(own.contains(id)||ignored.contains(id))continue;
        const auto shape=collider(body);
        if(shape.boxes.empty())continue;
        auto b=bounds(shape.boxes.front());
        for(const auto& box:shape.boxes)b=unite(b,bounds(box));
        if(b.high.y<0.25||b.low.y>center.y+2.5)continue;
        // Short lookahead expands the occupied rectangle along motion.
        const auto motion=body.velocity()*0.25;
        out.push_back({b.low.x-clearance+std::min(0.0,motion.x),b.low.z-clearance+std::min(0.0,motion.z),
            b.high.x+clearance+std::max(0.0,motion.x),b.high.z+clearance+std::max(0.0,motion.z)});
    }
    return out;
}
inline bool nav_inside(Vec3 p,const NavRect& r){return p.x>=r.x0&&p.x<=r.x1&&p.z>=r.z0&&p.z<=r.z1;}
// A conservative escape can leave an expanded clearance rectangle when
// moving away from its center. It cannot enter any new rectangle.
inline bool nav_escape_clear(Vec3 from,Vec3 to,const std::vector<NavRect>& obstacles){
    for(const auto& r:obstacles){
        if(nav_inside(from,r)){
            const Vec3 center{(r.x0+r.x1)*0.5,0,(r.z0+r.z1)*0.5};
            const Vec3 a{from.x-center.x,0,from.z-center.z},d{to.x-from.x,0,to.z-from.z};
            if(dot(a,d)<=0||nav_inside(to,r))return false;
        }else if(!nav_clear(from,to,{r}))return false;
    }
    return true;
}
struct BotRecovery {
    Vec3 sample{};
    std::uint64_t sample_tick{},reverse_until{},retry_after{};
    bool tracking{};
    unsigned attempts{};
    bool update(std::uint64_t tick,Vec3 center,bool needs_move,bool rear_clear){
        if(!needs_move){tracking=false;reverse_until=0;return false;}
        if(reverse_until>tick){
            if(rear_clear)return true;
            reverse_until=0;tracking=false;return false;
        }
        if(!tracking){tracking=true;sample=center;sample_tick=tick;return false;}
        if(tick-sample_tick<120)return false;
        const double progress=std::hypot(center.x-sample.x,center.z-sample.z);
        sample=center;sample_tick=tick;
        if(progress>=0.5||tick<retry_after||!rear_clear)return false;
        reverse_until=tick+75;retry_after=tick+300;++attempts;tracking=false;return true;
    }
};
struct BotNavigation {
    std::optional<Vec3> waypoint;
    Vec3 destination{};
    std::uint64_t next_plan{};
    unsigned plans{},blocked{};
    BotRecovery recovery;
    bool reversing{},rear_clear{};
    std::vector<NavRect> obstacles;
    bool detour()const{return waypoint&&std::hypot(waypoint->x-destination.x,waypoint->z-destination.z)>0.1;}
    std::optional<Vec3> update(const Arena& arena,const Vehicle& v,Vec3 target,std::uint64_t tick,PlayerId ignore_target=0){
        if(tick>=next_plan||std::hypot(target.x-destination.x,target.z-destination.z)>3||
            (detour()&&std::hypot(waypoint->x-v.body().pose().center.x,waypoint->z-v.body().pose().center.z)<1.5)){
            destination=target;next_plan=tick+30;++plans;
            obstacles=navigation_obstacles(arena,v,ignore_target);
            waypoint=navigation_waypoint(v.body().pose().center,target,obstacles);
            if(!waypoint)++blocked;
        }
        return waypoint;
    }
    bool recover(const Arena& arena,const Vehicle& v,Vec3 target,std::uint64_t tick,double stop_radius){
        const auto center=v.body().pose().center;
        const bool need=v.cab_operational()&&std::hypot(target.x-center.x,target.z-center.z)>stop_radius;
        if(tick%10==0||!recovery.tracking){
            auto heading=rotate(v.body().pose().rotation,{0,0,1});heading.y=0;
            rear_clear=norm(heading)>1e-6&&nav_escape_clear(center,center-heading*(4.0/norm(heading)),navigation_obstacles(arena,v));
        }
        const bool prior=reversing;
        reversing=recovery.update(tick,center,need,rear_clear);
        if(prior&&!reversing){waypoint.reset();next_plan=0;}
        return reversing;
    }
};
}
