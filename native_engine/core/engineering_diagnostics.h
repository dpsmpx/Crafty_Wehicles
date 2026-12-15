#pragma once
#include "map_json.h"
#include "expedition_maps.h"
#include "articulation_clearance.h"
#include <cstdint>
#include <array>
#include <iterator>
#include <mutex>
namespace cv::engineering {
using namespace cv::physics;
// Linear static spring model on a level plane: same unloaded contact height,
// small chassis tilt, all wheels loaded, rigid single body. Balance vertical
// force and both horizontal moments. Reject lifted wheels rather than clamp
// negative reactions and silently violate equilibrium.
struct StaticWheel {double kg{};};
struct StaticAxle {double z{},kg{};std::size_t wheels{};};
// Preserve input order for per-wheel guidance and reuse the exact same
// equilibrium solution in the axle totals.
inline std::optional<std::vector<StaticWheel>> static_wheels(const std::vector<WheelState>& wheels,Vec3 center,double mass){
    if(wheels.size()<3||!finite(center)||!std::isfinite(mass)||mass<=0)return std::nullopt;
    const auto& first=wheels.front();
    const double height=first.mount.y-first.rest-first.radius;
    double sum=0,x=0,z=0;
    for(const auto& w:wheels){
        if(w.owner!=first.owner||!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.radius)||
           !std::isfinite(w.spring)||w.spring<=0||std::abs(w.mount.y-w.rest-w.radius-height)>1e-6)return std::nullopt;
        sum+=w.spring;x+=w.spring*w.mount.x;z+=w.spring*w.mount.z;
    }
    if(!std::isfinite(sum)||sum<=0)return std::nullopt;
    x/=sum;z/=sum;
    double xx=0,xz=0,zz=0;
    for(const auto& w:wheels){
        const double dx=w.mount.x-x,dz=w.mount.z-z,k=w.spring/sum;
        xx+=k*dx*dx;xz+=k*dx*dz;zz+=k*dz*dz;
    }
    const double det=xx*zz-xz*xz;
    if(!std::isfinite(det)||det<=1e-10)return std::nullopt;
    const double cx=center.x-x,cz=center.z-z;
    const double ax=(zz*cx-xz*cz)/det,az=(xx*cz-xz*cx)/det;
    std::vector<StaticWheel> out;out.reserve(wheels.size());
    for(const auto& w:wheels){
        const double fraction=(w.spring/sum)*(1+ax*(w.mount.x-x)+az*(w.mount.z-z));
        if(!std::isfinite(fraction)||fraction < -1e-10)return std::nullopt;
        out.push_back({mass*std::max(0.0,fraction)});
    }
    return out;
}
inline std::optional<std::vector<StaticAxle>> static_axles(const std::vector<WheelState>& wheels,Vec3 center,double mass){
    const auto loads=static_wheels(wheels,center,mass);if(!loads)return std::nullopt;
    std::map<double,StaticAxle> grouped;
    for(std::size_t i=0;i<wheels.size();++i){
        auto& row=grouped[wheels[i].mount.z];row.z=wheels[i].mount.z;row.kg+=(*loads)[i].kg;++row.wheels;
    }
    std::vector<StaticAxle> out;for(const auto& [key,row]:grouped){(void)key;out.push_back(row);}
    return out;
}
struct SuspensionAdvice {
    PartId id{};
    double kg{},sag{},travel{},spring_percent{},damping_percent{},target_sag{};
    bool limited{},bottomed{},force_limited{};
};
// First-pass advisory only. Existing load distribution is held fixed;
// changing stiffness redistributes loads, so recompute after edits.
// Target sag is 30% of compression travel, damping ratio matches the
// existing road/offroad default. No automatic changes to a blueprint.
inline std::optional<SuspensionAdvice> suspension_advice(const WheelState& w,double kg){
    if(!std::isfinite(kg)||kg<=0||!std::isfinite(w.mass_share)||w.mass_share<=0||
       !std::isfinite(w.spring)||w.spring<=0||!std::isfinite(w.travel)||w.travel<=0||
       !std::isfinite(w.max_force)||w.max_force<=0)return std::nullopt;
    const double base=w.mass_share*domain::wheel_spring_per_mass(w.offroad,w.explicit_hub);
    const double force=kg*9.81,target=w.travel*0.30;
    const double desired_spring=100*force/(target*base);
    const double spring=std::round(std::clamp(desired_spring,60.0,150.0));
    // c = 2*zeta*sqrt(k*m); runtime uses equal nominal mass share.
    // Ratio to that runtime baseline equals sqrt(actual / nominal mass).
    const double desired_damping=100*std::sqrt(kg/w.mass_share);
    const double damping=std::round(std::clamp(desired_damping,70.0,150.0));
    return SuspensionAdvice{w.id,kg,force/w.spring,w.travel,spring,damping,force/(base*spring/100),
        desired_spring<60||desired_spring>150||desired_damping<70||desired_damping>150,
        force/w.spring>=w.travel,force>=w.max_force};
}
// Geometry-only envelope on a horizontal plane, not a road-performance
// prediction. Wheel centers are projected vertically in design space.
// Restrict to a rigid vehicle with coplanar nominal tire contacts.
struct ClearanceEnvelope {
    double rest{},compressed{},extended{},approach{},departure{},breakover{};
};
inline std::optional<ClearanceEnvelope> clearance_envelope(const std::vector<WheelState>& wheels,
                                                          const std::vector<Aabb>& solids){
    if(wheels.size()<2||solids.empty())return std::nullopt;
    const auto& first=wheels.front();
    const double plane=first.mount.y-first.rest-first.radius;
    double front=first.mount.z,rear=front,bump=0,droop=1e30;
    std::vector<double> axles;axles.reserve(wheels.size());
    for(const auto& w:wheels){
        if(w.owner!=first.owner||!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.radius)||
           !std::isfinite(w.travel)||w.radius<=0||w.travel<0||w.rest<w.travel||
           std::abs(w.mount.y-w.rest-w.radius-plane)>1e-6)return std::nullopt;
        front=std::max(front,w.mount.z);rear=std::min(rear,w.mount.z);
        bump=std::max(bump,w.travel);droop=std::min(droop,w.travel);
        axles.push_back(w.mount.z);
    }
    if(front-rear<1e-6)return std::nullopt;
    std::sort(axles.begin(),axles.end());axles.erase(std::unique(axles.begin(),axles.end()),axles.end());
    ClearanceEnvelope out{1e30,0,0,90,90,180};
    const double degrees=180/std::acos(-1.0);
    for(const auto& box:solids){
        if(!finite(box.low)||!finite(box.high)||box.low.x>box.high.x||box.low.y>box.high.y||box.low.z>box.high.z)return std::nullopt;
        const double h=box.low.y-plane;
        out.rest=std::min(out.rest,h);
        // Ground intercept uses the axle projection, not the tire tangent;
        // AABB corners are conservative for rotated beams.
        if(box.high.z>front)out.approach=std::min(out.approach,std::atan2(std::max(0.0,h),box.high.z-front)*degrees);
        if(box.low.z<rear)out.departure=std::min(out.departure,std::atan2(std::max(0.0,h),rear-box.low.z)*degrees);
        // Symmetric triangular crest between consecutive axle projections.
        // For each solid interval use the point nearest the gap midpoint;
        // it has the largest possible crest height for a given slope.
        for(std::size_t k=1;k<axles.size();++k){
            const double lo=std::max(box.low.z,axles[k-1]),hi=std::min(box.high.z,axles[k]);
            if(hi<=lo)continue;
            const double z=std::clamp((axles[k-1]+axles[k])*0.5,lo,hi);
            const double run=std::min(z-axles[k-1],axles[k]-z);
            if(run>1e-6)out.breakover=std::min(out.breakover,2*std::atan2(std::max(0.0,h),run)*degrees);
        }
    }
    out.compressed=out.rest-bump;out.extended=out.rest+droop;
    return out;
}
// Neutral-steering tire prism translated from full bump to full droop.
// Uses the same tire shape and convex sweep as runtime contact. No extra
// rigid bodies, no per-tick cost. Solid geometry is in design space.
// Report only interference (including a hit during the stroke), not
// mechanical linkage clearance or an all-steering-angle guarantee.
inline std::optional<bool> wheel_stroke_blocked(const WheelState& w,const std::vector<Box>& solids,double angle=0){
    if(!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.travel)||w.travel<0||w.rest<w.travel)return std::nullopt;
    if(!std::isfinite(angle)||std::abs(angle)>0.72+1e-9)return std::nullopt;
    auto first=tire_shape(w.mount-Vec3{0,w.rest-w.travel,0},{0,1,0},{std::sin(angle),0,std::cos(angle)},w.radius);
    if(!first)return std::nullopt;
    const Vec3 delta{0,-2*w.travel,0};
    auto last=*first;last.center=last.center+delta;
    const auto area=unite(bounds(*first),bounds(last));
    for(const auto& solid:solids){
        if(!overlaps(area,bounds(solid)))continue;
        if(intersect_narrow(*first,solid)||intersect_narrow(last,solid))return true;
        if(w.travel>0&&sweep(*first,solid,delta,{}))return true;
    }
    return false;
}
// Nine evenly spaced steering poses, including both locks and center.
// Every pose is swept through the full compression/extension stroke.
// This is sampled steering, not proof of continuous rotational clearance.
inline std::optional<bool> sampled_steering_stroke_blocked(const WheelState& w,const std::vector<Box>& solids,double limit){
    if(!std::isfinite(limit)||limit<0||limit>0.72+1e-9)return std::nullopt;
    if(limit==0)return wheel_stroke_blocked(w,solids);
    for(int k=-4;k<=4;++k){
        const auto blocked=wheel_stroke_blocked(w,solids,limit*double(k)/4);
        if(!blocked)return std::nullopt;
        if(*blocked)return true;
    }
    return false;
}
// A conservative enclosing box for every steering angle and stroke.
// A clear box certifies clearance; overlap alone is inconclusive.
// No change to the actual tire or collision model.
inline std::optional<bool> steering_envelope_clear(const WheelState& w,const std::vector<Box>& solids,double limit){
    if(!finite(w.mount)||!std::isfinite(w.radius)||w.radius<=0||w.radius>2||
       !std::isfinite(w.rest)||!std::isfinite(w.travel)||w.travel<0||w.rest<w.travel||
       !std::isfinite(limit)||limit<0||limit>0.72+1e-9)return std::nullopt;
    const double width=tire_half_width;
    const double x=width+w.radius*std::sin(limit);
    const double z=std::hypot(w.radius,width);
    const Box envelope{w.mount-Vec3{0,w.rest,0},{x,w.radius+w.travel,z}};
    for(const auto& solid:solids)if(overlaps(bounds(envelope),bounds(solid))&&intersect_narrow(envelope,solid))return false;
    return true;
}
// Unloaded design-space axial force; rope restraint and damper forces
// require motion/constraint state and cannot be inferred as static loads.
struct FlexGeometry {
    frame::Id id{};
    frame::FlexKind kind=frame::FlexKind::spring;
    double length{},rest{},extension{},spring_force{};
    bool force_limited{},rupture_risk{},rope_taut{};
};
inline std::optional<FlexGeometry> flex_geometry(const frame::Flex& f,Vec3 a,Vec3 b){
    if(!frame::valid_flex(f)||!finite(a)||!finite(b))return std::nullopt;
    const auto length=norm(b-a);
    if(!std::isfinite(length)||length<1e-8)return std::nullopt;
    const double extension=length-f.rest;
    const double force=f.kind==frame::FlexKind::spring?f.stiffness*extension:0;
    if(!std::isfinite(force))return std::nullopt;
    return FlexGeometry{f.id,f.kind,length,f.rest,extension,force,
        std::abs(force)>=f.max_force,std::abs(force)>=f.break_force,
        f.kind==frame::FlexKind::rope&&extension>=0};
}
// Geometry observation, not a certificate of constraint rank or stability.
inline bool spread_flex_anchors(const std::vector<Vec3>& points){
    if(points.size()<3||!std::all_of(points.begin(),points.end(),[](auto p){return finite(p);}))return false;
    const auto origin=points.front();
    auto direction=Vec3{};
    for(const auto& p:points)if(norm(p-origin)>norm(direction))direction=p-origin;
    const auto span=norm(direction);
    if(span<1e-6)return false;
    for(const auto& p:points)if(norm(cross(direction,p-origin))/span>1e-6)return true;
    return false;
}
struct Diagnostics {
    std::size_t parts{},beams{},nodes{},links{},wheels{},driven{},steering{},groups{},mechanisms{};
    double mass{},motor_power{},storage{},generation{},beam_cost{};
    Vec3 center{},low{},high{};
    bool playable{},support_valid{};
    double support_margin{},track{},wheelbase{};
    std::vector<std::pair<double,double>> support_hull;
    std::optional<std::vector<StaticAxle>> axle_estimate;
    std::optional<ClearanceEnvelope> clearance;
    std::optional<ArticulationTravel> articulation_travel;
    std::optional<ArticulationClearance> articulation_clearance;
    std::vector<SuspensionAdvice> suspension;
    std::vector<FlexGeometry> flex_geometry_rows;
    std::optional<std::size_t> narrow_flex_groups;
    std::optional<std::vector<PartId>> blocked_wheel_strokes,blocked_steering_strokes,uncertified_steering_strokes;
    std::size_t heat_modules{},radiators{},heat_without_radiator{};
    double radiator_draw{};
};
inline std::optional<Diagnostics> inspect(const frame::Design& d){
    frame::Index ix;if(frame::inspect(d,ix)!=frame::Fault::none)return std::nullopt;
    Diagnostics s;s.parts=d.blocks.parts.size();s.beams=d.beams.size();s.nodes=d.nodes.size();s.links=d.flex.size();
    bool first=true;
    std::vector<std::pair<double,double>> wheels;
    std::vector<Aabb> solids;
    std::vector<Box> stroke_solids;
    const auto add=[&](Vec3 center,Vec3 half,double mass){
        s.center=s.center+center*mass;s.mass+=mass;
        const auto lo=center-half,hi=center+half;
        if(first){s.low=lo;s.high=hi;first=false;}
        else{
            s.low={std::min(s.low.x,lo.x),std::min(s.low.y,lo.y),std::min(s.low.z,lo.z)};
            s.high={std::max(s.high.x,hi.x),std::max(s.high.y,hi.y),std::max(s.high.z,hi.z)};
        }
    };
    for(const auto& p:d.blocks.parts){
        const auto& spec=*domain::find_spec(p.kind);auto cells=domain::footprint(spec,p.anchor,p.yaw);
        for(auto c:cells){
            const Vec3 point{double(c.x),double(c.y),double(c.z)},half{0.5,0.5,0.5};
            add(point,half,spec.mass/double(cells.size()));
            if(!spec.has(domain::Flag::wheel)){
                solids.push_back({point-half,point+half});
                stroke_solids.push_back({point,half});
            }
        }
        if(spec.has(domain::Flag::wheel))wheels.emplace_back(p.anchor.x,p.anchor.z);
        s.wheels+=spec.has(domain::Flag::wheel);s.driven+=spec.has(domain::Flag::drive);s.steering+=spec.has(domain::Flag::steer);
        s.motor_power+=spec.power;s.storage+=spec.capacity;s.generation+=spec.generation;
    }
    for(const auto& b:ix.geometry){
        auto aabb=bounds(Box{b.shape.center,b.shape.half,b.shape.axes});
        add(b.shape.center,(aabb.high-aabb.low)*0.5,b.shape.mass);s.beam_cost+=b.cost;
        solids.push_back(aabb);
        stroke_solids.push_back({b.shape.center,b.shape.half,b.shape.axes});
    }
    for(const auto& f:d.flex){
        const auto row=flex_geometry(f,frame::position(d.nodes[ix.nodes.at(f.a)].quarter),
                                      frame::position(d.nodes[ix.nodes.at(f.b)].quarter));
        if(row)s.flex_geometry_rows.push_back(*row);
    }
    if(s.mass>0)s.center=s.center/s.mass;
    if(!wheels.empty()){
        std::sort(wheels.begin(),wheels.end());wheels.erase(std::unique(wheels.begin(),wheels.end()),wheels.end());
        s.track=wheels.back().first-wheels.front().first;
        auto mm=std::minmax_element(wheels.begin(),wheels.end(),[](auto a,auto b){return a.second<b.second;});
        s.wheelbase=mm.second->second-mm.first->second;
        using Point=std::pair<double,double>;
        const auto cross2=[](Point a,Point b,Point c){return (b.first-a.first)*(c.second-a.second)-(b.second-a.second)*(c.first-a.first);};
        std::vector<Point> hull;
        for(auto p:wheels){while(hull.size()>=2&&cross2(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();hull.push_back(p);}
        const auto lower=hull.size();
        for(auto it=wheels.rbegin()+1;it!=wheels.rend();++it){while(hull.size()>lower&&cross2(hull[hull.size()-2],hull.back(),*it)<=0)hull.pop_back();hull.push_back(*it);}
        if(hull.size()>3){
            hull.pop_back();s.support_hull=hull;s.support_valid=true;s.support_margin=1e30;
            for(std::size_t i=0;i<hull.size();++i){
                auto a=hull[i],b=hull[(i+1)%hull.size()];
                s.support_margin=std::min(s.support_margin,cross2(a,b,{s.center.x,s.center.z})/std::hypot(b.first-a.first,b.second-a.second));
            }
        }
    }
    if(auto v=Vehicle::create_hybrid(d)){
        s.playable=true;s.groups=v->owned_bodies().size();s.mechanisms=v->mechanism_states().size()+v->winch_ids().size()+v->gripper_ids().size();
        s.steering=std::count_if(v->wheels().begin(),v->wheels().end(),[](const auto& w){return w.steering;});
        if(!d.flex.empty()){
            frame::MultiAssembly assembly;
            if(frame::compile_multi(d,assembly)==frame::Fault::none){
                std::map<std::size_t,std::vector<Vec3>> anchors;
                for(const auto& f:d.flex)for(auto id:{f.a,f.b})
                    anchors[assembly.nodes.at(id)].push_back(frame::position(d.nodes[ix.nodes.at(id)].quarter));
                s.narrow_flex_groups=0;
                for(const auto& [group,points]:anchors)
                    if(!assembly.plan.clusters.at(group).wheels.empty()&&!spread_flex_anchors(points))++*s.narrow_flex_groups;
            }
        }
        if(s.groups>1)if(const auto g=articulation_geometry(d,*v)){
            s.articulation_travel=scan_articulation_travel(g->groups,g->root,g->joints,g->solids,g->wheels);
            s.articulation_clearance=scan_articulation_clearance(*g);
        }
        if(s.groups==1){
            s.axle_estimate=static_axles(v->wheels(),s.center,s.mass);
            s.clearance=clearance_envelope(v->wheels(),solids);
            s.blocked_wheel_strokes.emplace();s.blocked_steering_strokes.emplace();s.uncertified_steering_strokes.emplace();
            for(const auto& w:v->wheels()){
                const auto blocked=wheel_stroke_blocked(w,stroke_solids);
                if(!blocked){s.blocked_wheel_strokes.reset();s.blocked_steering_strokes.reset();s.uncertified_steering_strokes.reset();break;}
                if(*blocked)s.blocked_wheel_strokes->push_back(w.id);
                const auto limit=v->wheel_steering_limit(w);
                if(limit>0&&s.blocked_steering_strokes){
                    const auto envelope=steering_envelope_clear(w,stroke_solids,limit);
                    if(envelope&&*envelope)continue;
                    const auto turning=sampled_steering_stroke_blocked(w,stroke_solids,limit);
                    if(!turning){s.blocked_steering_strokes.reset();s.uncertified_steering_strokes.reset();}
                    else if(*turning)s.blocked_steering_strokes->push_back(w.id);
                    else if(s.uncertified_steering_strokes)s.uncertified_steering_strokes->push_back(w.id);
                }
            }
            if(auto loads=static_wheels(v->wheels(),s.center,s.mass)){
                for(std::size_t i=0;i<loads->size();++i){
                    auto advice=suspension_advice(v->wheels()[i],(*loads)[i].kg);
                    if(!advice){s.suspension.clear();break;}
                    s.suspension.push_back(*advice);
                }
            }
        }
        std::set<BodyId> radiator_groups;
        for(const auto& part:d.blocks.parts)if(part.kind=="radiator"){
            ++s.radiators;s.radiator_draw+=domain::find_spec(part.kind)->draw;
            if(auto owner=v->part_owner(part.id))radiator_groups.insert(*owner);
        }
        for(const auto& [id,state]:v->thermal().modules()){
            (void)state;++s.heat_modules;
            const auto owner=v->part_owner(id);
            if(!owner||!radiator_groups.contains(*owner))++s.heat_without_radiator;
        }
    }
    return s;
}
}
