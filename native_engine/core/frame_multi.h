#pragma once
#include "frame_domain.h"
namespace cv::frame {
// Flexible links connect separate mass-bearing rigid components; they never
// participate in rigid union. All groups must be reachable from the cab.
struct MultiAssembly {
    domain::Plan plan;
    std::vector<std::vector<MassBox>> shapes;
    std::map<Id,std::size_t> beams,nodes;
    std::vector<BeamGeometry> geometry;
};
// Pure block designs retain the legacy articulation and drive rules.
inline bool uses_multi(const Design& d){
    return !d.flex.empty()||((!d.nodes.empty()||!d.beams.empty())&&
        std::any_of(d.blocks.parts.begin(),d.blocks.parts.end(),domain::joint_pair_part));
}
inline Fault compile_multi(const Design& d,MultiAssembly& output){
    Index ix;auto error=inspect(d,ix);if(error!=Fault::none)return error;
    if(!uses_multi(d))return Fault::reference;
    if(!domain::valid_joint_pairs(d.blocks,ix.blocks))return Fault::articulation;
    using Key=std::pair<unsigned,Id>;
    constexpr unsigned part=0,node=1;
    std::map<Key,std::set<Key>> graph;
    auto join=[&](Key a,Key b){graph[a].insert(b);graph[b].insert(a);};
    auto get=[&](Id id)->const domain::Part&{return d.blocks.parts[ix.blocks.rows.at(id)];};
    for(const auto& p:d.blocks.parts){
        graph[{part,p.id}];
        for(auto id:ix.blocks.neighbors.at(p.id)){
            auto edge=domain::edge(p,get(id));
            if(edge==domain::Edge::rigid)join({part,p.id},{part,id});
            else if(edge!=domain::Edge::wheel&&!domain::authored_joint(edge))return Fault::articulation;
        }
    }
    for(const auto& n:d.nodes){
        graph[{node,n.id}];
        if(n.port)join({node,n.id},{part,n.port->part});
    }
    for(const auto& b:d.beams)join({node,b.a},{node,b.b});
    for(const auto& p:d.blocks.parts)if(domain::is_wheel(p)){
        for(auto id:ix.blocks.neighbors.at(p.id))if(domain::wheel_neighbor_allowed(d.blocks,ix.blocks,p,id))join({part,p.id},{part,id});
        if(graph.at({part,p.id}).size()!=1)return Fault::disconnected;
    }
    MultiAssembly result;
    std::map<Key,std::size_t> groups;
    for(const auto& [key,neighbors]:graph){
        (void)neighbors;
        if(groups.contains(key))continue;
        if(result.plan.clusters.size()>=60)return Fault::limit; // reserve four demo map bodies
        const auto group=result.plan.clusters.size();
        result.plan.clusters.emplace_back();result.shapes.emplace_back();
        std::vector<Key> queue{key};groups.emplace(key,group);
        for(std::size_t k=0;k<queue.size();++k)for(auto next:graph.at(queue[k]))
            if(groups.emplace(next,group).second)queue.push_back(next);
    }
    unsigned cabs=0;
    for(const auto& p:d.blocks.parts){
        auto group=groups.at({part,p.id});
        auto& g=result.plan.clusters[group];
        const auto& spec=*domain::find_spec(p.kind);
        result.plan.owner.emplace(p.id,group);g.parts.push_back(p.id);
        if(p.kind=="cab"){++cabs;result.plan.root=group;}
        if(domain::is_wheel(p))g.wheels.push_back(p.id);
        g.power+=spec.power;if(spec.has(domain::Flag::drive))++g.driven;
        const auto cells=domain::footprint(spec,p.anchor,p.yaw);
        for(auto cell:cells){
            MassBox s;s.center={double(cell.x),double(cell.y),double(cell.z)};s.half={0.5,0.5,0.5};
            s.mass=spec.mass/double(cells.size());s.collision=!domain::is_wheel(p);
            result.shapes[group].push_back(s);g.properties.mass+=s.mass;
        }
    }
    if(cabs!=1)return Fault::drive;
    for(const auto& n:d.nodes)result.nodes.emplace(n.id,groups.at({node,n.id}));
    for(const auto& b:d.beams){
        auto group=result.nodes.at(b.a);
        result.beams.emplace(b.id,group);
        const auto& geo=ix.geometry.at(ix.beams.at(b.id));
        result.shapes[group].push_back(geo.shape);
        result.plan.clusters[group].properties.mass+=geo.shape.mass;
    }
    const auto root=result.plan.root;
    bool powered=false;
    for(std::size_t i=0;i<result.shapes.size();++i){
        const auto& g=result.plan.clusters[i];
        const auto& shapes=result.shapes[i];
        if(shapes.empty()||std::none_of(shapes.begin(),shapes.end(),[](const auto& s){return s.collision;}))return Fault::disconnected;
        if(i==root&&g.wheels.size()<2)return Fault::drive;
        if(g.power>0&&g.driven>0)powered=true;
    }
    if(!powered)return Fault::drive;
    std::vector<std::set<std::size_t>> links(result.shapes.size());
    // Passive hinges are real non-rigid connections. Reject a welded
    // bypass or a cycle of hard constraints; flexible links may close loops.
    std::vector<std::size_t> parents(result.shapes.size());
    for(std::size_t k=0;k<parents.size();++k)parents[k]=k;
    const auto representative=[&](std::size_t k){while(parents[k]!=k)k=parents[k];return k;};
    for(const auto& [id,row]:ix.blocks.rows){
        const auto& a=d.blocks.parts[row];
        if(!domain::joint_pair_base(a))continue;
        for(auto other:ix.blocks.neighbors.at(id)){
            const auto& b=get(other);
            const auto type=domain::edge(a,b);
            if(!domain::authored_joint(type))continue;
            const auto ga=result.plan.owner.at(id),gb=result.plan.owner.at(other);
            const auto ra=representative(ga),rb=representative(gb);
            if(ra==rb)return Fault::articulation;
            parents[rb]=ra;
            if(type==domain::Edge::steering_hinge){
                const auto& child=result.plan.clusters[gb];
                if(child.wheels.empty()||((child.power>0)!=(child.driven>0)))return Fault::drive;
            }
            result.plan.links.push_back({ga,gb,id,other,type,
                {(a.anchor.x+b.anchor.x)*0.5,(a.anchor.y+b.anchor.y)*0.5,(a.anchor.z+b.anchor.z)*0.5},domain::bases[a.yaw]});
            links[ga].insert(gb);links[gb].insert(ga);
        }
    }
    for(const auto& f:d.flex){
        auto a=result.nodes.at(f.a),b=result.nodes.at(f.b);
        if(a==b)return Fault::articulation; // never silently ignore a redundant compliant link
        links[a].insert(b);links[b].insert(a);
    }
    std::set<std::size_t> visited{root};std::vector<std::size_t> queue{root};
    for(std::size_t i=0;i<queue.size();++i)for(auto n:links[queue[i]])if(visited.insert(n).second)queue.push_back(n);
    if(visited.size()!=result.shapes.size())return Fault::disconnected;
    result.geometry=std::move(ix.geometry);output=std::move(result);return Fault::none;
}
}
