#pragma once
#include "physics_world.h"
namespace cv::physics {
enum class PropKind {crate,container,plank,platform,barrel,boulder};
inline bool round_prop(PropKind kind){return kind==PropKind::barrel||kind==PropKind::boulder;}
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
    double cable_height=0,cable_slack=1.05,cable_break_impulse=1e6;
};
// Rigid deck sections with central pins and optional two tension-only
// side cable chains anchored above both ends. Cables are massless constraints.
inline bool add_prop(World& world,const PropDesc& p){
    if(static_cast<unsigned>(p.kind)>static_cast<unsigned>(PropKind::boulder)||!world.id_available(p.id))return false;
    if(round_prop(p.kind)&&std::abs(p.half.x-p.half.z)>1e-8)return false;
    auto b=round_prop(p.kind)?Body::cylinder(p.center,p.half.x,p.half.y,p.mass,p.rotation):Body::box(p.center,p.half,p.mass,p.rotation);
    if(!b||!world.add_body(p.id,std::move(*b)))return false;
    return p.kind!=PropKind::boulder||world.mark_rock(p.id);
}
inline std::optional<std::vector<BodyId>> add_bridge(World& world,const BridgeDesc& d){
    if(d.segments<2||d.segments>32||!d.first_id||d.first_id>UINT32_MAX-d.segments||world.body_count()+d.segments>64||world.pins().size()+d.segments+1>128||!finite(d.start)||!finite(d.end)||!std::isfinite(d.width)||d.width<0.2||d.width>10||!std::isfinite(d.thickness)||d.thickness<0.1||d.thickness>2||!std::isfinite(d.break_impulse)||d.break_impulse<=0)return std::nullopt;
    if(!std::isfinite(d.cable_height)||d.cable_height<0||d.cable_height>10||
       !std::isfinite(d.cable_slack)||d.cable_slack<1||d.cable_slack>1.5||
       !std::isfinite(d.cable_break_impulse)||d.cable_break_impulse<=0||
       (d.cable_height>0&&world.ropes().size()+2*(d.segments+1)>256))return std::nullopt;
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
    if(d.cable_height>0){
        const auto side=cross({0,1,0},axis);
        for(double sign:{-1.0,1.0}){
            const auto offset=side*(sign*d.width*0.45)+Vec3{0,d.thickness*0.5,0};
            const auto anchor_a=d.start+offset+Vec3{0,d.cable_height,0};
            const auto anchor_b=d.end+offset+Vec3{0,d.cable_height,0};
            auto prev=d.start+axis*(length*0.5)+offset;
            if(!world.rope(ids.front(),0,prev,anchor_a,norm(prev-anchor_a)*d.cable_slack,d.cable_break_impulse))return std::nullopt;
            for(std::size_t i=1;i<ids.size();++i){
                const auto next=d.start+axis*(length*(double(i)+0.5))+offset;
                if(!world.rope(ids[i-1],ids[i],prev,next,length*d.cable_slack,d.cable_break_impulse))return std::nullopt;
                prev=next;
            }
            if(!world.rope(ids.back(),0,prev,anchor_b,norm(prev-anchor_b)*d.cable_slack,d.cable_break_impulse))return std::nullopt;
        }
    }
    return ids;
}
} // namespace cv::physics
