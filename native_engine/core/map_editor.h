#pragma once
#include "map_json.h"
#include "render_links.h"
#include <deque>
namespace cv::maps {
enum class Element {object,bridge,goal};
struct Selection {Element kind;BodyId id;auto operator<=>(const Selection&)const=default;};
struct Preview {render::Scene scene;std::vector<std::pair<Selection,Box>> picks;};
inline Preview preview(const Definition& d){
    Preview p;auto world=compile_world(d);if(!world)return p;
    std::map<BodyId,BodyId> bridge_ids;
    for(const auto& b:d.bridges)for(unsigned i=0;i<b.segments;++i)bridge_ids.emplace(b.first_id+i,b.first_id);
    const auto append=[&](BodyId id,const Box& box,Vec3 color){
        if(std::any_of(d.targets.begin(),d.targets.end(),[&](const auto& t){return t.body==id;}))color={0.9,0.7,0.15};
        const auto bridge=bridge_ids.find(id);
        const Selection s=bridge==bridge_ids.end()?Selection{Element::object,id}:Selection{Element::bridge,bridge->second};
        p.scene.instances.push_back({{render::Kind::prop,id,0},id,box,color});p.picks.emplace_back(s,box);
    };
    for(const auto& [id,b]:world->bodies())for(const auto& box:collider(b).boxes)
        append(id,box,world->moving_platform(id)?Vec3{0.25,0.55,0.8}:bridge_ids.contains(id)?Vec3{0.56,0.42,0.25}:Vec3{0.7,0.5,0.25});
    for(const auto& [id,b]:world->obstacles())append(id,b,world->moving_platform(id)?Vec3{0.25,0.55,0.8}:Vec3{0.48,0.51,0.55});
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
        p.scene.instances.push_back({{render::Kind::obstacle,id,0},0,b,{0.2,0.65,0.3}});
        p.picks.emplace_back(Selection{Element::goal,id},b);
    }
    return p;
}
inline std::optional<Selection> pick(const Preview& p,Vec3 origin,Vec3 direction){
    std::optional<Selection> result;double nearest=200;
    for(const auto& [s,box]:p.picks)if(auto h=ray_box(box,origin,direction,nearest)){
        if(h->distance<nearest){nearest=h->distance;result=s;}
    }
    return result;
}
class Editor {
    Definition map_=proving_ground();
    std::deque<Definition> undo_,redo_;
    BodyId next_=1000;
    void observe(){
        for(const auto& o:map_.objects)next_=std::max(next_,o.prop.id+1);
        for(const auto& b:map_.bridges)next_=std::max(next_,b.first_id+b.segments);
    }
    static void push(std::deque<Definition>& q,const Definition& d){if(q.size()==24)q.pop_front();q.push_back(d);}
public:
    Editor(){observe();}
    const Definition& design()const{return map_;}
    bool replace(Definition d){
        if(!valid(d))return false;
        push(undo_,map_);redo_.clear();map_=std::move(d);observe();return true;
    }
    bool can_undo()const{return !undo_.empty();}
    bool can_redo()const{return !redo_.empty();}
    bool undo(){if(undo_.empty())return false;push(redo_,map_);map_=std::move(undo_.back());undo_.pop_back();return true;}
    bool redo(){if(redo_.empty())return false;push(undo_,map_);map_=std::move(redo_.back());redo_.pop_back();return true;}
    bool import(std::string_view bytes){Definition d;return decode(bytes,d)&&replace(std::move(d));}
    std::optional<std::string> save()const{return encode(map_);}
    bool object(PropKind kind,Vec3 point,Vec3 half,double mass,bool fixed){
        Definition d=map_;
        if(!location(point))return false;
        auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+half.y;
        d.objects.push_back({{next_,kind,point,half,mass,{}},fixed});
        return replace(std::move(d));
    }
    bool target(Vec3 point){
        if(!location(point))return false;
        auto d=map_;auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+1.5;
        d.objects.push_back({{next_,PropKind::crate,point,{0.7,1.5,0.7},30,{}},true});
        d.targets.push_back({next_,50,100});
        return replace(std::move(d));
    }
    bool moving_platform(Vec3 point,PlatformMotion motion){
        if(!location(point)||!valid_motion(motion))return false;
        auto d=map_;auto g=ground(d);if(!g)return false;
        point.x=std::round(point.x*2)*0.5;point.z=std::round(point.z*2)*0.5;
        point.y=g->sample(point).height+0.25;
        d.objects.push_back({{next_,PropKind::platform,point,{3,0.25,3},100,{}},false,motion});
        return replace(std::move(d));
    }
    bool bridge(Vec3 a,Vec3 b){
        if(!location(a)||!location(b))return false;
        const double span=std::hypot(b.x-a.x,b.z-a.z);
        if(span<2||span>40)return false;
        BridgeDesc row;row.first_id=next_;row.start=a+Vec3{0,0.14,0};row.end={b.x,row.start.y,b.z};
        row.segments=static_cast<unsigned>(std::clamp(std::ceil(span/2),2.0,20.0));row.width=6;row.segment_mass=180;row.cable_height=2;
        auto d=map_;d.bridges.push_back(row);return replace(std::move(d));
    }
    bool goal(Vec3 p,BodyId body=0,double radius=3,double speed=100,double dwell=0){
        auto d=map_;d.goals.push_back({body,p,radius,3,speed,dwell});return replace(std::move(d));
    }
    // One atomic undo item for editing and reordering a goal. Indices
    // are zero based here; the UI presents one-based positions.
    bool configure_goal(std::size_t index,std::size_t destination,const Goal& goal){
        auto d=map_;
        if(index>=d.goals.size()||destination>=d.goals.size())return false;
        d.goals.erase(d.goals.begin()+static_cast<std::ptrdiff_t>(index));
        d.goals.insert(d.goals.begin()+static_cast<std::ptrdiff_t>(destination),goal);
        return replace(std::move(d));
    }
    bool paint(Vec3 p,Surface surface,unsigned radius=0){
        if(!location(p)||static_cast<unsigned>(surface)>4||radius>3)return false;
        auto d=map_;auto& t=d.terrain;
        const double fx=(p.x-t.x)/t.spacing,fz=(p.z-t.z)/t.spacing;
        if(fx<0||fz<0||fx>=double(t.nx-1)||fz>=double(t.nz-1))return false;
        const auto cx=static_cast<int>(std::floor(fx)),cz=static_cast<int>(std::floor(fz));
        const int r=static_cast<int>(radius);
        bool changed=false;
        for(int z=std::max(0,cz-r);z<=std::min(static_cast<int>(t.nz)-2,cz+r);++z)
            for(int x=std::max(0,cx-r);x<=std::min(static_cast<int>(t.nx)-2,cx+r);++x){
                auto& cell=t.materials[static_cast<std::size_t>(z)*(t.nx-1)+static_cast<std::size_t>(x)];
                if(cell!=surface){cell=surface;changed=true;}
            }
        return changed&&replace(std::move(d));
    }
    bool rules(Rules rules,double limit){
        auto d=map_;d.rules=rules;d.time_limit=limit;return replace(std::move(d));
    }
    bool spawn(Vec3 p){
        auto d=map_;d.spawn=p+Vec3{0,1,0};return replace(std::move(d));
    }
    bool height(Vec3 p,double amount){
        if(!location(p)||!range(amount,-2,2))return false;
        auto d=map_;auto& t=d.terrain;
        const auto x=std::lround((p.x-t.x)/t.spacing),z=std::lround((p.z-t.z)/t.spacing);
        if(x<0||z<0||x>=long(t.nx)||z>=long(t.nz))return false;
        auto& h=t.heights[static_cast<std::size_t>(z)*t.nx+static_cast<std::size_t>(x)];h=std::clamp(h+amount,-20.0,20.0);
        return replace(std::move(d));
    }
    bool erase(Selection s){
        auto d=map_;std::set<BodyId> removed;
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
}
