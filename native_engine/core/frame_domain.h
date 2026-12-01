#pragma once
#include "collision.h"
#include <tuple>
namespace cv::frame {
using namespace cv::physics;
using Id=std::uint32_t;
using domain::Cell;
enum class Material {steel,aluminum,composite};
enum class Section {light,standard,heavy};
struct Profile {double density,strength,cost;};
inline std::optional<Profile> material(Material m){
    switch(m){
        case Material::steel:return Profile{7850,1.0,1.0};
        case Material::aluminum:return Profile{2700,0.55,1.4};
        case Material::composite:return Profile{1600,0.7,2.4};
    }
    return std::nullopt;
}
struct CrossSection {double width,height;};
inline std::optional<CrossSection> section(Section s){
    switch(s){
        case Section::light:return CrossSection{0.06,0.06};
        case Section::standard:return CrossSection{0.10,0.10};
        case Section::heavy:return CrossSection{0.16,0.12};
    }
    return std::nullopt;
}
struct Port {Id part{};Cell cell{},normal{};auto operator<=>(const Port&)const=default;};
struct Node {Id id{};Cell quarter{};std::optional<Port> port{};auto operator<=>(const Node&)const=default;};
struct Beam {Id id{},a{},b{};Material material=Material::steel;Section section=Section::standard;auto operator<=>(const Beam&)const=default;};
enum class FlexKind {spring,rope,damper};
struct Flex {
    Id id{},a{},b{};
    FlexKind kind=FlexKind::spring;
    double rest=1,stiffness=800,damping=80,max_force=4000,break_force=8000;
    auto operator<=>(const Flex&)const=default;
};
inline bool valid_flex(const Flex& f){
    const auto range=[](double n,double a,double b){return std::isfinite(n)&&n>=a&&n<=b;};
    if(!range(f.rest,0.05,100)||!range(f.stiffness,0,1e7)||!range(f.damping,0,1e6)||!range(f.max_force,0.01,1e8)||!range(f.break_force,0.01,1e9)||f.max_force>f.break_force)return false;
    switch(f.kind){
        case FlexKind::spring:return f.stiffness>0;
        case FlexKind::rope:return f.stiffness==0&&f.damping==0;
        case FlexKind::damper:return f.stiffness==0&&f.damping>0;
    }
    return false;
}
struct Design {
    domain::Blueprint blocks;
    std::vector<Node> nodes;
    std::vector<Beam> beams;
    std::vector<Flex> flex;
    auto operator<=>(const Design&)const=default;
};
enum class Fault {none,blocks,limit,id,bounds,duplicate,port,reference,length,profile,overlap,disconnected,articulation,drive};
struct BeamGeometry {Id id{};MassBox shape;double length{},strength{},cost{};};
inline Vec3 position(Cell q){return {q.x*0.25,q.y*0.25,q.z*0.25};}
inline bool bounded(Cell q){return q.x>=-66&&q.x<=66&&q.y>=-2&&q.y<=66&&q.z>=-66&&q.z<=66;}
inline std::optional<BeamGeometry> geometry(const Beam& b,const Node& a,const Node& d){
    auto mat=material(b.material);auto sec=section(b.section);
    const auto p=position(a.quarter),q=position(d.quarter),delta=q-p;
    const double length=norm(delta);
    if(!mat||!sec||length<0.25||length>12)return std::nullopt;
    const auto z=delta/length;
    auto x=cross(std::abs(z.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},z);x=x/norm(x);
    auto y=cross(z,x);
    const double area=sec->width*sec->height;
    MassBox shape{(p+q)*0.5,{sec->width*0.5,sec->height*0.5,length*0.5},{x,y,z},mat->density*area*length,true};
    return BeamGeometry{b.id,shape,length,mat->strength*area,mat->cost*shape.mass};
}
struct Index {
    domain::Index blocks;
    std::map<Id,std::size_t> nodes,beams,flex;
    std::vector<BeamGeometry> geometry;
};
inline Fault inspect(const Design& d,Index& out){
    if(d.nodes.size()>128||d.beams.size()>256||d.flex.size()>128||d.blocks.parts.size()+d.beams.size()+d.flex.size()>256)return Fault::limit;
    Index i;if(domain::index(d.blocks,i.blocks)!=domain::Fault::none)return Fault::blocks;
    std::set<Cell> points;
    for(std::size_t k=0;k<d.nodes.size();++k){
        const auto& n=d.nodes[k];
        if(!n.id||n.id>100000000||!i.nodes.emplace(n.id,k).second)return Fault::id;
        if(!bounded(n.quarter))return Fault::bounds;
        if(!points.insert(n.quarter).second)return Fault::duplicate;
        if(n.port){
            const auto& p=*n.port;
            auto cell=i.blocks.occupancy.find(p.cell);
            if(cell==i.blocks.occupancy.end()||cell->second!=p.part||std::find(vehicle::axes.begin(),vehicle::axes.end(),p.normal)==vehicle::axes.end())return Fault::port;
            if(n.quarter!=Cell{p.cell.x*4+p.normal.x*2,p.cell.y*4+p.normal.y*2,p.cell.z*4+p.normal.z*2}||i.blocks.occupancy.contains(vehicle::add(p.cell,p.normal)))return Fault::port;
        }
    }
    std::set<std::pair<Id,Id>> edges;
    for(std::size_t k=0;k<d.beams.size();++k){
        const auto& b=d.beams[k];
        if(!b.id||b.id>100000000||!i.beams.emplace(b.id,k).second)return Fault::id;
        if(b.a==b.b||!i.nodes.contains(b.a)||!i.nodes.contains(b.b))return Fault::reference;
        if(!edges.insert(std::minmax(b.a,b.b)).second)return Fault::duplicate;
        if(!material(b.material)||!section(b.section))return Fault::profile;
        const auto& a=d.nodes[i.nodes.at(b.a)];const auto& z=d.nodes[i.nodes.at(b.b)];
        auto g=geometry(b,a,z);if(!g)return Fault::length;
        Box box{g->shape.center,g->shape.half,g->shape.axes};
        // Explicit face attachments may overlap their own endpoint cell by
        // at most the cross-section width; all other solid intersections fail.
        for(const auto& [cell,id]:i.blocks.occupancy){
            (void)id;
            auto hit=intersect(box,Box{{double(cell.x),double(cell.y),double(cell.z)}});
            if(!hit)continue;
            const bool endpoint=(a.port&&a.port->cell==cell)||(z.port&&z.port->cell==cell);
            if(!endpoint||hit->depth>2*std::max(box.half.x,box.half.y)+1e-7)return Fault::overlap;
        }
        for(std::size_t j=0;j<i.geometry.size();++j){
            const auto& old=d.beams[j];const auto& s=i.geometry[j].shape;
            const bool shared=b.a==old.a||b.a==old.b||b.b==old.a||b.b==old.b;
            if(shared){
                // Collinear beams extending along the same ray from a common
                // node are overlapping duplicates, not legitimate joints.
                Id common=(b.a==old.a||b.a==old.b)?b.a:b.b;
                const auto point=position(d.nodes[i.nodes.at(common)].quarter);
                auto u=g->shape.center-point,v=s.center-point;
                if(dot(u/norm(u),v/norm(v))>1-1e-8)return Fault::overlap;
                continue;
            }
            if(intersect(box,Box{s.center,s.half,s.axes}))return Fault::overlap;
        }
        i.geometry.push_back(*g);
    }
    std::set<std::tuple<Id,Id,FlexKind>> connections;
    for(std::size_t k=0;k<d.flex.size();++k){
        const auto& f=d.flex[k];
        if(!f.id||f.id>100000000||!i.flex.emplace(f.id,k).second)return Fault::id;
        if(f.a==f.b||!i.nodes.contains(f.a)||!i.nodes.contains(f.b))return Fault::reference;
        if(!valid_flex(f))return Fault::profile;
        const auto [a,b]=std::minmax(f.a,f.b);
        if(!connections.emplace(a,b,f.kind).second)return Fault::duplicate;
    }
    out=std::move(i);return Fault::none;
}
inline Fault replace(Design& target,Design candidate){
    Index i;auto err=inspect(candidate,i);if(err!=Fault::none)return err;
    if(domain::replace(candidate.blocks,candidate.blocks)!=domain::Fault::none)return Fault::blocks;
    std::sort(candidate.nodes.begin(),candidate.nodes.end(),[](auto a,auto b){return a.id<b.id;});
    for(auto& b:candidate.beams)if(b.a>b.b)std::swap(b.a,b.b);
    std::sort(candidate.beams.begin(),candidate.beams.end(),[](auto a,auto b){return a.id<b.id;});
    for(auto& f:candidate.flex)if(f.a>f.b)std::swap(f.a,f.b);
    std::sort(candidate.flex.begin(),candidate.flex.end(),[](auto a,auto b){return a.id<b.id;});
    target=std::move(candidate);return Fault::none;
}
struct Assembly {
    std::vector<MassBox> shapes;
    std::vector<BeamGeometry> beams;
    std::vector<Id> wheels;
    double mass{},beam_mass{},cost{};
    Id cab{};
};
// Compile a single rigid hybrid chassis. Articulated port graphs are a later
// stage; reject them explicitly instead of welding away their motion.
inline Fault compile(const Design& d,Assembly& out){
    Index i;auto err=inspect(d,i);if(err!=Fault::none)return err;
    const std::size_t n=d.blocks.parts.size(),total=n+d.nodes.size();
    if(!total)return Fault::disconnected;
    std::vector<std::set<std::size_t>> graph(total);
    const auto join=[&](std::size_t a,std::size_t b){graph[a].insert(b);graph[b].insert(a);};
    for(const auto& [id,row]:i.blocks.rows)for(auto other:i.blocks.neighbors.at(id)){
        const auto j=i.blocks.rows.at(other);
        const auto type=domain::edge(d.blocks.parts[row],d.blocks.parts[j]);
        if(type==domain::Edge::rigid)join(row,j);
        else if(type!=domain::Edge::wheel)return Fault::articulation;
    }
    for(const auto& b:d.beams)join(n+i.nodes.at(b.a),n+i.nodes.at(b.b));
    for(std::size_t k=0;k<d.nodes.size();++k)if(d.nodes[k].port)join(n+k,i.blocks.rows.at(d.nodes[k].port->part));
    Assembly a;unsigned cabs=0,driven=0;double power=0;
    for(std::size_t k=0;k<n;++k){
        const auto& p=d.blocks.parts[k];const auto& spec=*domain::find_spec(p.kind);
        if(p.kind=="cab"){a.cab=p.id;++cabs;}
        if(domain::is_wheel(p)){
            for(auto id:i.blocks.neighbors.at(p.id))if(!domain::is_wheel(d.blocks.parts[i.blocks.rows.at(id)]))join(k,i.blocks.rows.at(id));
            // Wheels are leaves, not structural bridges.
            if(graph[k].size()!=1)return Fault::disconnected;
            a.wheels.push_back(p.id);
        }
        if(spec.has(domain::Flag::drive))++driven;
        power+=spec.power;
        const auto cells=domain::footprint(spec,p.anchor,p.yaw);
        for(auto cell:cells){
            MassBox s;s.center={double(cell.x),double(cell.y),double(cell.z)};s.half={0.5,0.5,0.5};
            s.mass=spec.mass/double(cells.size());s.collision=!domain::is_wheel(p);
            a.mass+=s.mass;a.shapes.push_back(s);
        }
    }
    if(cabs!=1||a.wheels.size()<2||!driven||power<=0)return Fault::drive;
    std::set<std::size_t> visited{ i.blocks.rows.at(a.cab) };
    std::vector<std::size_t> queue(visited.begin(),visited.end());
    for(std::size_t k=0;k<queue.size();++k)for(auto next:graph[queue[k]])if(visited.insert(next).second)queue.push_back(next);
    if(visited.size()!=total)return Fault::disconnected;
    a.beams=i.geometry;
    for(const auto& g:i.geometry){a.shapes.push_back(g.shape);a.beam_mass+=g.shape.mass;a.mass+=g.shape.mass;a.cost+=g.cost;}
    out=std::move(a);return Fault::none;
}
inline std::optional<Body> make_body(const Design& d,Vec3 origin={}){
    Assembly a;if(compile(d,a)!=Fault::none)return std::nullopt;
    return Body::compound(a.shapes,origin);
}
} // namespace cv::frame
