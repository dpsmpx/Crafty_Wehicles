#pragma once
#include "rigid_body.h"
namespace cv::physics {
using PartId=std::uint32_t;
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
    std::map<PartId,std::vector<vehicle::CellShape>> shapes;
    for(const auto& s:source.shapes){
        if(!members.contains(s.part)||!vehicle::inside(s.cell)||!std::isfinite(s.mass)||s.mass<=0)return std::nullopt;
        shapes[s.part].push_back(s);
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
        std::set<std::size_t> candidates;
        if(!destroyed.contains(id)&&domain::is_wheel(get(id))){
            for(auto n:index.neighbors.at(id)){
                auto i=owners.find(n);
                if(i!=owners.end()&&!broken.contains(bond(id,n))&&domain::wheel_neighbor_allowed(design,index,get(id),n))candidates.insert(i->second);
            }
        }
        if(candidates.size()==1)groups[*candidates.begin()].push_back(id);
        else groups.push_back({id});
    }
    if(groups.size()>limit)return std::nullopt;
    std::vector<Fragment> result;result.reserve(groups.size());
    const auto rotation=current.pose().rotation;
    const auto omega=current.angular_velocity();
    for(auto& ids:groups){
        std::sort(ids.begin(),ids.end());
        domain::Cluster g;g.parts=ids;
        const bool solid=std::any_of(ids.begin(),ids.end(),[&](auto id){return !destroyed.contains(id)&&!domain::is_wheel(get(id));});
        for(auto id:ids){
            const auto& s=*domain::find_spec(get(id).kind);
            if(!destroyed.contains(id)){
                g.power+=s.power;
                if(s.has(domain::Flag::drive))++g.driven;
                if(s.has(domain::Flag::wheel)&&solid)g.wheels.push_back(id);
            }
            const auto& cells=shapes.at(id);
            g.shapes.insert(g.shapes.end(),cells.begin(),cells.end());
        }
        recalculate(g);
        auto body=Body::create(g,{},wheel_contacts);
        if(!body)return std::nullopt;
        const auto center=current.world_point(g.properties.center);
        const auto& i=g.properties.inertia;
        Tensor inertia{i[0],i[1],i[2],i[3],i[4],i[5]};
        const auto angular=rotate(rotation,inertia.apply(rotate(conjugate(rotation),omega)));
        if(!body->reset({center,rotation},current.point_velocity(center),angular))return std::nullopt;
        result.push_back({std::move(g),std::move(*body)});
    }
    return result;
}
// Independent health bookkeeping; the original blueprint is immutable.
// A failed fracture request must not be committed to the world.
class Damage {
    std::map<PartId,double> hp_,maximum_;
    std::set<PartId> destroyed_;
    std::set<Bond> broken_;
public:
    static std::optional<Damage> create(const domain::Blueprint& b){
        domain::Index index;if(domain::index(b,index)!=domain::Fault::none)return std::nullopt;
        Damage d;
        for(const auto& p:b.parts){
            double hp=domain::find_spec(p.kind)->durability;
            d.hp_[p.id]=d.maximum_[p.id]=hp;
        }
        return d;
    }
    bool hit(PartId id,double damage){
        auto it=hp_.find(id);
        if(it==hp_.end()||!std::isfinite(damage)||damage<=0||destroyed_.contains(id))return false;
        it->second=std::max(0.0,it->second-damage);
        if(it->second==0)destroyed_.insert(id);
        return true;
    }
    // Exact durability deficit, shared by service quotes and repair debit.
    double repairable(PartId id)const{
        const auto it=hp_.find(id);
        if(it==hp_.end()||destroyed_.contains(id))return 0;
        return std::max(0.0,maximum_.at(id)-it->second);
    }
    double repair(PartId id,double amount){
        auto it=hp_.find(id);
        if(it==hp_.end()||destroyed_.contains(id)||!std::isfinite(amount)||amount<=0)return 0;
        const double restored=std::min(amount,repairable(id));
        it->second+=restored;return restored;
    }
    bool break_bond(PartId a,PartId b){
        return a!=b&&hp_.contains(a)&&hp_.contains(b)&&broken_.insert(bond(a,b)).second;
    }
    double health(PartId id)const{auto it=hp_.find(id);return it==hp_.end()?0:it->second/maximum_.at(id);}
    const std::set<PartId>& destroyed()const{return destroyed_;}
    const std::set<Bond>& broken()const{return broken_;}
};
} // namespace cv::physics
