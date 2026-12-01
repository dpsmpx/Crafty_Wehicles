#pragma once
#include "physics_world.h"
namespace cv::physics {
enum class PropKind {crate,container,plank,platform,barrel};
struct PropDesc {
    BodyId id{};
    PropKind kind=PropKind::crate;
    Vec3 center{},half{0.5,0.5,0.5};
    double mass=30;
    Quat rotation{};
};
struct BridgeDesc {
    BodyId first_id{};
    Vec3 start{},end{}; // deck endpoints; anchors on the centerline
    unsigned segments=8;
    double width=3,thickness=0.25,segment_mass=50,break_impulse=1e6;
};
// All descriptors validated before touching the world. The bounded reference
// bridge consists of rigid deck planks and bilateral point constraints; it
// is not yet a two-cable suspension bridge.
inline bool add_prop(World& world,const PropDesc& p){
    if(static_cast<unsigned>(p.kind)>static_cast<unsigned>(PropKind::barrel)||!world.id_available(p.id))return false;
    if(p.kind==PropKind::barrel&&std::abs(p.half.x-p.half.z)>1e-8)return false;
    auto b=p.kind==PropKind::barrel?Body::cylinder(p.center,p.half.x,p.half.y,p.mass,p.rotation):Body::box(p.center,p.half,p.mass,p.rotation);
    return b&&world.add_body(p.id,std::move(*b));
}
inline std::optional<std::vector<BodyId>> add_bridge(World& world,const BridgeDesc& d){
    if(d.segments<2||d.segments>32||!d.first_id||d.first_id>UINT32_MAX-d.segments||world.body_count()+d.segments>64||world.pins().size()+d.segments+1>128||!finite(d.start)||!finite(d.end)||!std::isfinite(d.width)||d.width<0.2||d.width>10||!std::isfinite(d.thickness)||d.thickness<0.1||d.thickness>2||!std::isfinite(d.break_impulse)||d.break_impulse<=0)return std::nullopt;
    const auto delta=d.end-d.start;
    const double span=norm(delta);
    if(!std::isfinite(span)||span<1||span>100||std::abs(delta.y)>1e-8)return std::nullopt;
    const auto axis=delta/span;
    const auto q=rotation_delta({0,1,0},std::atan2(axis.x,axis.z));
    const double length=span/d.segments;
    std::vector<BodyId> ids;
    std::vector<Body> bodies;
    for(unsigned i=0;i<d.segments;++i){
        auto id=d.first_id+i;
        if(!world.id_available(id))return std::nullopt;
        auto b=Body::box(d.start+axis*(length*(i+0.5)),{d.width*0.5,d.thickness*0.5,length*0.5},d.segment_mass,q);
        if(!b)return std::nullopt;
        ids.push_back(id);bodies.push_back(std::move(*b));
    }
    for(std::size_t i=0;i<ids.size();++i)if(!world.add_body(ids[i],std::move(bodies[i])))return std::nullopt;
    if(!world.anchor(ids.front(),d.start,d.break_impulse))return std::nullopt;
    for(std::size_t i=1;i<ids.size();++i)if(!world.pin(ids[i-1],ids[i],d.start+axis*(length*double(i)),d.break_impulse))return std::nullopt;
    if(!world.anchor(ids.back(),d.end,d.break_impulse))return std::nullopt;
    return ids;
}
} // namespace cv::physics
