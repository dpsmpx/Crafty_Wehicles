#pragma once
#include "frame_json.h"
#include "render_links.h"
#include <deque>
namespace cv::editor {
using namespace cv::physics;
using frame::Id;
using frame::Design;
using frame::Fault;
using frame::Cell;
enum class ObjectKind {part,beam,node,flex};
struct Selection {ObjectKind kind;Id id;auto operator<=>(const Selection&)const=default;};
struct Pick {Selection object;Vec3 point,normal;double distance;};
// Edit the design, never a running physics body. Each accepted operation
// commits one canonical snapshot. Incomplete/disconnected designs are legal
// in the editor; playability is tested separately before simulation.
class Editor {
    Design design_;
    std::deque<Design> undo_,redo_;
    Id next_part_=1,next_node_=1,next_beam_=1,next_flex_=1;
    static constexpr std::size_t history_limit=32;
    void observe_ids(){
        next_part_=std::max(next_part_,design_.blocks.next_id);
        for(const auto& n:design_.nodes)next_node_=std::max(next_node_,n.id+1);
        for(const auto& b:design_.beams)next_beam_=std::max(next_beam_,b.id+1);
        for(const auto& f:design_.flex)next_flex_=std::max(next_flex_,f.id+1);
    }
    static void push(std::deque<Design>& h,const Design& d){
        if(h.size()>=history_limit)h.pop_front();
        h.push_back(d);
    }
    Fault commit(Design d){
        Design canonical;
        const auto err=frame::replace(canonical,std::move(d));
        if(err!=Fault::none)return err;
        if(canonical==design_)return Fault::none;
        push(undo_,design_);redo_.clear();design_=std::move(canonical);observe_ids();return Fault::none;
    }
public:
    const Design& design()const{return design_;}
    bool can_undo()const{return !undo_.empty();}
    bool can_redo()const{return !redo_.empty();}
    bool undo(){
        if(undo_.empty())return false;
        push(redo_,design_);design_=std::move(undo_.back());undo_.pop_back();return true;
    }
    bool redo(){
        if(redo_.empty())return false;
        push(undo_,design_);design_=std::move(redo_.back());redo_.pop_back();return true;
    }
    Fault set_design(Design d){return commit(std::move(d));}
    bool load(std::string_view bytes){
        Design d;if(!frame::decode_json(bytes,d))return false;
        return commit(std::move(d))==Fault::none;
    }
    std::optional<std::string> save()const{return frame::encode_json(design_);}
    Fault add_part(std::string kind,Cell at,unsigned orientation=0){
        auto d=design_;d.blocks.next_id=next_part_;
        if(domain::add_part(d.blocks,std::move(kind),at,orientation)!=domain::Fault::none)return Fault::blocks;
        return commit(std::move(d));
    }
    std::optional<domain::Config> logic_config(Id id)const{
        for(const auto& p:design_.blocks.parts)if(p.id==id){
            auto settings=p.settings;
            if(!settings.contains("logic"))settings["logic"]={};
            if(!domain::normalize_settings(p.kind,settings))return std::nullopt;
            return settings.at("logic");
        }
        return std::nullopt;
    }
    Fault set_logic(Id id,unsigned a,unsigned b,unsigned out,double threshold){
        if(a>16||b>16||out>16||!std::isfinite(threshold)||threshold<0||threshold>1)return Fault::blocks;
        auto d=design_;
        auto p=std::find_if(d.blocks.parts.begin(),d.blocks.parts.end(),[&](const auto& x){return x.id==id;});
        if(p==d.blocks.parts.end())return Fault::reference;
        p->settings["logic"]={{"a",double(a)},{"b",double(b)},{"out",double(out)},{"threshold",threshold}};
        if(!domain::normalize_settings(p->kind,p->settings))return Fault::blocks;
        return commit(std::move(d));
    }
    Fault add_node(Cell quarter,std::optional<frame::Port> port={}){
        auto d=design_;d.nodes.push_back({next_node_,quarter,port});return commit(std::move(d));
    }
    Fault add_port(Id part,Cell cell,Cell normal){
        return add_node({cell.x*4+normal.x*2,cell.y*4+normal.y*2,cell.z*4+normal.z*2},frame::Port{part,cell,normal});
    }
    Fault add_beam(Id a,Id b,frame::Material m=frame::Material::steel,frame::Section s=frame::Section::standard){
        auto d=design_;d.beams.push_back({next_beam_,a,b,m,s});return commit(std::move(d));
    }
    Fault add_flex(frame::Flex f){
        auto d=design_;f.id=next_flex_;d.flex.push_back(f);return commit(std::move(d));
    }
    Fault set_flex(Id id,frame::Flex f){
        auto d=design_;
        auto it=std::find_if(d.flex.begin(),d.flex.end(),[&](const auto& v){return v.id==id;});
        if(it==d.flex.end())return Fault::reference;
        f.id=id;f.a=it->a;f.b=it->b;*it=f;return commit(std::move(d));
    }
    Fault set_beam(Id id,frame::Material m,frame::Section s){
        auto d=design_;
        auto i=std::find_if(d.beams.begin(),d.beams.end(),[&](const auto& b){return b.id==id;});
        if(i==d.beams.end())return Fault::reference;
        i->material=m;i->section=s;return commit(std::move(d));
    }
    Fault move_node(Id id,Cell quarter){
        auto d=design_;
        auto i=std::find_if(d.nodes.begin(),d.nodes.end(),[&](const auto& n){return n.id==id;});
        if(i==d.nodes.end())return Fault::reference;
        if(i->port)return Fault::port;
        i->quarter=quarter;return commit(std::move(d));
    }
    Fault move_part(Id id,Cell at,unsigned orientation){
        if(!vehicle::inside(at)||orientation>=domain::bases.size())return Fault::bounds;
        auto d=design_;
        auto i=std::find_if(d.blocks.parts.begin(),d.blocks.parts.end(),[&](const auto& p){return p.id==id;});
        if(i==d.blocks.parts.end())return Fault::reference;
        const auto old=i->anchor;
        const Cell delta{at.x-old.x,at.y-old.y,at.z-old.z};
        for(auto& n:d.nodes)if(n.port&&n.port->part==id){
            // A rotated face needs an explicit new port. Do not silently
            // alter its attachment or leave it at the old coordinates.
            if(i->yaw!=orientation)return Fault::port;
            n.port->cell=vehicle::add(n.port->cell,delta);
            n.quarter=vehicle::add(n.quarter,{delta.x*4,delta.y*4,delta.z*4});
        }
        i->anchor=at;i->yaw=orientation;return commit(std::move(d));
    }
    Fault erase(Selection s){
        auto d=design_;
        std::set<Id> removed;
        if(s.kind==ObjectKind::part){
            if(!domain::erase_part(d.blocks,s.id))return Fault::reference;
            for(const auto& n:d.nodes)if(n.port&&n.port->part==s.id)removed.insert(n.id);
        }else if(s.kind==ObjectKind::node){
            if(std::none_of(d.nodes.begin(),d.nodes.end(),[&](const auto& n){return n.id==s.id;}))return Fault::reference;
            removed.insert(s.id);
        }else if(s.kind==ObjectKind::flex){
            if(!std::erase_if(d.flex,[&](const auto& f){return f.id==s.id;}))return Fault::reference;
        }else{
            if(!std::erase_if(d.beams,[&](const auto& b){return b.id==s.id;}))return Fault::reference;
        }
        std::erase_if(d.nodes,[&](const auto& n){return removed.contains(n.id);});
        std::erase_if(d.beams,[&](const auto& b){return removed.contains(b.a)||removed.contains(b.b);});
        std::erase_if(d.flex,[&](const auto& f){return removed.contains(f.a)||removed.contains(f.b);});
        return commit(std::move(d));
    }
    std::optional<Vehicle> test_drive(Vec3 origin={0,1,0})const{
        return Vehicle::create_hybrid(design_,origin);
    }
};
// Editor scene in design coordinates, including disconnected construction.
// Node markers are selection aids, not physical shapes.
inline render::Scene preview(const Design& design){
    render::Scene result;
    frame::Index index;if(frame::inspect(design,index)!=Fault::none)return result;
    for(const auto& p:design.blocks.parts){
        const auto& spec=*domain::find_spec(p.kind);
        std::uint32_t piece=0;
        for(auto c:domain::footprint(spec,p.anchor,p.yaw))
            result.instances.push_back({{render::Kind::part,p.id,piece++},0,{{double(c.x),double(c.y),double(c.z)},{0.5,0.5,0.5}},spec.color});
    }
    for(const auto& g:index.geometry)
        result.instances.push_back({{render::Kind::beam,g.id,0},0,{g.shape.center,g.shape.half,g.shape.axes},{0.65,0.7,0.74}});
    for(const auto& f:design.flex){
        const auto a=frame::position(design.nodes[index.nodes.at(f.a)].quarter);
        const auto b=frame::position(design.nodes[index.nodes.at(f.b)].quarter);
        const bool rope=f.kind==frame::FlexKind::rope;
        const auto color=rope?Vec3{0.65,0.42,0.20}:f.kind==frame::FlexKind::damper?Vec3{0.52,0.38,0.82}:Vec3{0.25,0.72,0.37};
        if(auto shape=render::link_box(a,b,rope?0.035:0.065))
            result.instances.push_back({{render::Kind::flex,f.id,0},0,*shape,color});
    }
    return result;
}
inline ObjectKind object_kind(render::Kind kind){
    if(kind==render::Kind::beam)return ObjectKind::beam;
    if(kind==render::Kind::flex)return ObjectKind::flex;
    return ObjectKind::part;
}
inline std::optional<Pick> pick(const Design& design,Vec3 origin,Vec3 direction,double max_distance=100){
    if(!finite(origin)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(max_distance)||max_distance<0)return std::nullopt;
    std::optional<Pick> best;
    const auto test=[&](Selection s,const Box& box){
        auto h=ray_box(box,origin,direction,max_distance);
        if(h&&(!best||h->distance<best->distance-1e-8||(std::abs(h->distance-best->distance)<=1e-8&&s<best->object)))
            best=Pick{s,h->point,h->normal,h->distance};
    };
    for(const auto& i:preview(design).instances)
        test({object_kind(i.key.kind),i.key.id},i.shape);
    for(const auto& n:design.nodes)test({ObjectKind::node,n.id},{frame::position(n.quarter),{0.10,0.10,0.10}});
    return best;
}
}
