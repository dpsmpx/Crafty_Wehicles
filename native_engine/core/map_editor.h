#pragma once
#include "map_json.h"
#include "render_links.h"
#include <deque>
#include <array>
#include <memory>
namespace cv::maps {
enum class Element {object,bridge,goal};
struct Selection {Element kind;BodyId id;auto operator<=>(const Selection&)const=default;};
struct Preview {
    render::Scene scene;std::vector<std::pair<Selection,Box>> picks;
    std::set<BodyId> link_bodies;
    // Unpickable trunks may appear between pickable instances.
    std::vector<std::size_t> pick_instances;
};
struct LinkEndpoint {BodyId id{};Vec3 point{};};
inline Preview preview(const Definition& d){
    Preview p;auto world=compile_world(d);if(!world)return p;
    std::map<BodyId,BodyId> bridge_ids;
    for(const auto& b:d.bridges)for(unsigned i=0;i<b.segments;++i)bridge_ids.emplace(b.first_id+i,b.first_id);
    const auto append=[&](BodyId id,const Box& box,Vec3 color){
        if(std::any_of(d.targets.begin(),d.targets.end(),[&](const auto& t){return t.body==id;}))color={0.9,0.7,0.15};
        const auto bridge=bridge_ids.find(id);
        const Selection s=bridge==bridge_ids.end()?Selection{Element::object,id}:Selection{Element::bridge,bridge->second};
        const bool rock=world->rock_object(id);
        p.pick_instances.push_back(p.scene.instances.size());
        p.scene.instances.push_back({{render::Kind::prop,id,0},id,box,rock?render::rock_color:color,rock?render::rock_visual:std::string_view{}});p.picks.emplace_back(s,box);
    };
    for(const auto& [id,b]:world->bodies()){
        if(!world->moving_platform(id))p.link_bodies.insert(id);
        for(const auto& box:collider(b).boxes)
            append(id,box,world->moving_platform(id)?Vec3{0.25,0.55,0.8}:bridge_ids.contains(id)?Vec3{0.56,0.42,0.25}:Vec3{0.7,0.5,0.25});
    }
    for(const auto& [id,b]:world->obstacles()){
        if(world->tree_obstacle(id))p.scene.instances.push_back({{render::Kind::obstacle,id,0},0,b,{0.25,0.14,0.07}});
        else append(id,b,world->moving_platform(id)?Vec3{0.25,0.55,0.8}:Vec3{0.48,0.51,0.55});
    }
    for(const auto& r:world->ropes()){
        const auto pa=world->body(r.a)->point_from_local(r.local_a);
        const auto pb=r.b?world->body(r.b)->point_from_local(r.local_b):r.local_b;
        p.scene.ropes.push_back({pa,pb});
    }
    for(const auto& s:world->springs()){
        const auto pa=world->body(s.a)->point_from_local(s.local_a);
        const auto pb=s.b?world->body(s.b)->point_from_local(s.local_b):s.local_b;
        p.scene.springs.push_back({pa,pb});
    }
    for(std::size_t i=0;i<d.goals.size();++i){
        const auto& g=d.goals[i];const auto id=static_cast<BodyId>(i+1);
        Box b{g.center+Vec3{0,0.08,0},{g.radius,0.05,g.radius}};
        p.pick_instances.push_back(p.scene.instances.size());
        p.scene.instances.push_back({{render::Kind::obstacle,id,0},0,b,{0.2,0.65,0.3}});
        p.picks.emplace_back(Selection{Element::goal,id},b);
    }
    return p;
}
template<class Predicate>
inline void tint_picks(render::Scene& scene,const Preview& p,Predicate matches,Vec3 color){
    for(std::size_t i=0;i<p.picks.size()&&i<p.pick_instances.size();++i){
        const auto instance=p.pick_instances[i];
        if(instance<scene.instances.size()&&matches(p.picks[i].first))scene.instances[instance].color=color;
    }
}
inline std::optional<Selection> pick(const Preview& p,Vec3 origin,Vec3 direction){
    std::optional<Selection> result;double nearest=200;
    for(const auto& [s,box]:p.picks)if(auto h=ray_box(box,origin,direction,nearest)){
        if(h->distance<nearest){nearest=h->distance;result=s;}
    }
    return result;
}
// Hit the actual segment/body rather than the aggregate bridge ID. Goal
// overlays are ignored; an ineligible obstacle cannot be used as a body.
inline std::optional<LinkEndpoint> pick_link_endpoint(const Preview& p,Vec3 origin,Vec3 direction){
    BodyId id=0;double nearest=200;
    for(const auto& instance:p.scene.instances){
        if(!instance.owner)continue;
        if(auto h=ray_box(instance.shape,origin,direction,nearest);h&&h->distance<nearest){
            nearest=h->distance;id=instance.owner;
        }
    }
    if(!p.link_bodies.contains(id))return std::nullopt;
    return LinkEndpoint{id,origin+direction*nearest};
}
inline std::optional<std::size_t> pick_link(const Definition& d,Vec3 origin,Vec3 direction){
    std::optional<std::size_t> result;double nearest=200;
    for(std::size_t i=0;i<d.links.size();++i){
        const auto& l=d.links[i];auto box=render::link_box(l.pa,l.pb,0.18);
        if(box)if(auto h=ray_box(*box,origin,direction,nearest);h&&h->distance<nearest){
            nearest=h->distance;result=i+1;
        }
    }
    return result;
}
// Aim local +Z toward a horizontal world direction, preserving the existing
// tilt. Quantize the target heading, not the relative rotation increment.
inline std::optional<double> visual_yaw(Quat orientation,Vec3 direction){
    const auto q=normalized(orientation);
    if(!q||!finite(direction)||std::hypot(direction.x,direction.z)<0.25)return std::nullopt;
    const auto forward=rotate(*q,{0,0,1});
    if(std::hypot(forward.x,forward.z)<1e-6)return std::nullopt;
    constexpr double degrees=180.0/3.14159265358979323846;
    const auto heading=std::round(std::atan2(direction.x,direction.z)*degrees/15.0)*15.0;
    return std::remainder(heading-std::atan2(forward.x,forward.z)*degrees,360.0);
}
// Horizontal cursor distance relative to the larger local X/Z half extent.
// Keep scaling uniform and bounded; the full map validator checks geometry.
inline std::optional<double> visual_scale(Vec3 half,Vec3 direction){
    if(!finite(half)||!finite(direction)||half.x<=0||half.y<=0||half.z<=0)return std::nullopt;
    const auto factor=std::round(4*std::hypot(direction.x,direction.z)/std::max(half.x,half.z))/4;
    if(!range(factor,0.25,4))return std::nullopt;
    return factor;
}
// Editor-only object fields: center, half extents, mass, travel, period,
// target health and points. Absent motion/target fields are zero.
using ObjectValues=std::array<double,13>;
inline const Target* object_target(const Definition& d,BodyId id){
    auto it=std::find_if(d.targets.begin(),d.targets.end(),[&](const auto& t){return t.body==id;});
    return it==d.targets.end()?nullptr:&*it;
}
inline bool object_linked(const Definition& d,BodyId id){
    return std::any_of(d.links.begin(),d.links.end(),[&](const auto& l){return l.a==id||l.b==id;});
}
inline ObjectValues object_values(const Definition& d,const Object& o){
    const auto& p=o.prop;const auto* t=object_target(d,p.id);
    const auto m=o.motion.value_or(PlatformMotion{});
    return {p.center.x,p.center.y,p.center.z,p.half.x,p.half.y,p.half.z,p.mass,
        o.motion?m.travel.x:0,o.motion?m.travel.y:0,o.motion?m.travel.z:0,o.motion?m.period:0,
        t?t->health:0,t?double(t->points):0};
}
using BridgeValues=std::array<double,14>;
inline BridgeValues bridge_values(const BridgeDesc& b){
    return {b.start.x,b.start.y,b.start.z,b.end.x,b.end.y,b.end.z,double(b.segments),
        b.width,b.thickness,b.segment_mass,b.break_impulse,b.cable_height,b.cable_slack,b.cable_break_impulse};
}
inline bool bridge_referenced(const Definition& d,const BridgeDesc& b){
    const auto member=[&](BodyId id){return id>=b.first_id&&id-b.first_id<b.segments;};
    return std::any_of(d.links.begin(),d.links.end(),[&](const auto& l){return member(l.a)||member(l.b);})||
        std::any_of(d.goals.begin(),d.goals.end(),[&](const auto& g){return member(g.body);});
}
using LinkValues=std::array<double,14>;
inline LinkValues link_values(const Link& l){
    return {double(l.a),double(l.b),double(static_cast<unsigned>(l.kind)),l.pa.x,l.pa.y,l.pa.z,
        l.pb.x,l.pb.y,l.pb.z,l.rest,l.stiffness,l.damping,l.max_force,l.break_force};
}
class Editor {
    // Staging copies an editor, but snapshots are immutable and may be
    // shared by both editors. Only a new candidate owns mutable map data.
    using Snapshot=std::shared_ptr<const Definition>;
    Snapshot map_=std::make_shared<const Definition>(proving_ground());
    std::deque<Snapshot> undo_,redo_;
    BodyId next_=1000;
    // One cached canonical result, including a failed size/format check.
    // Editor copies share already produced bytes, never mutable map data.
    mutable std::shared_ptr<const std::optional<std::string>> saved_;
    mutable std::size_t save_builds_{};
    void observe(){
        for(const auto& o:map_->objects)next_=std::max(next_,o.prop.id+1);
        for(const auto& b:map_->bridges)next_=std::max(next_,b.first_id+b.segments);
    }
    static void push(std::deque<Snapshot>& q,const Snapshot& d){q.push_back(d);if(q.size()>24)q.pop_front();}
    // Only call after valid(), decode(), or encode() has validated this candidate.
    bool commit_validated(Definition d,std::shared_ptr<const std::optional<std::string>> bytes={}){
        auto snapshot=std::make_shared<const Definition>(std::move(d));
        push(undo_,map_);redo_.clear();map_=std::move(snapshot);saved_=std::move(bytes);observe();return true;
    }
    bool replace_encodable(Definition d){
        auto bytes=encode(d);if(!bytes)return false;
        auto cached=std::make_shared<const std::optional<std::string>>(std::move(bytes));
        return commit_validated(std::move(d),std::move(cached));
    }
public:
    Editor(){observe();}
    const Definition& design()const{return *map_;}
    std::shared_ptr<const Definition> snapshot()const{return map_;}
    bool replace(Definition d){
        if(!valid(d))return false;
        return commit_validated(std::move(d));
    }
    bool can_undo()const{return !undo_.empty();}
    bool can_redo()const{return !redo_.empty();}
    bool undo(){if(undo_.empty())return false;push(redo_,map_);map_=std::move(undo_.back());undo_.pop_back();saved_.reset();return true;}
    bool redo(){if(redo_.empty())return false;push(undo_,map_);map_=std::move(redo_.back());redo_.pop_back();saved_.reset();return true;}
    bool import(std::string_view bytes){Definition d;return decode(bytes,d)&&commit_validated(std::move(d));}
    std::optional<std::string> save()const{
        if(!saved_){saved_=std::make_shared<const std::optional<std::string>>(encode(*map_));++save_builds_;}
        return *saved_;
    }
    // Count lazy serializations, excluding candidates encoded before commit.
    std::size_t save_builds()const{return save_builds_;}
    bool object(PropKind kind,Vec3 point,Vec3 half,double mass,bool fixed){
        if(!location(point))return false;
        Definition d=*map_;
        auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+half.y;
        d.objects.push_back({{next_,kind,point,half,mass,{}},fixed});
        return replace(std::move(d));
    }
    // nullopt = refused, false = unchanged, true = one committed undo item.
    std::optional<bool> configure_object(BodyId id,const ObjectValues& v,Vec3 degrees={}){
        auto d=*map_;
        auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==id;});
        if(it==d.objects.end()||!std::all_of(v.begin(),v.end(),[](double n){return std::isfinite(n);}))return std::nullopt;
        const auto old=object_values(d,*it);
        if(!range(degrees.x,-180,180)||!range(degrees.y,-180,180)||!range(degrees.z,-180,180))return std::nullopt;
        const bool turning=degrees.x!=0||degrees.y!=0||degrees.z!=0;
        if(v==old&&!turning)return false;
        if(object_linked(d,id)&&(turning||!std::equal(v.begin(),v.begin()+6,old.begin())))return std::nullopt;
        if(turning){
            // Fixed world axes, X then Y then Z; keep imported tilt rather than flattening it.
            constexpr double radians=3.14159265358979323846/180.0;
            const auto x=rotation_delta({degrees.x*radians,0,0},1);
            const auto y=rotation_delta({0,degrees.y*radians,0},1);
            const auto z=rotation_delta({0,0,degrees.z*radians},1);
            const auto q=normalized(z*y*x*it->prop.rotation);
            if(!q)return std::nullopt;
            it->prop.rotation=*q;
        }
        if((it->fixed||it->motion)&&v[6]!=old[6])return std::nullopt;
        for(std::size_t i=3;i<6;++i)if(v[i]!=old[i]&&!range(v[i],0.05,20))return std::nullopt;
        if(!it->motion&&!std::equal(v.begin()+7,v.begin()+11,old.begin()+7))return std::nullopt;
        auto target=std::find_if(d.targets.begin(),d.targets.end(),[&](const auto& t){return t.body==id;});
        if(target==d.targets.end()){
            if(v[11]!=0||v[12]!=0)return std::nullopt;
        }else{
            if(!range(v[11],1,1000)||!range(v[12],1,10000)||std::floor(v[12])!=v[12])return std::nullopt;
            target->health=v[11];target->points=static_cast<unsigned>(v[12]);
        }
        it->prop.center={v[0],v[1],v[2]};it->prop.half={v[3],v[4],v[5]};it->prop.mass=v[6];
        if(it->motion)it->motion=PlatformMotion{{v[7],v[8],v[9]},v[10]};
        if(!replace(std::move(d)))return std::nullopt;
        return true;
    }
    bool target(Vec3 point){
        if(!location(point))return false;
        auto d=*map_;auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+1.5;
        d.objects.push_back({{next_,PropKind::crate,point,{0.7,1.5,0.7},30,{}},true});
        d.targets.push_back({next_,50,100});
        return replace(std::move(d));
    }
    bool moving_platform(Vec3 point,PlatformMotion motion){
        if(!location(point)||!valid_motion(motion))return false;
        auto d=*map_;auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+0.25;
        d.objects.push_back({{next_,PropKind::platform,point,{3,0.25,3},100,{}},false,motion});
        return replace(std::move(d));
    }
    std::optional<bool> configure_bridge(BodyId id,const BridgeValues& v){
        auto d=*map_;
        auto it=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& b){return b.first_id==id;});
        if(it==d.bridges.end()||!std::all_of(v.begin(),v.end(),[](double n){return std::isfinite(n);}))return std::nullopt;
        const auto old=bridge_values(*it);
        if(v==old)return false;
        if(!range(v[6],2,32)||std::floor(v[6])!=v[6])return std::nullopt;
        if(bridge_referenced(d,*it)&&!std::equal(v.begin(),v.begin()+9,old.begin()))return std::nullopt;
        // Never reassign existing bodies. The complete candidate also checks
        // overlap with every other object/bridge and the total body budget.
        it->start={v[0],v[1],v[2]};it->end={v[3],v[4],v[5]};
        it->segments=static_cast<unsigned>(v[6]);it->width=v[7];it->thickness=v[8];
        it->segment_mass=v[9];it->break_impulse=v[10];it->cable_height=v[11];
        it->cable_slack=v[12];it->cable_break_impulse=v[13];
        if(!replace(std::move(d)))return std::nullopt;
        return true;
    }
    bool bridge(Vec3 a,Vec3 b){
        if(!location(a)||!location(b))return false;
        const double span=std::hypot(b.x-a.x,b.z-a.z);
        if(span<2||span>40)return false;
        BridgeDesc row;row.first_id=next_;row.start=a+Vec3{0,0.14,0};row.end={b.x,row.start.y,b.z};
        row.segments=static_cast<unsigned>(std::clamp(std::ceil(span/2),2.0,20.0));row.width=6;row.segment_mass=180;row.cable_height=2;
        auto d=*map_;d.bridges.push_back(row);return replace(std::move(d));
    }
    bool goal(Vec3 p,BodyId body=0,double radius=3,double speed=100,double dwell=0){
        auto d=*map_;d.goals.push_back({body,p,radius,3,speed,dwell});return replace(std::move(d));
    }
    // One atomic undo item for editing and reordering a goal. Indices
    // are zero based here; the UI presents one-based positions.
    bool configure_goal(std::size_t index,std::size_t destination,const Goal& goal){
        if(index>=map_->goals.size()||destination>=map_->goals.size())return false;
        auto d=*map_;
        d.goals.erase(d.goals.begin()+static_cast<std::ptrdiff_t>(index));
        d.goals.insert(d.goals.begin()+static_cast<std::ptrdiff_t>(destination),goal);
        return replace(std::move(d));
    }
    bool set_plants(std::vector<Plant> plants){
        if(plants==map_->plants)return false;
        auto d=*map_;d.plants=std::move(plants);
        return replace_encodable(std::move(d));
    }
    bool plant_at(Vec3 p,PlantKind kind){
        auto g=ground(*map_);if(!g||!finite(p)||static_cast<unsigned>(kind)>3||map_->plants.size()>=max_plants)return false;
        const auto& f=*g->field;
        const double u=(p.x-f.x_origin())/(f.spacing()*double(f.width()-1)),
                     v=(p.z-f.z_origin())/(f.spacing()*double(f.depth()-1));
        if(u<0||u>1||v<0||v>1)return false;
        Plant plant{kind,static_cast<unsigned>(std::lround(u*plant_coordinate_max)),
            static_cast<unsigned>(std::lround(v*plant_coordinate_max)),0};
        plant.variant=((plant.u*31u)^(plant.v*17u)^static_cast<unsigned>(kind)*7u)&15u;
        const auto at=plant_position(*g,plant);
        if(!plant_visible_on_ground(*g,at)||std::hypot(at.x-map_->spawn.x,at.z-map_->spawn.z)<4)return false;
        for(const auto& goal:map_->goals)if(std::hypot(at.x-goal.center.x,at.z-goal.center.z)<goal.radius+2)return false;
        for(const auto& o:map_->objects)
            if(std::hypot(at.x-o.prop.center.x,at.z-o.prop.center.z)<norm(o.prop.half)+2+
                (o.motion?norm(o.motion->travel):0))return false;
        for(const auto& bridge:map_->bridges){
            const auto delta=bridge.end-bridge.start;
            const double length2=delta.x*delta.x+delta.z*delta.z;
            if(length2<=1e-12)continue;
            const double t=std::clamp(((at.x-bridge.start.x)*delta.x+(at.z-bridge.start.z)*delta.z)/length2,0.0,1.0);
            if(std::hypot(at.x-bridge.start.x-t*delta.x,at.z-bridge.start.z-t*delta.z)<bridge.width*0.5+2)return false;
        }
        for(const auto& other:map_->plants){
            const auto q=plant_position(*g,other);
            if(std::hypot(at.x-q.x,at.z-q.z)<(kind==PlantKind::grass&&other.kind==PlantKind::grass?0.5:2.0))return false;
        }
        auto plants=map_->plants;plants.push_back(plant);return set_plants(std::move(plants));
    }
    bool erase_plant_at(Vec3 p){
        auto g=ground(*map_);if(!g||!finite(p))return false;
        const auto& f=*g->field;
        if(p.x<f.x_origin()||p.x>f.x_origin()+f.spacing()*double(f.width()-1)||
            p.z<f.z_origin()||p.z>f.z_origin()+f.spacing()*double(f.depth()-1))return false;
        const auto& original=map_->plants;auto best=original.end();double distance=2.5;
        for(auto it=original.begin();it!=original.end();++it){
            const auto q=plant_position(*g,*it);
            const auto d=std::hypot(p.x-q.x,p.z-q.z);
            if(d<distance){distance=d;best=it;}
        }
        if(best==original.end())return false;
        const auto index=best-original.begin();
        auto plants=original;
        plants.erase(plants.begin()+index);return set_plants(std::move(plants));
    }
    bool set_water(std::vector<WaterRegion> water){
        if(water==map_->water)return false;
        auto d=*map_;d.water=std::move(water);
        return replace_encodable(std::move(d));
    }
    bool refine_terrain(){
        auto terrain=refined_terrain(map_->terrain);if(!terrain)return false;
        auto d=*map_;d.terrain=std::move(*terrain);
        // Reject before changing history if the larger document cannot be saved.
        return replace_encodable(std::move(d));
    }
    bool paint(Vec3 p,Surface surface,unsigned radius=0){
        if(!location(p)||!valid_surface(surface)||radius>3)return false;
        const auto& t=map_->terrain;
        const double fx=(p.x-t.x)/t.spacing,fz=(p.z-t.z)/t.spacing;
        if(fx<0||fz<0||fx>=double(t.nx-1)||fz>=double(t.nz-1))return false;
        const auto cx=static_cast<int>(std::floor(fx)),cz=static_cast<int>(std::floor(fz));
        const int r=static_cast<int>(radius);
        std::optional<Definition> candidate;
        for(int z=std::max(0,cz-r);z<=std::min(static_cast<int>(t.nz)-2,cz+r);++z)
            for(int x=std::max(0,cx-r);x<=std::min(static_cast<int>(t.nx)-2,cx+r);++x){
                const auto index=static_cast<std::size_t>(z)*(t.nx-1)+static_cast<std::size_t>(x);
                if(t.materials[index]!=surface){
                    if(!candidate)candidate.emplace(*map_);
                    candidate->terrain.materials[index]=surface;
                }
            }
        return candidate&&replace(std::move(*candidate));
    }
    bool rules(Rules rules,double limit){
        auto d=*map_;d.rules=rules;d.time_limit=limit;return replace(std::move(d));
    }
    bool spawn(Vec3 p){
        auto d=*map_;d.spawn=p+Vec3{0,1,0};return replace(std::move(d));
    }
    bool rock(Vec3 p,bool ridge){
        if(!location(p))return false;
        auto d=*map_;const auto& t=d.terrain;
        const auto ix=static_cast<unsigned>(std::lround((p.x-t.x)/t.spacing)),
                   iz=static_cast<unsigned>(std::lround((p.z-t.z)/t.spacing));
        const auto variant=((ix*31u)^(iz*17u))&15u;
        if(!sculpt_rock(d,p,ridge,variant))return false;
        return replace_encodable(std::move(d));
    }
    bool height(Vec3 p,double amount,unsigned radius=0,bool level=false){
        if(!location(p)||radius>3||!(level?range(amount,-20,20):range(amount,-2,2)))return false;
        const auto& t=map_->terrain;
        const auto x=std::lround((p.x-t.x)/t.spacing),z=std::lround((p.z-t.z)/t.spacing);
        if(x<0||z<0||x>=long(t.nx)||z>=long(t.nz))return false;
        const long r=radius;std::optional<Definition> candidate;
        for(long j=std::max(0L,z-r);j<=std::min(long(t.nz)-1,z+r);++j)
            for(long i=std::max(0L,x-r);i<=std::min(long(t.nx)-1,x+r);++i){
                const auto index=static_cast<std::size_t>(j)*t.nx+static_cast<std::size_t>(i);
                const auto h=t.heights[index];
                const double next=level?amount:std::clamp(h+amount,-20.0,20.0);
                if(next!=h){
                    if(!candidate)candidate.emplace(*map_);
                    candidate->terrain.heights[index]=next;
                }
            }
        return candidate&&replace(std::move(*candidate));
    }
    // Duplicate the element itself, never its external references. A goal copy
    // deliberately keeps its original cargo binding and is appended to the route.
    std::optional<Selection> duplicate(Selection s,Vec3 offset){
        if(!finite(offset)||std::abs(offset.x)>1000||std::abs(offset.y)>100||std::abs(offset.z)>1000||norm(offset)<1e-8)return std::nullopt;
        auto d=*map_;Selection result{s.kind,next_};
        if(s.kind==Element::object){
            auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==s.id;});
            if(it==d.objects.end())return std::nullopt;
            auto copy=*it;copy.prop.id=next_;copy.prop.center=copy.prop.center+offset;
            if(const auto* t=object_target(d,s.id)){auto target=*t;target.body=next_;d.targets.push_back(target);}
            d.objects.push_back(copy);
        }else if(s.kind==Element::bridge){
            auto it=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& b){return b.first_id==s.id;});
            if(it==d.bridges.end())return std::nullopt;
            auto copy=*it;copy.first_id=next_;copy.start=copy.start+offset;copy.end=copy.end+offset;d.bridges.push_back(copy);
        }else{
            if(!s.id||s.id>d.goals.size())return std::nullopt;
            auto copy=d.goals[s.id-1];copy.center=copy.center+offset;d.goals.push_back(copy);
            result.id=static_cast<BodyId>(d.goals.size());
        }
        if(!replace(std::move(d)))return std::nullopt;
        return result;
    }
    // Index zero appends; otherwise one-based index from a revision-checked
    // snapshot. Native map compilation remains the final authority.
    std::optional<bool> configure_link(std::size_t index,const Link& link){
        if(index>map_->links.size())return std::nullopt;
        if(index&&link_values(map_->links[index-1])==link_values(link))return false;
        auto d=*map_;
        if(index){
            d.links[index-1]=link;
        }else d.links.push_back(link);
        if(!replace(std::move(d)))return std::nullopt;
        return true;
    }
    bool erase_link(std::size_t index){
        if(!index||index>map_->links.size())return false;
        auto d=*map_;
        d.links.erase(d.links.begin()+static_cast<std::ptrdiff_t>(index-1));
        return replace(std::move(d));
    }
    bool erase(Selection s){
        auto d=*map_;std::set<BodyId> removed;
        if(s.kind==Element::object){
            if(!std::erase_if(d.objects,[&](const auto& o){return o.prop.id==s.id;}))return false;
            removed.insert(s.id);
        }else if(s.kind==Element::bridge){
            auto it=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& b){return b.first_id==s.id;});
            if(it==d.bridges.end())return false;
            for(unsigned i=0;i<it->segments;++i)removed.insert(it->first_id+i);
            d.bridges.erase(it);
        }else{
            if(!s.id||s.id>d.goals.size())return false;
            d.goals.erase(d.goals.begin()+static_cast<std::ptrdiff_t>(s.id-1));
        }
        std::erase_if(d.targets,[&](const auto& t){return removed.contains(t.body);});
        std::erase_if(d.links,[&](const auto& l){return removed.contains(l.a)||removed.contains(l.b);});
        std::erase_if(d.goals,[&](const auto& g){return removed.contains(g.body);});
        if(d.goals.empty())d.rules={};
        return replace(std::move(d));
    }
};

// One-entry cache keyed by immutable map identity. Weak ownership avoids
// retaining discarded history snapshots and pointer-reuse aliasing.
class PreviewCache {
    std::weak_ptr<const Definition> source_;
    Preview value_;
    std::size_t builds_{};
public:
    const Preview& get(const Editor& editor){
        const auto source=editor.snapshot();
        if(source_.lock()!=source){
            value_=preview(*source);source_=source;++builds_;
        }
        return value_;
    }
    void clear(){source_.reset();value_={};}
    std::size_t builds()const{return builds_;}
};
}
