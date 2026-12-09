#pragma once
#include "arena.h"
#include <array>
namespace cv::play {
using namespace cv::physics;
// Bounded 2D route planner for legacy and large arenas. Static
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
// Preserve the legacy 2 m grid and its tie order. Larger authored maps
// use their own rectangle with a 2 m edge inset and at most 65 nodes
// per axis. This is horizontal obstacle planning, not terrain traversal.
struct NavArea {
    double x0=-30,z0=-30,x1=30,z1=30;
    bool valid()const{
        return std::isfinite(x0)&&std::isfinite(z0)&&std::isfinite(x1)&&std::isfinite(z1)&&
            x1>x0&&z1>z0&&x1-x0<=256&&z1-z0<=256;
    }
    bool contains(Vec3 p)const{
        return finite(p)&&p.x>=x0&&p.x<=x1&&p.z>=z0&&p.z<=z1;
    }
};
inline NavArea navigation_area(const Ground& ground){
    if(!ground.field)return {};
    const auto& f=*ground.field;
    const double x=f.x_origin(),z=f.z_origin();
    const double width=double(f.width()-1)*f.spacing(),depth=double(f.depth()-1)*f.spacing();
    if(width<=64&&depth<=64)return {};
    return {x+2,z+2,x+width-2,z+depth-2};
}
inline std::optional<Vec3> navigation_waypoint(Vec3 from,Vec3 to,const std::vector<NavRect>& obstacles,NavArea area={}){
    if(!area.valid()||!area.contains(from)||!area.contains(to))return std::nullopt;
    if(nav_clear(from,to,obstacles))return to;
    constexpr int max_side=65,max_count=max_side*max_side;
    const int nx=std::min(max_side,1+static_cast<int>(std::ceil((area.x1-area.x0)/2)));
    const int nz=std::min(max_side,1+static_cast<int>(std::ceil((area.z1-area.z0)/2)));
    const int count=nx*nz;
    const double dx=(area.x1-area.x0)/(nx-1),dz=(area.z1-area.z0)/(nz-1);
    const auto point=[&](int i){return Vec3{area.x0+double(i%nx)*dx,0,area.z0+double(i/nx)*dz};};
    std::array<int,max_count> parent,queue;
    std::fill_n(parent.begin(),count,-1);
    // Find a reachable start cell near the actual continuous position.
    int start=-1;double distance=1e30;
    for(int i=0;i<count;++i){
        const auto p=point(i);const double d=std::hypot(p.x-from.x,p.z-from.z);
        if(d<distance&&d<=1.5*std::max(dx,dz)&&nav_clear(from,p,obstacles)){distance=d;start=i;}
    }
    if(start<0)return std::nullopt;
    int read=0,write=0,finish=-1;queue[write++]=start;parent[start]=start;
    constexpr std::array<std::array<int,2>,4> steps{{{{1,0}},{{0,1}},{{-1,0}},{{0,-1}}}};
    while(read<write){
        const int i=queue[read++];const auto p=point(i);
        if(nav_clear(p,to,obstacles)){finish=i;break;}
        for(const auto& s:steps){
            const int x=i%nx+s[0],z=i/nx+s[1];
            if(x<0||x>=nx||z<0||z>=nz)continue;
            const int j=z*nx+x;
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
// Match-local opponent selection. Stable ID ordering resolves exact ties;
// keep the current opponent unless another is at least 20% closer.
inline PlayerId bot_opponent(const Arena& arena,PlayerId self,PlayerId current=0){
    const auto* own=arena.vehicle(self);
    if(!own||!own->cab_operational())return 0;
    PlayerId best=0;double nearest=std::numeric_limits<double>::infinity(),prior=nearest;
    const auto origin=own->body().pose().center;
    for(const auto& [id,v]:arena.vehicles()){
        if(id==self||arena.allies(self,id)||!v.cab_operational())continue;
        const auto delta=v.body().pose().center-origin;
        const double distance=delta.x*delta.x+delta.z*delta.z;
        if(id==current)prior=distance;
        if(distance<nearest){nearest=distance;best=id;}
    }
    return std::isfinite(prior)&&nearest>=0.64*prior?current:best;
}
struct BotPulseChoice {unsigned fire{},reload{};};
inline BotPulseChoice bot_pulse_choice(const Arena& arena,PlayerId id){
    BotPulseChoice choice;
    const auto* v=arena.vehicle(id);if(!v||!v->cab_operational())return choice;
    unsigned loaded=0,empty=0;
    for(const auto& w:v->weapon_states())if(w.available&&w.group>=1&&w.group<=4){
        const unsigned bit=1u<<(w.group-1);
        if(w.loaded)loaded|=bit;
        else if(w.reserve&&!w.reload)empty|=bit;
    }
    choice.reload=empty&~loaded;
    for(const auto& [group,trace]:v->ready_pulse_previews(arena.ground())){
        const auto target=arena.owner(trace.target);
        if(!trace.blocked||!target||*target==id||arena.allies(id,*target))continue;
        const auto* rival=arena.vehicle(*target);
        if(rival&&rival->cab_operational())choice.fire|=1u<<(group-1);
    }
    choice.fire&=~choice.reload;
    return choice;
}
struct BotNavigation {
    std::optional<Vec3> waypoint;
    Vec3 destination{};
    std::uint64_t next_plan{};
    PlayerId opponent{};
    void set_opponent(PlayerId id){
        if(opponent==id)return;
        opponent=id;waypoint.reset();next_plan=0;recovery=BotRecovery{};reversing=rear_clear=false;
    }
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
            waypoint=navigation_waypoint(v.body().pose().center,target,obstacles,navigation_area(arena.ground()));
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
