#pragma once
#include "rigid_body.h"
#include "physics_ids.h"
namespace cv::physics {
using Bond=std::pair<PartId,PartId>;
inline Bond bond(PartId a,PartId b){return std::minmax(a,b);}
struct Fragment {
    domain::Cluster cluster;
    Body body;
};
// Rebuild mass from surviving cells. Wheel cells retain mass, but when
// detached are ordinary solid debris, not powered suspension contacts.
inline void recalculate(domain::Cluster& c){
    c.properties={};auto& m=c.properties;
    for(const auto& s:c.shapes){
        m.mass+=s.mass;
        m.center=m.center+Vec3{double(s.cell.x),double(s.cell.y),double(s.cell.z)}*s.mass;
    }
    m.center=m.center/m.mass;
    for(const auto& s:c.shapes){
        const auto d=Vec3{double(s.cell.x),double(s.cell.y),double(s.cell.z)}-m.center;
        m.inertia[0]+=s.mass*(1.0/6+d.y*d.y+d.z*d.z);
        m.inertia[1]+=s.mass*(1.0/6+d.x*d.x+d.z*d.z);
        m.inertia[2]+=s.mass*(1.0/6+d.x*d.x+d.y*d.y);
        m.inertia[3]-=s.mass*d.x*d.y;m.inertia[4]-=s.mass*d.x*d.z;m.inertia[5]-=s.mass*d.y*d.z;
    }
}
// A bounded fracture planner. Input cluster is an original rigid assembly,
// not an entire articulated vehicle. Destroyed parts leave the live graph;
// their intact cell geometry is emitted as individual debris bodies.
// Broken rigid bonds persist in the caller's damage state.
inline std::optional<std::vector<Fragment>> fracture(
    const domain::Blueprint& design,const domain::Cluster& source,const Body& current,
    const std::set<PartId>& destroyed,const std::set<Bond>& broken,std::size_t limit=64,bool wheel_contacts=false){
    if(!limit||limit>64||source.parts.empty()||source.parts.size()>vehicle::max_parts)return std::nullopt;
    domain::Index index;
    if(domain::index(design,index)!=domain::Fault::none)return std::nullopt;
    std::set<PartId> members(source.parts.begin(),source.parts.end());
    if(members.size()!=source.parts.size())return std::nullopt;
    for(auto id:members)if(!index.rows.contains(id))return std::nullopt;
    for(auto id:destroyed)if(!members.contains(id))return std::nullopt;
    const auto get=[&](PartId id)->const domain::Part&{return design.parts[index.rows.at(id)];};
    // Borrow original cells rather than copying all geometry into a
    // second set of per-part vectors. Preserve source order within a part.
    std::map<PartId,std::vector<std::size_t>> shapes;
    for(std::size_t k=0;k<source.shapes.size();++k){
        const auto& s=source.shapes[k];
        if(!members.contains(s.part)||!vehicle::inside(s.cell)||!std::isfinite(s.mass)||s.mass<=0)return std::nullopt;
        shapes[s.part].push_back(k);
    }
    for(auto id:members)if(!shapes.contains(id))return std::nullopt;
    std::vector<std::vector<PartId>> groups;
    std::set<PartId> visited;
    // Rigid solids form components; wheels cannot bridge separate solids.
    for(auto id:members){
        if(destroyed.contains(id)||domain::is_wheel(get(id))||!visited.insert(id).second)continue;
        std::vector<PartId> q{id};
        for(std::size_t i=0;i<q.size();++i)for(auto n:index.neighbors.at(q[i])){
            if(!members.contains(n)||destroyed.contains(n)||domain::is_wheel(get(n))||broken.contains(bond(q[i],n)))continue;
            if(domain::edge(get(q[i]),get(n))==domain::Edge::rigid&&visited.insert(n).second)q.push_back(n);
        }
        groups.push_back(std::move(q));
    }
    std::map<PartId,std::size_t> owners;
    for(std::size_t i=0;i<groups.size();++i)for(auto id:groups[i])owners.emplace(id,i);
    for(auto id:members)if(!visited.contains(id)){
        std::optional<std::size_t> owner;
        bool ambiguous=false;
        if(!destroyed.contains(id)&&domain::is_wheel(get(id))){
            for(auto n:index.neighbors.at(id)){
                auto i=owners.find(n);
                if(i!=owners.end()&&!broken.contains(bond(id,n))&&domain::wheel_neighbor_allowed(design,index,get(id),n)){
                    if(owner&&*owner!=i->second){ambiguous=true;break;}
                    owner=i->second;
                }
            }
        }
        if(owner&&!ambiguous)groups[*owner].push_back(id);
        else groups.push_back({id});
    }
    if(groups.size()>limit)return std::nullopt;
    std::vector<Fragment> result;result.reserve(groups.size());
    const auto rotation=current.pose().rotation;
    const auto omega=current.angular_velocity();
    const auto local_omega=rotate(conjugate(rotation),omega);
    for(auto& ids:groups){
        std::sort(ids.begin(),ids.end());
        domain::Cluster g;
        std::size_t cell_count=0;
        for(auto id:ids)cell_count+=shapes.at(id).size();
        g.shapes.reserve(cell_count);
        const bool solid=std::any_of(ids.begin(),ids.end(),[&](auto id){return !destroyed.contains(id)&&!domain::is_wheel(get(id));});
        for(auto id:ids){
            const auto& s=*domain::find_spec(get(id).kind);
            if(!destroyed.contains(id)){
                g.power+=s.power;
                if(s.has(domain::Flag::drive))++g.driven;
                if(s.has(domain::Flag::wheel)&&solid)g.wheels.push_back(id);
            }
            for(auto k:shapes.at(id))g.shapes.push_back(source.shapes[k]);
        }
        g.parts=std::move(ids);
        recalculate(g);
        auto body=Body::create(g,{},wheel_contacts);
        if(!body)return std::nullopt;
        const auto center=current.world_point(g.properties.center);
        const auto& i=g.properties.inertia;
        Tensor inertia{i[0],i[1],i[2],i[3],i[4],i[5]};
        const auto angular=rotate(rotation,inertia.apply(local_omega));
        const auto velocity=current.velocity()+cross(omega,center-current.pose().center);
        if(!body->reset({center,rotation},velocity,angular))return std::nullopt;
        result.push_back({std::move(g),std::move(*body)});
    }
    return result;
}
// Independent health bookkeeping; the original blueprint is immutable.
// A failed fracture request must not be committed to the world.
class Damage {
    struct Health {double hp,maximum;};
    std::map<PartId,Health> health_;
    std::set<PartId> destroyed_;
    std::set<Bond> broken_;
public:
    static std::optional<Damage> create(const domain::Blueprint& b){
        domain::Index index;if(domain::index(b,index)!=domain::Fault::none)return std::nullopt;
        Damage d;
        for(const auto& p:b.parts){
            double hp=domain::find_spec(p.kind)->durability;
            d.health_.emplace(p.id,Health{hp,hp});
        }
        return d;
    }
    bool hit(PartId id,double damage){
        auto it=health_.find(id);
        if(it==health_.end()||!std::isfinite(damage)||damage<=0||it->second.hp==0)return false;
        it->second.hp=std::max(0.0,it->second.hp-damage);
        if(it->second.hp==0)destroyed_.insert(id);
        return true;
    }
    // Exact durability deficit, shared by service quotes and repair debit.
    double repairable(PartId id)const{
        const auto it=health_.find(id);
        if(it==health_.end()||it->second.hp==0)return 0;
        return std::max(0.0,it->second.maximum-it->second.hp);
    }
    double repair(PartId id,double amount){
        auto it=health_.find(id);
        if(it==health_.end()||it->second.hp==0||!std::isfinite(amount)||amount<=0)return 0;
        const double restored=std::min(amount,std::max(0.0,it->second.maximum-it->second.hp));
        it->second.hp+=restored;return restored;
    }
    bool break_bond(PartId a,PartId b){
        return a!=b&&health_.contains(a)&&health_.contains(b)&&broken_.insert(bond(a,b)).second;
    }
    double health(PartId id)const{auto it=health_.find(id);return it==health_.end()?0:it->second.hp/it->second.maximum;}
    const std::set<PartId>& destroyed()const{return destroyed_;}
    const std::set<Bond>& broken()const{return broken_;}
};
} // namespace cv::physics
