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
    static std::optional<unsigned> reflected_orientation(unsigned orientation){
        if(orientation>=domain::bases.size())return std::nullopt;
        const auto mirror=[](Cell c){return Cell{-c.x,c.y,c.z};};
        const auto r=domain::bases[orientation];auto x=mirror(r.x);x={-x.x,-x.y,-x.z};
        const domain::Rotation reflected{x,mirror(r.y),mirror(r.z)};
        auto it=std::find(domain::bases.begin(),domain::bases.end(),reflected);
        if(it==domain::bases.end())return std::nullopt;
        return static_cast<unsigned>(it-domain::bases.begin());
    }
    // Read-only trial uses the same validation and ID allocator as commit.
    Fault placement_fault(std::string_view kind,Cell at,unsigned orientation,bool mirrored)const{
        Editor scratch;scratch.design_=design_;scratch.next_part_=next_part_;
        return mirrored?scratch.add_mirrored(std::string(kind),at,orientation):scratch.add_part(std::string(kind),at,orientation);
    }
    Fault add_mirrored(std::string kind,Cell at,unsigned orientation){
        if(!vehicle::inside(at)||orientation>=domain::bases.size())return Fault::bounds;
        if(at.x==0)return add_part(std::move(kind),at,orientation);
        if(kind=="cab")return Fault::drive;
        const auto mirror=[](Cell c){return Cell{-c.x,c.y,c.z};};
        const auto reflected=reflected_orientation(orientation);
        if(!reflected)return Fault::bounds;
        auto d=design_;d.blocks.next_id=next_part_;
        if(domain::add_part(d.blocks,kind,at,orientation)!=domain::Fault::none||
           domain::add_part(d.blocks,std::move(kind),mirror(at),*reflected)!=domain::Fault::none)return Fault::blocks;
        return commit(std::move(d));
    }
    struct GroupScope {
        std::set<Id> parts,nodes,beams,flex,boundary_beams,boundary_flex;
        bool cab=false;
    };
    std::optional<GroupScope> group_scope(const std::set<Selection>& selection)const{
        if(selection.empty())return std::nullopt;
        auto expanded=selection;
        // Selecting a beam or flexible link means selecting its endpoints.
        for(const auto s:selection){
            if(s.kind==ObjectKind::beam){
                const auto it=std::find_if(design_.beams.begin(),design_.beams.end(),[&](const auto& b){return b.id==s.id;});
                if(it==design_.beams.end())return std::nullopt;
                expanded.erase(s);expanded.insert({ObjectKind::node,it->a});expanded.insert({ObjectKind::node,it->b});
            }else if(s.kind==ObjectKind::flex){
                const auto it=std::find_if(design_.flex.begin(),design_.flex.end(),[&](const auto& f){return f.id==s.id;});
                if(it==design_.flex.end())return std::nullopt;
                expanded.erase(s);expanded.insert({ObjectKind::node,it->a});expanded.insert({ObjectKind::node,it->b});
            }
        }
        GroupScope result;auto& parts=result.parts;auto& nodes=result.nodes;
        for(auto s:expanded){
            if(s.kind==ObjectKind::part){
                if(std::none_of(design_.blocks.parts.begin(),design_.blocks.parts.end(),[&](const auto& p){return p.id==s.id;}))return std::nullopt;
                parts.insert(s.id);
            }else if(s.kind==ObjectKind::node){
                auto n=std::find_if(design_.nodes.begin(),design_.nodes.end(),[&](const auto& p){return p.id==s.id;});
                if(n==design_.nodes.end())return std::nullopt;
                if(n->port)parts.insert(n->port->part);
                nodes.insert(s.id);
            }else return std::nullopt;
        }
        for(const auto& n:design_.nodes)if(n.port&&parts.contains(n.port->part))nodes.insert(n.id);
        for(const auto& p:design_.blocks.parts)if(parts.contains(p.id)&&p.kind=="cab")result.cab=true;
        const auto count_links=[&](const auto& links,auto& internal,auto& boundary){
            for(const auto& l:links){
                const bool a=nodes.contains(l.a),b=nodes.contains(l.b);
                if(a&&b)internal.insert(l.id);
                else if(a!=b)boundary.insert(l.id);
            }
        };
        count_links(design_.beams,result.beams,result.boundary_beams);
        count_links(design_.flex,result.flex,result.boundary_flex);
        return result;
    }
    // Expand only across explicit frame connections. Grid adjacency alone
    // does not imply a request to select the entire vehicle.
    std::optional<std::set<Selection>> connected_group(const std::set<Selection>& selection)const{
        auto current=selection;
        for(;;){
            const auto scope=group_scope(current);if(!scope)return std::nullopt;
            if(scope->boundary_beams.empty()&&scope->boundary_flex.empty()){
                for(auto id:scope->parts)current.insert({ObjectKind::part,id});
                for(auto id:scope->nodes)current.insert({ObjectKind::node,id});
                return current;
            }
            for(auto id:scope->boundary_beams)current.insert({ObjectKind::beam,id});
            for(auto id:scope->boundary_flex)current.insert({ObjectKind::flex,id});
        }
    }
    // Parts carry their ports. Copies include only internal connections;
    // translating a selection spanning a boundary connection is rejected.
    Fault transform_group(const std::set<Selection>& selection,Cell delta,bool copy,unsigned rotation=0,Cell pivot={}){
        if(selection.empty())return Fault::reference;
        if(delta.x<-32||delta.x>32||delta.y<-16||delta.y>16||delta.z<-32||delta.z>32||rotation>=domain::bases.size()||!vehicle::inside(pivot))return Fault::bounds;
        const auto basis=domain::bases[rotation];
        const auto point=[&](Cell at,Cell origin,Cell offset){return vehicle::add(vehicle::add(origin,vehicle::transform(basis,{at.x-origin.x,at.y-origin.y,at.z-origin.z})),offset);};
        const auto scope=group_scope(selection);if(!scope)return Fault::reference;
        const auto& parts=scope->parts;const auto& nodes=scope->nodes;
        if(!copy&&(!scope->boundary_beams.empty()||!scope->boundary_flex.empty()))return Fault::reference;
        auto d=design_;std::map<Id,Id> pm,nm;
        auto np=next_part_,nn=next_node_,nb=next_beam_,nf=next_flex_;
        for(const auto& p:design_.blocks.parts)if(parts.contains(p.id)){
            auto q=p;q.anchor=point(q.anchor,pivot,delta);
            const auto prior=domain::bases[p.yaw];
            const domain::Rotation oriented{vehicle::transform(basis,prior.x),vehicle::transform(basis,prior.y),vehicle::transform(basis,prior.z)};
            const auto it=std::find(domain::bases.begin(),domain::bases.end(),oriented);
            if(it==domain::bases.end())return Fault::bounds;
            q.yaw=static_cast<unsigned>(it-domain::bases.begin());
            if(copy){
                if(p.kind=="cab"||np>100000000)return Fault::drive;
                q.id=np++;d.blocks.parts.push_back(q);
            }else *std::find_if(d.blocks.parts.begin(),d.blocks.parts.end(),[&](const auto& r){return r.id==p.id;})=q;
            pm.emplace(p.id,q.id);
        }
        if(copy)d.blocks.next_id=np;
        const Cell quarter{delta.x*4,delta.y*4,delta.z*4},quarter_pivot{pivot.x*4,pivot.y*4,pivot.z*4};
        for(const auto& n:design_.nodes)if(nodes.contains(n.id)){
            auto q=n;q.quarter=point(q.quarter,quarter_pivot,quarter);
            if(q.port){q.port->part=pm.at(q.port->part);q.port->cell=point(q.port->cell,pivot,delta);q.port->normal=vehicle::transform(basis,q.port->normal);}
            if(copy){if(nn>100000000)return Fault::limit;q.id=nn++;d.nodes.push_back(q);}
            else *std::find_if(d.nodes.begin(),d.nodes.end(),[&](const auto& r){return r.id==n.id;})=q;
            nm.emplace(n.id,q.id);
        }
        if(copy){
            for(auto b:design_.beams)if(nodes.contains(b.a)&&nodes.contains(b.b)){
                if(nb>100000000)return Fault::limit;
                b.id=nb++;b.a=nm.at(b.a);b.b=nm.at(b.b);d.beams.push_back(b);
            }
            for(auto f:design_.flex)if(nodes.contains(f.a)&&nodes.contains(f.b)){
                if(nf>100000000)return Fault::limit;
                f.id=nf++;f.a=nm.at(f.a);f.b=nm.at(f.b);d.flex.push_back(f);
            }
        }
        return commit(std::move(d));
    }
    Fault paint_parts(const std::set<Id>& ids,unsigned color){
        if(ids.empty())return Fault::reference;
        if(color>=domain::paint_palette.size())return Fault::bounds;
        auto d=design_;std::size_t matched=0;
        for(auto& p:d.blocks.parts)if(ids.contains(p.id)){
            ++matched;
            if(color)p.settings["paint"]={{"value",double(color)}};
            else p.settings.erase("paint");
        }
        if(matched!=ids.size())return Fault::reference;
        return commit(std::move(d));
    }
    Fault erase_group(const std::set<Selection>& selection){
        if(selection.empty())return Fault::reference;
        Editor candidate;candidate.design_=design_;
        for(auto s:selection){
            const auto result=candidate.erase(s);
            if(result!=Fault::none&&result!=Fault::reference)return result;
        }
        return commit(std::move(candidate.design_));
    }
    std::optional<domain::Config> tuning(Id id,std::string_view kind)const{
        for(const auto& p:design_.blocks.parts)if(p.id==id){
            const auto* spec=domain::find_spec(p.kind);
            domain::Config cfg;
            if(kind=="wheel_config"&&spec->has(domain::Flag::wheel)){
                for(const char* key:{"spring","travel","damping","grip","steering","drive","brake"})cfg[key]=100.0;
                cfg["ride_height"]=0.0;
            }else if(kind=="transmission"&&p.kind=="cab")cfg={{"mode",std::string("direct")},{"profile",std::string("road")},{"steering_mode",std::string("axle")},{"tire_model",std::string("force")}};
            else if(kind=="weapon_config"&&spec->has(domain::Flag::weapon))cfg={{"group",1.0},{"powered",false}};
            else if(kind=="suspension_joint"&&(p.kind=="suspension_hinge"||p.kind=="steering_pivot"))cfg={{"angle_deg",30.0},{"joint_strength",100.0}};
            else if(kind=="actuator_config"&&!spec->actuator.empty())cfg={{"range",100.0},{"speed",100.0},{"force",100.0},{"initial",0.0},{"bipolar",false}};
            else return std::nullopt;
            if(auto it=p.settings.find(std::string(kind));it!=p.settings.end())for(const auto& [key,value]:it->second)cfg[key]=value;
            return cfg;
        }
        return std::nullopt;
    }
    Fault set_tuning(Id id,std::string kind,domain::Config cfg){
        if(!tuning(id,kind))return Fault::reference;
        auto d=design_;
        for(auto& p:d.blocks.parts)if(p.id==id){
            p.settings[std::move(kind)]=std::move(cfg);
            if(!domain::normalize_settings(p.kind,p.settings))return Fault::blocks;
            return commit(std::move(d));
        }
        return Fault::reference;
    }
    std::optional<Id> axle_partner(Id id)const{
        domain::Index ix;if(domain::index(design_.blocks,ix)!=domain::Fault::none)return std::nullopt;
        auto at=ix.rows.find(id);if(at==ix.rows.end())return std::nullopt;
        return domain::paired_wheel(design_.blocks,ix,design_.blocks.parts[at->second]);
    }
    Fault set_axle_tuning(Id id,Id partner,domain::Config cfg){
        if(axle_partner(id)!=partner)return Fault::reference;
        auto other=tuning(partner,"wheel_config");
        if(!other)return Fault::reference;
        // Synchronize suspension, not individual drive/steering/grip/brake.
        for(const char* key:{"spring","travel","damping","ride_height"}){
            auto field=cfg.find(key);if(field==cfg.end())return Fault::blocks;
            (*other)[key]=field->second;
        }
        auto d=design_;
        for(auto& p:d.blocks.parts)if(p.id==id||p.id==partner){
            p.settings["wheel_config"]=p.id==id?cfg:*other;
            if(!domain::normalize_settings(p.kind,p.settings))return Fault::blocks;
        }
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
        if(!vehicle::inside(cell)||std::find(vehicle::axes.begin(),vehicle::axes.end(),normal)==vehicle::axes.end())return Fault::bounds;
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
        if(spec.has(domain::Flag::wheel)){
            const Vec3 mount{double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)};
            const auto g=domain::mounted_suspension_geometry(design.blocks,index.blocks,p);
            const auto center=mount-Vec3{0,g.rest,0};
            const auto a=render::part_visual_axes(p.yaw);
            result.instances.push_back({{render::Kind::wheel,p.id,0},0,{center,{domain::wheel_radius,tire_half_width,domain::wheel_radius},{a[2],a[0],a[1]},ShapeKind::prism24},domain::paint_color(spec.color,p.settings),spec.id,a});
            if(auto direction=domain::wheel_support_direction(design.blocks,index.blocks,p))
                result.wheel_mounts.push_back({mount+Vec3{double(direction->x),double(direction->y),double(direction->z)}*0.5,mount,center,{render::Kind::wheel,p.id,0,0}});
            continue;
        }
        std::uint32_t piece=0;
        for(auto c:domain::footprint(spec,p.anchor,p.yaw))
            result.instances.push_back({{render::Kind::part,p.id,piece++},0,{{double(c.x),double(c.y),double(c.z)},{0.5,0.5,0.5}},domain::paint_color(spec.color,p.settings),spec.id,render::part_visual_axes(p.yaw)});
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
