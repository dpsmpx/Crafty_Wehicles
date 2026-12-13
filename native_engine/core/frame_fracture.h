#pragma once
#include "frame_domain.h"
#include "fracture.h"
namespace cv::frame {
struct FrameDamage {
    std::set<Id> beams,nodes;
};
struct Piece {
    domain::Cluster cluster;
    std::vector<Id> beams;
    Body body;
};
// Node and beam ID spaces are separate from legacy part IDs. Nodes have
// zero mass, and destroyed beams retain their complete oriented geometry.
inline std::optional<std::vector<Piece>> split(
    const Design& design,const std::vector<Id>& part_ids,const std::vector<Id>& beam_ids,
    const Body& current,const physics::Damage& damage,const FrameDamage& broken,
    std::size_t limit=64){
    if(!limit||limit>64)return std::nullopt;
    Index index;if(inspect(design,index)!=Fault::none)return std::nullopt;
    using Key=std::pair<unsigned,Id>;
    constexpr unsigned part=0,beam=1,node=2;
    std::map<Key,std::set<Key>> graph;
    std::set<Id> parts(part_ids.begin(),part_ids.end()),beams(beam_ids.begin(),beam_ids.end());
    if(parts.size()!=part_ids.size()||beams.size()!=beam_ids.size())return std::nullopt;
    for(auto id:parts)if(!index.blocks.rows.contains(id))return std::nullopt;else graph[{part,id}];
    for(auto id:beams)if(!index.beams.contains(id))return std::nullopt;else graph[{beam,id}];
    const auto get=[&](Id id)->const domain::Part&{return design.blocks.parts[index.blocks.rows.at(id)];};
    const auto alive=[&](Id id){return !damage.destroyed().contains(id);};
    const auto join=[&](Key a,Key b){graph[a].insert(b);graph[b].insert(a);};
    for(auto id:parts)if(alive(id)&&!domain::is_wheel(get(id)))
        for(auto other:index.blocks.neighbors.at(id))
            if(id<other&&parts.contains(other)&&alive(other)&&!damage.broken().contains(physics::bond(id,other))&&domain::edge(get(id),get(other))==domain::Edge::rigid)join({part,id},{part,other});
    for(auto id:beams)if(!broken.beams.contains(id)){
        const auto& b=design.beams[index.beams.at(id)];
        for(auto n:{b.a,b.b})if(!broken.nodes.contains(n))join({beam,id},{node,n});
    }
    for(const auto& n:design.nodes)if(n.port&&!broken.nodes.contains(n.id)&&parts.contains(n.port->part)&&alive(n.port->part)&&!domain::is_wheel(get(n.port->part)))
        join({node,n.id},{part,n.port->part});
    // Wheels are leaves. Do not reconnect rigid components through wheels.
    std::set<Id> supported;
    for(auto id:parts)if(alive(id)&&domain::is_wheel(get(id))){
        std::set<Key> candidates;
        for(auto other:index.blocks.neighbors.at(id))
            if(parts.contains(other)&&alive(other)&&!damage.broken().contains(physics::bond(id,other))&&domain::wheel_neighbor_allowed(design.blocks,index.blocks,get(id),other))candidates.insert({part,other});
        for(const auto& n:design.nodes)
            if(n.port&&n.port->part==id&&!broken.nodes.contains(n.id)){
                auto i=graph.find({node,n.id});
                if(i!=graph.end()&&!i->second.empty())candidates.insert(i->first);
            }
        if(candidates.size()==1){join({part,id},*candidates.begin());supported.insert(id);}
    }
    std::set<Key> visited;
    std::vector<Piece> result;
    const auto q=current.pose().rotation;
    const auto omega=current.angular_velocity();
    const auto local_omega=rotate(conjugate(q),omega);
    for(const auto& [key,neighbors]:graph){
        (void)neighbors;
        if(!visited.insert(key).second)continue;
        std::vector<Key> queue{key};
        for(std::size_t i=0;i<queue.size();++i)
            for(auto next:graph.at(queue[i]))if(visited.insert(next).second)queue.push_back(next);
        std::sort(queue.begin(),queue.end());
        domain::Cluster g;
        std::vector<Id> group_beams;
        std::vector<MassBox> shapes;
        for(auto [kind,id]:queue){
            if(kind==node)continue;
            if(kind==beam){
                group_beams.push_back(id);
                shapes.push_back(index.geometry[index.beams.at(id)].shape);
                continue;
            }
            const auto& p=get(id);const auto& spec=*domain::find_spec(p.kind);
            g.parts.push_back(id);
            if(alive(id)){
                g.power+=spec.power;
                if(spec.has(domain::Flag::drive))++g.driven;
                if(supported.contains(id))g.wheels.push_back(id);
            }
            const auto mass=spec.mass/double(domain::footprint_count(spec));
            const bool collision=!supported.contains(id);
            domain::for_each_footprint(spec,p.anchor,p.yaw,[&](auto cell){
                MassBox s;s.center={double(cell.x),double(cell.y),double(cell.z)};s.half={0.5,0.5,0.5};
                s.mass=mass;s.collision=collision;
                shapes.push_back(s);
            });
        }
        if(shapes.empty())continue; // isolated massless nodes
        if(result.size()>=limit)return std::nullopt;
        Tensor inertia;
        auto body=Body::compound(shapes,{},&inertia);
        if(!body)return std::nullopt;
        const auto center=body->pose().center;
        const auto world=current.world_point(center);
        const auto angular=rotate(q,inertia.apply(local_omega));
        g.properties.mass=1/body->inverse_mass();g.properties.center=center;
        g.properties.inertia={inertia.xx,inertia.yy,inertia.zz,inertia.xy,inertia.xz,inertia.yz};
        const auto velocity=current.velocity()+cross(omega,world-current.pose().center);
        if(!body->reset({world,q},velocity,angular))return std::nullopt;
        result.push_back({std::move(g),std::move(group_beams),std::move(*body)});
    }
    if(result.empty())return std::nullopt;
    return result;
}
} // namespace cv::frame
