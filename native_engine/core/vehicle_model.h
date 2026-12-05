#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace cv::vehicle {
struct Cell {
    int x{}, y{}, z{};
    auto operator<=>(const Cell&) const = default;
};
struct Vec3 { double x{}, y{}, z{}; };
struct Rotation {
    Cell x, y, z;
    auto operator<=>(const Rotation&) const = default;
};
constexpr Cell cross(Cell a, Cell b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
constexpr int dot(Cell a, Cell b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
constexpr std::array<Cell,6> axes{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
constexpr auto rotations() {
    std::array<Rotation,24> out{};
    std::size_t n=0;
    for (auto x:axes) for (auto y:axes)
        if (dot(x,y)==0) out[n++]={x,y,cross(x,y)};
    return out;
}
inline constexpr auto orientations=rotations(); // 0 is identity; native format only
constexpr Cell transform(Rotation r,Cell p) {
    return {r.x.x*p.x+r.y.x*p.y+r.z.x*p.z,r.x.y*p.x+r.y.y*p.y+r.z.y*p.z,r.x.z*p.x+r.y.z*p.y+r.z.z*p.z};
}
constexpr Cell add(Cell a,Cell b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
constexpr bool inside(Cell p) { return p.x>=-16 && p.x<=16 && p.y>=0 && p.y<=16 && p.z>=-16 && p.z<=16; }

enum class Kind : std::uint8_t { block, cab, motor, wheel, beam };
struct Definition { Kind kind; double mass; std::array<Cell,2> offsets; std::size_t count; };
// Prototype catalog; deliberately not the legacy JSON IDs or legacy balance.
inline constexpr std::array<Definition,5> catalog{{
    {Kind::block,40,{{{0,0,0},{0,0,0}}},1},
    {Kind::cab,80,{{{0,0,0},{0,0,0}}},1},
    {Kind::motor,60,{{{0,0,0},{0,0,0}}},1},
    {Kind::wheel,25,{{{0,0,0},{0,0,0}}},1},
    {Kind::beam,70,{{{0,0,0},{1,0,0}}},2}
}};
inline const Definition* definition(Kind k) {
    auto i=static_cast<std::size_t>(k);
    return i<catalog.size()? &catalog[i]:nullptr;
}
struct Part {
    std::uint32_t id{};
    Kind kind{};
    Cell anchor{};
    std::uint8_t orientation{};
    auto operator<=>(const Part&) const = default;
};
enum class Error { none, limit, id, type, orientation, bounds, overlap, multiple_cabs, missing_cab, disconnected };
struct Model {
    std::vector<Part> parts;
    auto operator<=>(const Model&) const = default;
};
struct Topology {
    std::map<Cell,std::uint32_t> occupancy;
    std::map<std::uint32_t,std::set<std::uint32_t>> neighbors;
    std::uint32_t cab{};
};
inline constexpr std::size_t max_parts=128;
inline Error inspect(const Model& m,Topology& result,bool ready=false) {
    if (m.parts.size()>max_parts) return Error::limit;
    Topology t;
    for (const auto& p:m.parts) {
        if (!p.id || !t.neighbors.try_emplace(p.id).second) return Error::id;
        const auto* d=definition(p.kind);
        if (!d) return Error::type;
        if (p.orientation>=orientations.size()) return Error::orientation;
        if (!inside(p.anchor)) return Error::bounds; // bounds before arithmetic
        if (p.kind==Kind::cab) {
            if (t.cab) return Error::multiple_cabs;
            t.cab=p.id;
        }
        for (std::size_t i=0;i<d->count;++i) {
            auto pos=add(p.anchor,transform(orientations[p.orientation],d->offsets[i]));
            if (!inside(pos)) return Error::bounds;
            if (!t.occupancy.emplace(pos,p.id).second) return Error::overlap;
        }
    }
    for (const auto& [pos,id]:t.occupancy) for (auto dir:axes) {
        auto it=t.occupancy.find(add(pos,dir));
        if (it!=t.occupancy.end() && it->second!=id) t.neighbors.at(id).insert(it->second);
    }
    if (ready) {
        if (!t.cab) return Error::missing_cab;
        std::set<std::uint32_t> seen{t.cab};
        std::vector<std::uint32_t> queue{t.cab};
        for (std::size_t i=0;i<queue.size();++i)
            for (auto next:t.neighbors.at(queue[i]))
                if (seen.insert(next).second) queue.push_back(next);
        if (seen.size()!=m.parts.size()) return Error::disconnected;
    }
    result=std::move(t);
    return Error::none;
}
// Atomic edit: invalid candidates do not mutate the caller's model.
inline Error replace(Model& target,Model candidate) {
    Topology t;
    auto e=inspect(candidate,t);
    if (e!=Error::none) return e;
    std::sort(candidate.parts.begin(),candidate.parts.end(),[](auto a,auto b){return a.id<b.id;});
    target=std::move(candidate);
    return Error::none;
}
inline Error upsert(Model& target,Part p) {
    Model candidate=target;
    auto it=std::find_if(candidate.parts.begin(),candidate.parts.end(),[&](auto q){return q.id==p.id;});
    if (it==candidate.parts.end()) candidate.parts.push_back(p); else *it=p;
    return replace(target,std::move(candidate));
}
inline bool erase(Model& target,std::uint32_t id) {
    Model candidate=target;
    if (!std::erase_if(candidate.parts,[&](auto p){return p.id==id;})) return false;
    return replace(target,std::move(candidate))==Error::none;
}
struct MassProperties {
    double mass{};
    Vec3 center{};
    // Symmetric inertia tensor about center: xx, yy, zz, xy, xz, yz.
    std::array<double,6> inertia{};
};
struct CellShape { std::uint32_t part; Cell cell; double mass; };
struct Assembly {
    MassProperties properties;
    std::vector<CellShape> shapes;
    std::vector<std::uint32_t> wheels;
};
// Unit cubes with uniform density; no rigid-body solver or articulation yet.
// Geometry descriptors are stable and independent of rendering/physics API.
inline std::optional<Assembly> assemble(const Model& m) {
    Topology t;
    if (inspect(m,t,true)!=Error::none) return std::nullopt;
    Assembly a;
    std::map<std::uint32_t,const Definition*> defs;
    for (const auto& p:m.parts) {
        defs.emplace(p.id,definition(p.kind));
        if (p.kind==Kind::wheel) a.wheels.push_back(p.id);
    }
    std::sort(a.wheels.begin(),a.wheels.end());
    auto& props=a.properties;
    for (const auto& [cell,id]:t.occupancy) {
        auto d=defs.at(id);
        const double mass=d->mass/static_cast<double>(d->count);
        a.shapes.push_back({id,cell,mass});
        props.mass+=mass;
        props.center.x+=mass*cell.x; props.center.y+=mass*cell.y; props.center.z+=mass*cell.z;
    }
    props.center.x/=props.mass; props.center.y/=props.mass; props.center.z/=props.mass;
    for (const auto& shape:a.shapes) {
        const double x=shape.cell.x-props.center.x,y=shape.cell.y-props.center.y,z=shape.cell.z-props.center.z;
        const double mass=shape.mass;
        props.inertia[0]+=mass*(1.0/6+y*y+z*z);
        props.inertia[1]+=mass*(1.0/6+x*x+z*z);
        props.inertia[2]+=mass*(1.0/6+x*x+y*y);
        props.inertia[3]-=mass*x*y; props.inertia[4]-=mass*x*z; props.inertia[5]-=mass*y*z;
    }
    return a;
}
} // namespace cv::vehicle
