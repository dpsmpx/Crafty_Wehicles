#pragma once
#include "part_settings.h"
#include <string>
#include <utility>
namespace cv::domain {
struct Part {
    std::uint32_t id{};
    std::string kind;
    Cell anchor{};
    unsigned yaw{};
    Settings settings{};
    auto operator<=>(const Part&) const = default;
};
struct Blueprint {
    std::vector<Part> parts;
    std::uint32_t next_id=1;
    auto operator<=>(const Blueprint&) const = default;
};
enum class Fault { none, limit, id, type, orientation, bounds, overlap, sequence, cab, wheel_attachment, bypass, link_limit, link_tree, actuator_direction, root_drive, trailer_drive, trailer_wheels, mechanism_wheels, settings };
struct Index {
    std::map<Cell,std::uint32_t> occupancy;
    std::map<std::uint32_t,std::size_t> rows;
    std::map<std::uint32_t,std::set<std::uint32_t>> neighbors;
};
inline Fault index(const Blueprint& b,Index& out) {
    if (b.parts.size()>vehicle::max_parts) return Fault::limit;
    Index i;
    std::uint32_t max_id=0;
    for (std::size_t n=0;n<b.parts.size();++n) {
        const auto& p=b.parts[n];
        if (!p.id || p.id>100000000 || !i.rows.emplace(p.id,n).second) return Fault::id;
        max_id=std::max(max_id,p.id);
        const auto* s=find_spec(p.kind);
        if (!s) return Fault::type;
        auto settings=p.settings;
        if(!normalize_settings(p.kind,settings))return Fault::settings;
        if (p.yaw>=bases.size()) return Fault::orientation;
        if (!vehicle::inside(p.anchor)) return Fault::bounds;
        i.neighbors.try_emplace(p.id);
        Fault footprint_error=Fault::none;
        for_each_footprint(*s,p.anchor,p.yaw,[&](Cell q){
            if(footprint_error!=Fault::none)return;
            if(!vehicle::inside(q)){footprint_error=Fault::bounds;return;}
            if(!i.occupancy.emplace(q,p.id).second)footprint_error=Fault::overlap;
        });
        if(footprint_error!=Fault::none)return footprint_error;
    }
    if (b.next_id<=max_id || b.next_id>100000001) return Fault::sequence;
    // Each face is visited once, with symmetric adjacency. The sets
    // retain the same stable ID ordering as the six-direction scan.
    constexpr std::array<Cell,3> positive{{{1,0,0},{0,1,0},{0,0,1}}};
    for(const auto& [q,id]:i.occupancy) for(auto d:positive) {
        auto n=i.occupancy.find(vehicle::add(q,d));
        if(n!=i.occupancy.end()&&n->second!=id){
            i.neighbors.at(id).insert(n->second);
            i.neighbors.at(n->second).insert(id);
        }
    }
    out=std::move(i);
    return Fault::none;
}
inline Fault replace(Blueprint& b,Blueprint candidate) {
    Index i;
    auto error=index(candidate,i);
    if(error!=Fault::none) return error;
    for(auto& p:candidate.parts)if(!normalize_settings(p.kind,p.settings))return Fault::settings;
    std::sort(candidate.parts.begin(),candidate.parts.end(),[](const Part& a,const Part& c){return a.id<c.id;});
    b=std::move(candidate);
    return Fault::none;
}
inline Fault add_part(Blueprint& b,std::string kind,Cell cell,unsigned yaw=0) {
    if(b.next_id==0 || b.next_id>100000000) return Fault::sequence;
    auto candidate=b;
    candidate.parts.push_back({candidate.next_id++,std::move(kind),cell,yaw});
    return replace(b,std::move(candidate));
}
inline bool erase_part(Blueprint& b,std::uint32_t id) {
    auto candidate=b;
    if(!std::erase_if(candidate.parts,[id](const Part& p){return p.id==id;}))return false;
    return replace(b,std::move(candidate))==Fault::none;
}
enum class Edge { rigid, wheel, hitch, servo, piston, passive_hinge, steering };
inline bool is_wheel(const Part& p){return find_spec(p.kind)->has(Flag::wheel);}
inline bool explicit_hub(const Part& p){return p.kind=="suspension_hub"||p.kind=="steering_knuckle";}
// Explicit mounts expose lateral hub ports along the wheel's supported
// X axis; standard chassis faces remain available for simple designs.
inline bool wheel_face_allowed(const Part& support,Cell d){
    // A powered pivot is the fixed half, never a wheel bearing.
    if(is_wheel(support)||support.kind=="steering_pivot")return false;
    const auto* spec=find_spec(support.kind);
    if(!spec->has(Flag::wheel_mount))return true;
    const auto& basis=bases[support.yaw];
    return std::abs(d.x)==1&&d.y==0&&d.z==0&&std::abs(vehicle::dot(basis.x,d))==1&&basis.y.y==1;
}
inline const Part* wheel_face_support(const Blueprint& b,const Index& i,const Part& p,Cell d){
    auto at=i.occupancy.find(vehicle::add(p.anchor,d));
    if(at==i.occupancy.end()||at->second==p.id)return nullptr;
    const auto& support=b.parts[i.rows.at(at->second)];
    return wheel_face_allowed(support,d)?&support:nullptr;
}
inline bool wheel_neighbor_allowed(const Blueprint& b,const Index& i,const Part& p,std::uint32_t neighbor){
    for(auto d:vehicle::axes)if(auto support=wheel_face_support(b,i,p,d);support&&support->id==neighbor)return true;
    return false;
}
template<class Eligible>
inline std::optional<Cell> wheel_support_direction_if(const Blueprint& b,const Index& i,const Part& p,Eligible eligible){
    const int inward=p.anchor.x<0?1:-1;
    const std::array<Cell,6> dirs{{{inward,0,0},{-inward,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
    for(auto d:dirs)if(auto support=wheel_face_support(b,i,p,d);support&&eligible(*support)&&explicit_hub(*support))return d;
    for(auto d:dirs)if(auto support=wheel_face_support(b,i,p,d);support&&eligible(*support)&&find_spec(support->kind)->has(Flag::wheel_mount))return d;
    for(auto d:dirs)if(auto support=wheel_face_support(b,i,p,d);support&&eligible(*support))return d;
    return std::nullopt;
}
inline std::optional<Cell> wheel_support_direction(const Blueprint& b,const Index& i,const Part& p){
    return wheel_support_direction_if(b,i,p,[](const Part&){return true;});
}
inline double mount_drop(const Part& support){
    return (support.kind=="axle_mount"||support.kind=="paired_axle")?0.15:support.kind=="suspension_mount"?0.30:0.0;
}
inline SuspensionGeometry supported_suspension_geometry(const Part& p,const Part* support){
    if(support&&explicit_hub(*support))return hub_compliance;
    auto result=suspension_geometry(*find_spec(p.kind),p.settings);
    if(support)result.rest+=mount_drop(*support);
    return result;
}
inline SuspensionGeometry mounted_suspension_geometry(const Blueprint& b,const Index& i,const Part& p){
    const auto dir=wheel_support_direction(b,i,p);
    return supported_suspension_geometry(p,dir?wheel_face_support(b,i,p,*dir):nullptr);
}
// Identify the opposite wheel on the same explicit crossmember.
inline std::optional<std::uint32_t> paired_wheel(const Blueprint& b,const Index& i,const Part& p){
    if(!is_wheel(p))return std::nullopt;
    const auto dir=wheel_support_direction(b,i,p);
    if(!dir)return std::nullopt;
    const auto* support=wheel_face_support(b,i,p,*dir);
    if(!support||support->kind!="paired_axle")return std::nullopt;
    const Cell other{2*support->anchor.x-p.anchor.x,p.anchor.y,p.anchor.z};
    const auto at=i.occupancy.find(other);
    if(at==i.occupancy.end()||at->second==p.id)return std::nullopt;
    const auto& candidate=b.parts[i.rows.at(at->second)];
    if(!is_wheel(candidate))return std::nullopt;
    const auto opposite=wheel_support_direction(b,i,candidate);
    if(!opposite||wheel_face_support(b,i,candidate,*opposite)!=support)return std::nullopt;
    return candidate.id;
}
inline bool passive_part(const Part& p){return p.kind=="suspension_hinge"||p.kind=="suspension_carrier";}
inline bool steering_part(const Part& p){return p.kind=="steering_pivot"||p.kind=="steering_knuckle";}
inline bool authored_joint_part(const Part& p){return passive_part(p)||steering_part(p);}
inline bool authored_joint_base(const Part& p){return p.kind=="suspension_hinge"||p.kind=="steering_pivot";}
inline bool authored_joint_edge(Edge e){return e==Edge::passive_hinge||e==Edge::steering;}
inline bool actuator_base(const Part& p){return !find_spec(p.kind)->actuator.empty();}
inline Edge edge(const Part& a,const Part& b) {
    if(is_wheel(a)||is_wheel(b)) return Edge::wheel;
    const auto opposing=vehicle::add(a.anchor,bases[a.yaw].z)==b.anchor && vehicle::add(b.anchor,bases[b.yaw].z)==a.anchor;
    if(!opposing) return Edge::rigid;
    if((a.kind=="suspension_hinge"&&b.kind=="suspension_carrier")||
       (b.kind=="suspension_hinge"&&a.kind=="suspension_carrier"))return Edge::passive_hinge;
    if(((a.kind=="steering_pivot"&&b.kind=="steering_knuckle")||
        (b.kind=="steering_pivot"&&a.kind=="steering_knuckle"))&&bases[a.yaw].y.y==1&&bases[b.yaw].y.y==1)return Edge::steering;
    if((a.kind=="coupler"&&b.kind=="trailer_hitch")||(b.kind=="coupler"&&a.kind=="trailer_hitch")) return Edge::hitch;
    if((actuator_base(a)&&b.kind=="actuator_head")||(actuator_base(b)&&a.kind=="actuator_head")) {
        const auto type=find_spec(actuator_base(a)?a.kind:b.kind)->actuator;
        return type=="servo"?Edge::servo:Edge::piston;
    }
    return Edge::rigid;
}
// Match only the designated opposite face, independent of input order.
inline bool valid_authored_pairs(const Blueprint& b,const Index& i){
    for(const auto& part:b.parts){
        if(!authored_joint_part(part))continue;
        unsigned mates=0;
        for(auto q:i.neighbors.at(part.id))
            if(authored_joint_edge(edge(part,b.parts[i.rows.at(q)])))++mates;
        if(mates!=1)return false;
    }
    return true;
}
struct Cluster {
    std::vector<std::uint32_t> parts,wheels;
    vehicle::MassProperties properties;
    std::vector<vehicle::CellShape> shapes;
    double power{};
    unsigned driven{};
};
struct Link { std::size_t a,b; std::uint32_t part_a,part_b; Edge type; Vec3 pivot; Rotation basis; };
struct Plan {
    std::vector<Cluster> clusters;
    std::vector<Link> links;
    std::map<std::uint32_t,std::size_t> owner;
    std::size_t root{};
};
// A physical knuckle steers exactly one laterally mounted wheel. A
// local driven wheel needs a real motor in that same rigid group.
inline bool valid_steering_groups(const Blueprint& b,const Index& i,const Plan& p){
    std::set<std::size_t> children;
    for(const auto& l:p.links)if(l.type==Edge::steering){
        if(l.b==p.root||!children.insert(l.b).second)return false;
        const auto& g=p.clusters.at(l.b);
        if(g.wheels.size()!=1||((g.power>0)!=(g.driven>0)))return false;
        const auto& wheel=b.parts[i.rows.at(g.wheels.front())];
        const auto dir=wheel_support_direction(b,i,wheel);
        if(!dir||wheel_face_support(b,i,wheel,*dir)->id!=l.part_b)return false;
    }
    return true;
}
inline Fault plan(const Blueprint& b,Plan& out) {
    Index i;
    const auto err=index(b,i);
    if(err!=Fault::none)return err;
    Plan p;
    const auto get=[&](std::uint32_t id)->const Part& {return b.parts[i.rows.at(id)];};
    unsigned cabs=0;
    for(const auto& [id,row]:i.rows) {
        (void)row;
        if(get(id).kind=="cab") ++cabs;
        if(is_wheel(get(id))||p.owner.contains(id))continue;
        const auto n=p.clusters.size();
        p.clusters.emplace_back();
        p.owner.emplace(id,n);
        auto& members=p.clusters.back().parts;
        members.push_back(id);
        for(std::size_t j=0;j<members.size();++j) {
            const auto v=members[j];
            if(get(v).kind=="cab")p.root=n;
            for(auto q:i.neighbors.at(v))
                if(!p.owner.contains(q)&&edge(get(v),get(q))==Edge::rigid) {
                    p.owner.emplace(q,n); members.push_back(q);
                }
        }
        std::sort(members.begin(),members.end());
    }
    if(cabs!=1)return Fault::cab;
    for(const auto& [id,row]:i.rows) {
        (void)row;
        if(!is_wheel(get(id)))continue;
        std::optional<std::size_t> candidate;
        // A wheel may touch multiple parts of one rigid cluster, but not
        // multiple clusters. Only the single owner value is needed.
        for(auto q:i.neighbors.at(id))if(wheel_neighbor_allowed(b,i,get(id),q)){
            const auto owner=p.owner.at(q);
            if(candidate&&*candidate!=owner)return Fault::wheel_attachment;
            candidate=owner;
        }
        if(!candidate)return Fault::wheel_attachment;
        const auto n=*candidate;
        p.owner.emplace(id,n);
        p.clusters[n].parts.push_back(id);
        p.clusters[n].wheels.push_back(id);
    }
    // Incomplete designs can be saved but cannot silently weld a joint.
    if(!valid_authored_pairs(b,i))return Fault::actuator_direction;
    unsigned hitches=0;
    for(const auto& [id,row]:i.rows) {
        (void)row;
        const auto& a=get(id);
        if(a.kind!="coupler"&&!authored_joint_base(a)&&!actuator_base(a))continue;
        for(auto q:i.neighbors.at(id)) {
            const auto& d=get(q);
            const auto type=edge(a,d);
            if(type!=Edge::hitch&&type!=Edge::servo&&type!=Edge::piston&&!authored_joint_edge(type))continue;
            const auto g=p.owner.at(id),h=p.owner.at(q);
            if(g==h)return Fault::bypass;
            if(type==Edge::hitch)++hitches;
            p.links.push_back({g,h,id,q,type,{(a.anchor.x+d.anchor.x)*0.5,(a.anchor.y+d.anchor.y)*0.5,(a.anchor.z+d.anchor.z)*0.5},bases[a.yaw]});
        }
    }
    if(p.clusters.size()>9||hitches>4)return Fault::link_limit;
    if(p.links.size()+1!=p.clusters.size())return Fault::link_tree;
    std::vector<std::size_t> visited{p.root};
    std::map<std::size_t,Edge> incoming;
    for(std::size_t n=0;n<visited.size();++n)for(const auto& link:p.links) {
        const auto v=visited[n];
        if(link.a!=v&&link.b!=v)continue;
        auto next=link.a==v?link.b:link.a;
        if(std::find(visited.begin(),visited.end(),next)!=visited.end())continue;
        if(link.type!=Edge::hitch&&link.a!=v)return Fault::actuator_direction;
        incoming.emplace(next,link.type); visited.push_back(next);
    }
    if(visited.size()!=p.clusters.size())return Fault::link_tree;
    for(std::size_t n=0;n<p.clusters.size();++n) {
        auto& g=p.clusters[n];
        std::sort(g.parts.begin(),g.parts.end());
        std::size_t shape_count=0;
        for(auto id:g.parts)shape_count+=footprint_count(*find_spec(get(id).kind));
        g.shapes.reserve(shape_count);
        for(auto id:g.parts) {
            const auto& part=get(id);
            const auto& s=*find_spec(part.kind);
            g.power+=s.power;
            if(s.has(Flag::drive))++g.driven;
            const double mass=s.mass/static_cast<double>(footprint_count(s));
            for_each_footprint(s,part.anchor,part.yaw,[&](Cell q){
                g.shapes.push_back({id,q,mass});
                g.properties.mass+=mass;
                g.properties.center.x+=mass*q.x;
                g.properties.center.y+=mass*q.y;
                g.properties.center.z+=mass*q.z;
            });
        }
        auto& m=g.properties;
        m.center.x/=m.mass; m.center.y/=m.mass; m.center.z/=m.mass;
        for(const auto& s:g.shapes) {
            const double x=s.cell.x-m.center.x,y=s.cell.y-m.center.y,z=s.cell.z-m.center.z;
            m.inertia[0]+=s.mass*(1.0/6+y*y+z*z);
            m.inertia[1]+=s.mass*(1.0/6+x*x+z*z);
            m.inertia[2]+=s.mass*(1.0/6+x*x+y*y);
            m.inertia[3]-=s.mass*x*y; m.inertia[4]-=s.mass*x*z; m.inertia[5]-=s.mass*y*z;
        }
        if(n==p.root) {
            if(g.power<=0||g.driven==0||g.wheels.size()<2)return Fault::root_drive;
        } else {
            if(incoming.at(n)==Edge::hitch&&g.wheels.size()<2)return Fault::trailer_wheels;
            const auto type=incoming.at(n);
            if(type!=Edge::hitch&&!authored_joint_edge(type)&&!g.wheels.empty())return Fault::mechanism_wheels;
            if(authored_joint_edge(type)){
                if((g.power>0)!=(g.driven>0))return Fault::trailer_drive;
            }else if(g.power>0||g.driven>0)return Fault::trailer_drive;
        }
    }
    if(!valid_steering_groups(b,i,p))return Fault::mechanism_wheels;
    out=std::move(p);
    return Fault::none;
}
} // namespace cv::domain
