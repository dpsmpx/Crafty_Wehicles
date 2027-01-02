#pragma once
#include "arena.h"
#include <array>
#include <vector>
namespace cv::play {
using namespace cv::physics;
// Bounded 2D route planner for legacy and large arenas. Static
// obstacle bounds are expanded by the vehicle's conservative footprint.
// No collision response, position update, or network authority here.
struct NavRect {double x0{},z0{},x1{},z1{};};
struct NavSegment {
    Vec3 a;
    double dx,dz,x0,z0,x1,z1;
    NavSegment(Vec3 from,Vec3 to):a(from),dx(to.x-from.x),dz(to.z-from.z),
        x0(std::min(from.x,to.x)),z0(std::min(from.z,to.z)),x1(std::max(from.x,to.x)),z1(std::max(from.z,to.z)){}
    bool intersects(const NavRect& r)const{
        // Compute the segment bounds and differences once per ray, not once per rectangle.
        if(x1<r.x0||x0>r.x1||z1<r.z0||z0>r.z1)return false;
        double lo=0,hi=1;
        const auto clip=[&](double p,double d,double mn,double mx){
            if(std::abs(d)<1e-9)return p>=mn&&p<=mx;
            double u=(mn-p)/d,v=(mx-p)/d;
            if(u>v)std::swap(u,v);
            lo=std::max(lo,u);hi=std::min(hi,v);return lo<=hi;
        };
        return clip(a.x,dx,r.x0,r.x1)&&clip(a.z,dz,r.z0,r.z1);
    }
};
inline bool nav_intersects(Vec3 a,Vec3 b,const NavRect& r){return NavSegment(a,b).intersects(r);}
inline bool nav_clear(Vec3 a,Vec3 b,const std::vector<NavRect>& obstacles){
    const NavSegment segment(a,b);
    for(const auto& r:obstacles)if(segment.intersects(r))return false;
    return true;
}
// Preserve the legacy 2 m grid and its tie order. Larger authored maps
// use their own rectangle with a 2 m edge inset and at most 65 nodes
// per axis. Terrain-aware checks are enabled only on large heightfields.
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
inline NavArea navigation_area(const Ground& ground,bool authored=false){
    if(!ground.field)return {};
    const auto& f=*ground.field;
    const double x=f.x_origin(),z=f.z_origin();
    const double width=double(f.width()-1)*f.spacing(),depth=double(f.depth()-1)*f.spacing();
    if(!authored&&width<=64&&depth<=64)return {};
    return {x+2,z+2,x+width-2,z+depth-2};
}
inline bool navigation_uses_terrain(const Ground& ground){
    if(!ground.field)return false;
    const auto& f=*ground.field;
    return double(f.width()-1)*f.spacing()>64||double(f.depth()-1)*f.spacing()>64;
}
// Conservative default for ordinary wheeled bots, not a vehicle capability
// model. Test each crossed planar triangle and finite water rectangle.
inline constexpr double nav_min_normal_y=0.82,nav_max_water_depth=0.35;
inline bool nav_terrain_clear(const Ground& ground,Vec3 a,Vec3 b){
    if(!finite(a)||!finite(b))return false;
    const auto delta=b-a;
    if(!finite(delta))return false;
    if(!ground.field)return true;
    const auto& f=*ground.field;
    const auto x0=f.x_origin(),z0=f.z_origin(),spacing=f.spacing();
    const auto nx=f.width(),nz=f.depth();
    const auto x1=x0+double(nx-1)*spacing,z1=z0+double(nz-1)*spacing;
    const auto within=[&](Vec3 p){
        return p.x>=x0&&p.z>=z0&&p.x<=x1&&p.z<=z1;
    };
    if(!within(a)||!within(b)||ground.water.size()>max_water_regions)return false;
    const auto acceptable=[&](Vec3 p){
        // One triangle sample supplies both slope and bed elevation.
        const auto sample=ground.sample(p);
        if(sample.normal.y<nav_min_normal_y)return false;
        const auto water=ground.water_at_bed(p,sample.height);
        return sample.normal.y>=nav_min_normal_y&&(!water||water->depth<=nav_max_water_depth);
    };
    if(!acceptable(a)||!acceptable(b))return false;
    std::array<double,2*Heightfield::max_dimension+4*max_water_regions+2> cuts;
    std::size_t count=0;cuts[count++]=0;cuts[count++]=1;
    const auto cut=[&](double start,double d,double value){
        if(d==0)return;
        const double t=(value-start)/d;
        if(t>0&&t<1)cuts[count++]=t;
    };
    const auto grid=[&](double start,double d,double origin,std::size_t n){
        if(d==0)return;
        const auto first=static_cast<std::size_t>(std::ceil(std::clamp((std::min(start,start+d)-origin)/spacing,0.0,double(n-1))));
        const auto last=static_cast<std::size_t>(std::floor(std::clamp((std::max(start,start+d)-origin)/spacing,0.0,double(n-1))));
        for(auto i=first;i<=last;++i)cut(start,d,origin+double(i)*spacing);
    };
    grid(a.x,delta.x,x0,nx);
    grid(a.z,delta.z,z0,nz);
    for(const auto& w:ground.water){
        cut(a.x,delta.x,w.x_min);cut(a.x,delta.x,w.x_max);
        cut(a.z,delta.z,w.z_min);cut(a.z,delta.z,w.z_max);
    }
    std::sort(cuts.begin(),cuts.begin()+static_cast<std::ptrdiff_t>(count));
    const auto point=[&](double t){return a+delta*t;};
    const auto u=[&](Vec3 p){return (p.x-x0)/spacing;};
    const auto v=[&](Vec3 p){return (p.z-z0)/spacing;};
    const auto interval=[&](double lo,double hi){
        if(hi<=lo)return true;
        const auto mid=point((lo+hi)*0.5);
        if(ground.sample(mid).normal.y<nav_min_normal_y)return false;
        // Bed height is linear on this triangle, so its minimum over
        // the water-clipped segment is at an endpoint.
        std::optional<double> bed;
        for(const auto& w:ground.water){
            if(mid.x<w.x_min||mid.x>w.x_max||mid.z<w.z_min||mid.z>w.z_max)continue;
            if(!bed)bed=std::min(ground.height_at(point(lo)),ground.height_at(point(hi)));
            if(w.level-*bed>nav_max_water_depth)return false;
        }
        return true;
    };
    for(std::size_t i=1;i<count;++i){
        const double lo=cuts[i-1],hi=cuts[i];
        if(hi<=lo)continue;
        const auto mid=point((lo+hi)*0.5);
        const auto ix=std::min(std::floor(std::max(0.0,u(mid))),double(nx-2));
        const auto iz=std::min(std::floor(std::max(0.0,v(mid))),double(nz-2));
        const auto diagonal=[&](double t){const auto p=point(t);return u(p)+v(p)-ix-iz-1;};
        const double da=diagonal(lo),db=diagonal(hi);
        if((da<0&&db>0)||(da>0&&db<0)){
            const double split=lo+(hi-lo)*(-da/(db-da));
            if(!interval(lo,split)||!interval(split,hi))return false;
        }else if(!interval(lo,hi))return false;
    }
    return true;
}
inline constexpr int nav_max_side=65,nav_max_count=nav_max_side*nav_max_side;
struct NavSearchStats {
    unsigned segment_checks{},terrain_checks{},start_candidates{},visited_nodes{},queued_nodes{},terrain_cache_hits{};
};
// Session-local lazy cache. Only directed grid edges have stable endpoints.
// Obstacle rectangles, off-grid rays and moving targets are never cached.
class NavTerrainCache {
    std::shared_ptr<const Heightfield> field_;
    std::vector<WaterRegion> water_;
    double height_{};
    NavArea area_;
    int nx_{},nz_{};
    // Keep Workbench/MatchSession small even when embedded in stack fixtures.
    // Allocate only for a terrain-aware grid search, not an idle/direct route.
    std::vector<std::uint8_t> edges_;
public:
    std::size_t edge_slots()const{return edges_.size();}
    void prepare(const Ground& ground,NavArea area,int nx,int nz){
        if(!area.valid()||nx<2||nx>nav_max_side||nz<2||nz>nav_max_side){
            edges_.clear();nx_=nz_=0;return;
        }
        const auto slots=std::size_t(nx)*std::size_t(nz)*4;
        if(edges_.size()==slots&&field_==ground.field&&water_==ground.water&&height_==ground.height&&nx_==nx&&nz_==nz&&
            area_.x0==area.x0&&area_.z0==area.z0&&area_.x1==area.x1&&area_.z1==area.z1)return;
        field_=ground.field;water_=ground.water;height_=ground.height;area_=area;nx_=nx;nz_=nz;
        edges_.assign(slots,0);
    }
    bool clear(const Ground& ground,int node,unsigned direction,Vec3 from,Vec3 to,NavSearchStats* stats){
        // A missing/unprepared or moved-from cache is never a route oracle.
        if(node<0||node>=nx_*nz_||direction>=4||edges_.size()!=std::size_t(nx_)*std::size_t(nz_)*4){
            if(stats)++stats->terrain_checks;
            return nav_terrain_clear(ground,from,to);
        }
        auto& state=edges_[static_cast<std::size_t>(node)*4+direction];
        if(state){if(stats)++stats->terrain_cache_hits;return state==1;}
        if(stats)++stats->terrain_checks;
        const bool pass=nav_terrain_clear(ground,from,to);state=pass?1:2;return pass;
    }
};
static_assert(sizeof(NavTerrainCache)<=256,"navigation cache must not embed its grid storage on the stack");
inline std::optional<Vec3> navigation_waypoint(Vec3 from,Vec3 to,const std::vector<NavRect>& obstacles,NavArea area={},const Ground* terrain=nullptr,NavSearchStats* stats=nullptr,NavTerrainCache* cache=nullptr){
    if(stats)*stats={};
    if(!area.valid()||!area.contains(from)||!area.contains(to))return std::nullopt;
    const auto clear=[&](Vec3 a,Vec3 b){
        if(stats)++stats->segment_checks;
        if(!nav_clear(a,b,obstacles))return false;
        if(!terrain)return true;
        if(stats)++stats->terrain_checks;
        return nav_terrain_clear(*terrain,a,b);
    };
    if(clear(from,to))return to;
    if(terrain&&(!nav_terrain_clear(*terrain,from,from)||!nav_terrain_clear(*terrain,to,to)))return std::nullopt;
    const int nx=std::min(nav_max_side,1+static_cast<int>(std::ceil((area.x1-area.x0)/2)));
    const int nz=std::min(nav_max_side,1+static_cast<int>(std::ceil((area.z1-area.z0)/2)));
    if(terrain&&cache)cache->prepare(*terrain,area,nx,nz);
    const int count=nx*nz;
    const double dx=(area.x1-area.x0)/(nx-1),dz=(area.z1-area.z0)/(nz-1);
    const auto point=[&](int i){return Vec3{area.x0+double(i%nx)*dx,0,area.z0+double(i/nx)*dz};};
    std::array<int,nav_max_count> parent,queue;
    std::fill_n(parent.begin(),count,-1);
    // Find a reachable start cell near the actual continuous position.
    int start=-1;double distance=1e30;
    const double grid_step=std::max(dx,dz);
    const double radius=1.5*grid_step;
    // Only the local index rectangle can contain an admissible start.
    // A one-cell cushion retains boundary candidates despite rounding.
    // Iterate in original row-major order to preserve exact tie breaking.
    const auto low=[&](double p,double origin,double step,int size){
        return static_cast<int>(std::clamp(std::floor((p-origin-radius)/step)-1,0.0,double(size-1)));
    };
    const auto high=[&](double p,double origin,double step,int size){
        return static_cast<int>(std::clamp(std::ceil((p-origin+radius)/step)+1,0.0,double(size-1)));
    };
    const int x0=low(from.x,area.x0,dx,nx),x1=high(from.x,area.x0,dx,nx);
    const int z0=low(from.z,area.z0,dz,nz),z1=high(from.z,area.z0,dz,nz);
    for(int z=z0;z<=z1;++z)for(int x=x0;x<=x1;++x){
        if(stats)++stats->start_candidates;
        const int i=z*nx+x;const auto p=point(i);const double d=std::hypot(p.x-from.x,p.z-from.z);
        if(d<distance&&d<=radius&&clear(from,p)){distance=d;start=i;}
    }
    if(start<0)return std::nullopt;
    int read=0,write=0,finish=-1;queue[write++]=start;parent[start]=start;if(stats)stats->queued_nodes=1;
    constexpr std::array<std::array<int,2>,4> steps{{{{1,0}},{{0,1}},{{-1,0}},{{0,-1}}}};
    while(read<write){
        if(stats)++stats->visited_nodes;
        const int i=queue[read++];const auto p=point(i);
        // Avoid testing thousands of long terrain rays during BFS.
        if((!terrain||std::hypot(p.x-to.x,p.z-to.z)<=3*grid_step)&&clear(p,to)){finish=i;break;}
        for(unsigned direction=0;direction<steps.size();++direction){
            const auto& s=steps[direction];
            const int x=i%nx+s[0],z=i/nx+s[1];
            if(x<0||x>=nx||z<0||z>=nz)continue;
            const int j=z*nx+x;
            if(parent[j]>=0)continue;
            const auto q=point(j);
            if(terrain&&cache){
                if(stats)++stats->segment_checks;
                if(!nav_clear(p,q,obstacles)||!cache->clear(*terrain,i,direction,p,q,stats))continue;
            }else if(!clear(p,q))continue;
            parent[j]=i;queue[write++]=j;if(stats)++stats->queued_nodes;
        }
    }
    if(finish<0)return std::nullopt;
    // Farthest visible point on the discovered route, reducing grid turns.
    for(int i=finish;;i=parent[i]){
        const auto p=point(i);
        if(clear(from,p)&&std::hypot(p.x-from.x,p.z-from.z)>0.5)return p;
        if(i==start)break;
    }
    return std::nullopt;
}
inline void navigation_obstacles_into(std::vector<NavRect>& out,const Arena& arena,const Vehicle& vehicle,PlayerId ignore_target=0){
    const auto center=vehicle.body().pose().center;
    double clearance=2.2;
    Compound shape;
    std::vector<Aabb> shape_bounds;
    vehicle.visit_owned_bodies([&](BodyId id){
        if(const auto* body=arena.world().body(id)){
            collider_into(shape,*body,body->pose(),&shape_bounds);
            for(const auto& b:shape_bounds)
                clearance=std::max(clearance,std::hypot(std::max(std::abs(b.low.x-center.x),std::abs(b.high.x-center.x)),
                    std::max(std::abs(b.low.z-center.z),std::abs(b.high.z-center.z)))+0.3);
        }
    });
    out.clear();
    const bool terrain_aware=navigation_uses_terrain(arena.ground());
    for(const auto& [id,box]:arena.world().obstacles()){
        (void)id;const auto b=bounds(box);
        if(!terrain_aware&&(b.high.y<0.25||b.low.y>center.y+2.5))continue;
        out.push_back({b.low.x-clearance,b.low.z-clearance,b.high.x+clearance,b.high.z+clearance});
    }
    // Dynamic bodies (including cargo and fragments) are sampled at the
    // normal planning cadence. The pursuit target alone is exempt from
    // route blocking; the local stop policy still applies near that car.
    const auto* target=ignore_target?arena.vehicle(ignore_target):nullptr;
    for(const auto& [id,body]:arena.world().bodies()){
        if(vehicle.owns_body(id)||(target&&target->owns_body(id)))continue;
        collider_into(shape,body,body.pose());
        if(shape.boxes.empty())continue;
        const auto& b=shape.bounds;
        if(!terrain_aware&&(b.high.y<0.25||b.low.y>center.y+2.5))continue;
        // Short lookahead expands the occupied rectangle along motion.
        const auto motion=body.velocity()*0.25;
        out.push_back({b.low.x-clearance+std::min(0.0,motion.x),b.low.z-clearance+std::min(0.0,motion.z),
            b.high.x+clearance+std::max(0.0,motion.x),b.high.z+clearance+std::max(0.0,motion.z)});
    }
}
inline std::vector<NavRect> navigation_obstacles(const Arena& arena,const Vehicle& vehicle,PlayerId ignore_target=0){
    std::vector<NavRect> out;navigation_obstacles_into(out,arena,vehicle,ignore_target);return out;
}
inline bool nav_inside(Vec3 p,const NavRect& r){return p.x>=r.x0&&p.x<=r.x1&&p.z>=r.z0&&p.z<=r.z1;}
// A conservative escape can leave an expanded clearance rectangle when
// moving away from its center. It cannot enter any new rectangle.
inline bool nav_escape_clear(Vec3 from,Vec3 to,const std::vector<NavRect>& obstacles){
    const NavSegment segment(from,to);
    for(const auto& r:obstacles){
        if(nav_inside(from,r)){
            const Vec3 center{(r.x0+r.x1)*0.5,0,(r.z0+r.z1)*0.5};
            const Vec3 a{from.x-center.x,0,from.z-center.z},d{to.x-from.x,0,to.z-from.z};
            if(dot(a,d)<=0||nav_inside(to,r))return false;
        }else if(segment.intersects(r))return false;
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
// A deliberately simple fictional arcade controller. It only emits normal
// driver input, cannot teleport, repair, change charge or bypass cooldown.
inline DriverInput bot_drive(const Vehicle& v,Vec3 destination,double stop_radius=3){
    if(!v.cab_operational()||!finite(destination))return {0,0,true};
    const auto& b=v.body();auto delta=destination-b.pose().center;delta.y=0;
    const auto length=norm(delta);if(length<stop_radius)return {0,0,true};
    auto f=rotate(b.pose().rotation,{0,0,1});f.y=0;
    if(norm(f)<1e-6)return {0,0,true};
    f=f/norm(f);delta=delta/length;
    const Vec3 right{f.z,0,-f.x};
    const double turn=std::atan2(dot(delta,right),dot(delta,f));
    if(v.tracked()&&std::abs(turn)>1.2)return {0,std::copysign(1.0,turn),false};
    const auto throttle=std::abs(turn)>1.2?0.35:0.65;
    return {throttle,std::clamp(turn*1.5,-1.0,1.0),false};
}
// Match-local opponent selection. Stable ID ordering resolves exact ties;
// keep the current opponent unless another is at least 20% closer.
struct BotCandidates {
    PlayerId best{};
    double nearest=std::numeric_limits<double>::infinity(),prior=nearest;
    void consider(PlayerId id,Vec3 delta,PlayerId current){
        const double distance=delta.x*delta.x+delta.z*delta.z;
        if(id==current)prior=distance;
        if(distance<nearest){nearest=distance;best=id;}
    }
    PlayerId choose(PlayerId current)const{
        return std::isfinite(prior)&&nearest>=0.64*prior?current:best;
    }
};
inline PlayerId bot_opponent(const Arena& arena,PlayerId self,PlayerId current=0){
    const auto* own=arena.vehicle(self);
    if(!own||!own->cab_operational())return 0;
    BotCandidates rivals;
    for(const auto& [id,v]:arena.vehicles()){
        if(id==self||arena.allies(self,id)||!v.cab_operational())continue;
        rivals.consider(id,v.body().pose().center-own->body().pose().center,current);
    }
    return rivals.choose(current);
}
struct BotPulseChoice {unsigned fire{},reload{};};
inline BotPulseChoice bot_pulse_choice(const Arena& arena,PlayerId id,PlayerId focus=0,bool allow_fire=true){
    BotPulseChoice choice;
    const auto* v=arena.vehicle(id);if(!v||!v->cab_operational())return choice;
    unsigned loaded=0,empty=0;
    for(const auto& w:v->weapon_states())if(w.available&&w.group>=1&&w.group<=4){
        const unsigned bit=1u<<(w.group-1);
        if(w.loaded)loaded|=bit;
        else if(w.reserve&&!w.reload)empty|=bit;
    }
    choice.reload=empty&~loaded;
    if(!allow_fire)return choice;
    for(const auto& [group,trace]:v->ready_pulse_previews(arena.ground())){
        const auto target=arena.owner(trace.target);
        if(!trace.blocked||!target||(focus&&*target!=focus)||*target==id||arena.allies(id,*target))continue;
        const auto* rival=arena.vehicle(*target);
        if(rival&&rival->cab_operational())choice.fire|=1u<<(group-1);
    }
    choice.fire&=~choice.reload;
    return choice;
}
// Lifetime work counters describe actual searches, never simulated FPS.
struct NavWorkTotals {
    std::uint64_t searches{},segments{},terrain{},starts{},visited{},queued{},terrain_cache_hits{};
    unsigned max_segments{},max_visited{},max_queued{};
    void observe(const NavSearchStats& s){
        ++searches;segments+=s.segment_checks;terrain+=s.terrain_checks;starts+=s.start_candidates;
        visited+=s.visited_nodes;queued+=s.queued_nodes;terrain_cache_hits+=s.terrain_cache_hits;
        max_segments=std::max(max_segments,s.segment_checks);max_visited=std::max(max_visited,s.visited_nodes);
        max_queued=std::max(max_queued,s.queued_nodes);
    }
};
struct BotNavigation {
    std::optional<Vec3> waypoint;
    Vec3 destination{};
    bool authored=false;
    std::uint64_t next_plan{};
    PlayerId opponent{};
    void set_opponent(PlayerId id){
        if(opponent==id)return;
        opponent=id;waypoint.reset();next_plan=0;recovery=BotRecovery{};reversing=rear_clear=false;
    }
    unsigned plans{},blocked{};
    NavWorkTotals work;
    BotRecovery recovery;
    bool reversing{},rear_clear{};
    std::vector<NavRect> obstacles;
    bool detour()const{return waypoint&&std::hypot(waypoint->x-destination.x,waypoint->z-destination.z)>0.1;}
    std::optional<Vec3> update(const Arena& arena,const Vehicle& v,Vec3 target,std::uint64_t tick,PlayerId ignore_target=0,NavTerrainCache* cache=nullptr){
        if(tick>=next_plan||std::hypot(target.x-destination.x,target.z-destination.z)>3||
            (detour()&&std::hypot(waypoint->x-v.body().pose().center.x,waypoint->z-v.body().pose().center.z)<1.5)){
            destination=target;next_plan=tick+30;++plans;
            navigation_obstacles_into(obstacles,arena,v,ignore_target);
            const auto& ground=arena.ground();
            NavSearchStats search;
            waypoint=navigation_waypoint(v.body().pose().center,target,obstacles,navigation_area(ground,authored),(authored||navigation_uses_terrain(ground))?&ground:nullptr,&search,cache);
            work.observe(search);
            if(!waypoint)++blocked;
        }
        return waypoint;
    }
    bool recover(const Arena& arena,const Vehicle& v,Vec3 target,std::uint64_t tick,double stop_radius){
        const auto center=v.body().pose().center;
        const bool need=v.cab_operational()&&std::hypot(target.x-center.x,target.z-center.z)>stop_radius;
        if(tick%10==0||!recovery.tracking){
            auto heading=rotate(v.body().pose().rotation,{0,0,1});heading.y=0;
            rear_clear=false;
            const auto length=norm(heading);
            if(length>1e-6){
                const auto rear=center-heading*(4.0/length);
                const auto& ground=arena.ground();
                rear_clear=nav_escape_clear(center,rear,navigation_obstacles(arena,v))&&
                    ((!authored&&!navigation_uses_terrain(ground))||(navigation_area(ground,authored).contains(rear)&&nav_terrain_clear(ground,center,rear)));
            }
        }
        const bool prior=reversing;
        reversing=recovery.update(tick,center,need,rear_clear);
        if(prior&&!reversing){waypoint.reset();next_plan=0;}
        return reversing;
    }
};
}
