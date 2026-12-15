#pragma once
#include "vehicle_physics.h"
#include <algorithm>
#include <set>
#include <vector>
namespace cv::engineering {
using namespace cv::physics;
// Read-only kinematics in design coordinates. No solver ticks or mutation.
struct TravelJoint {
    std::size_t parent{},child{};
    PartId base{},head{};
    Vec3 pivot{},axis{};
    double limit{};
};
struct TravelTransform {
    Quat rotation{};
    Vec3 offset{};
    Vec3 point(Vec3 p)const{return offset+rotate(rotation,p);}
    Box shape(Box b)const{
        b.center=point(b.center);
        for(auto& axis:b.axes)axis=rotate(rotation,axis);
        return b;
    }
};
struct TravelSolid {std::size_t group{};PartId part{};Box shape;};
struct TravelWheel {std::size_t group{};WheelState wheel;};
struct ArticulationTravel {
    std::size_t joints{},poses{},planned_poses{},candidate_checks{};
    bool single_axis_only{},budget_limited{};
    std::set<PartId> blocked_wheels;
    std::set<std::pair<std::size_t,std::size_t>> blocked_groups;
};
// Each row is an exact kinematic pose at three sampled positions. First
// neutral, then individual extremes, then simultaneous combinations.
// Limit larger trees to single-joint extremes, with an explicit warning.
inline std::vector<std::vector<int>> travel_samples(std::size_t n){
    std::vector<std::vector<int>> result(1,std::vector<int>(n));
    for(std::size_t i=0;i<n;++i)for(int sign:{-1,1}){
        auto row=result.front();row[i]=sign;result.push_back(std::move(row));
    }
    if(n<=4){
        std::size_t count=1;for(std::size_t i=0;i<n;++i)count*=3;
        for(std::size_t k=0;k<count;++k){
            auto code=k;auto row=result.front();std::size_t nonzero=0;
            for(auto& angle:row){angle=static_cast<int>(code%3)-1;code/=3;nonzero+=angle!=0;}
            if(nonzero>=2)result.push_back(std::move(row));
        }
    }
    return result;
}
// Parent transform is applied before the child's local rotation. This is
// the same pivot convention as the runtime authored hinge at neutral.
inline std::optional<std::vector<TravelTransform>> travel_pose_fraction(std::size_t groups,std::size_t root,
        const std::vector<TravelJoint>& joints,const std::vector<double>& sample){
    if(root>=groups||joints.size()+1!=groups||sample.size()!=joints.size())return std::nullopt;
    std::vector<TravelTransform> result(groups);
    std::vector<bool> known(groups);known[root]=true;
    for(std::size_t i=0;i<joints.size();++i){
        const auto& j=joints[i];
        if(j.parent>=groups||j.child>=groups||!known[j.parent]||known[j.child]||
           !finite(j.pivot)||!finite(j.axis)||std::abs(norm(j.axis)-1)>1e-6||
           !std::isfinite(j.limit)||j.limit<=0||j.limit>std::acos(-1.0)*0.5||
           !std::isfinite(sample[i])||sample[i]<-1||sample[i]>1)return std::nullopt;
        const auto& parent=result[j.parent];
        auto& child=result[j.child];
        child.rotation=parent.rotation*rotation_delta(j.axis,j.limit*sample[i]);
        child.offset=parent.point(j.pivot)-rotate(child.rotation,j.pivot);
        known[j.child]=true;
    }
    return result;
}
inline std::optional<std::vector<TravelTransform>> travel_pose(std::size_t groups,std::size_t root,
        const std::vector<TravelJoint>& joints,const std::vector<int>& sample){
    return travel_pose_fraction(groups,root,joints,std::vector<double>(sample.begin(),sample.end()));
}
inline std::optional<ArticulationTravel> scan_articulation_travel(std::size_t groups,std::size_t root,
        const std::vector<TravelJoint>& joints,const std::vector<TravelSolid>& solids,
        const std::vector<TravelWheel>& wheels,std::size_t budget=1000000){
    if(joints.empty()||groups>60||solids.size()>1024||wheels.size()>256)return std::nullopt;
    const auto samples=travel_samples(joints.size());
    if(!travel_pose(groups,root,joints,samples.front()))return std::nullopt;
    ArticulationTravel report;report.joints=joints.size();report.planned_poses=samples.size();
    report.single_axis_only=joints.size()>4;
    std::set<std::pair<PartId,PartId>> mates;
    for(const auto& j:joints)mates.emplace(std::min(j.base,j.head),std::max(j.base,j.head));
    for(const auto& s:solids)if(s.group>=groups)return std::nullopt;
    for(const auto& w:wheels)if(w.group>=groups||!finite(w.wheel.mount)||
        !std::isfinite(w.wheel.rest)||!std::isfinite(w.wheel.travel)||w.wheel.travel<0||
        w.wheel.rest<w.wheel.travel||!std::isfinite(w.wheel.radius)||w.wheel.radius<=0)return std::nullopt;
    // Bound worst-case candidate pairs before doing any work in a pose.
    // No partial pose can be reported as a completed sample.
    const std::size_t n=solids.size();
    const std::size_t pairs=(n?n*(n-1)/2:0)+n*wheels.size();
    std::vector<Box> posed(n);std::vector<Aabb> aabbs(n);
    for(const auto& row:samples){
        if(pairs>budget-report.candidate_checks){report.budget_limited=true;break;}
        const auto pose=travel_pose(groups,root,joints,row);
        if(!pose)return std::nullopt;
        report.candidate_checks+=pairs;
        for(std::size_t i=0;i<n;++i){
            posed[i]=(*pose)[solids[i].group].shape(solids[i].shape);
            aabbs[i]=bounds(posed[i]);
        }
        // Check full collision boxes of different rigid groups; exclude
        // only the two authored mating parts (their intentional overlap).
        // Even directly connected groups can have other interfering parts.
        for(std::size_t i=0;i<n;++i)for(std::size_t k=i+1;k<n;++k){
            const auto& a=solids[i];const auto& b=solids[k];
            if(a.group==b.group||!overlaps(aabbs[i],aabbs[k]))continue;
            if(a.part&&b.part&&mates.contains({std::min(a.part,b.part),std::max(a.part,b.part)}))continue;
            const auto hit=intersect_narrow(posed[i],posed[k]);
            if(hit&&hit->depth>1e-6)report.blocked_groups.emplace(std::min(a.group,b.group),std::max(a.group,b.group));
        }
        // For each physical hinge pose, sweep every wheel through its
        // entire linear contact stroke in the rotated body frame.
        // Legacy proxy steering stays neutral; tire-tire contact is not tested.
        for(const auto& w:wheels){
            const auto& transform=(*pose)[w.group];const auto& tire=w.wheel;
            const auto up=rotate(transform.rotation,{0,1,0});
            const auto forward=rotate(transform.rotation,{0,0,1});
            const auto mount=transform.point(tire.mount);
            auto first=tire_shape(mount-up*(tire.rest-tire.travel),up,forward,tire.radius);
            if(!first)return std::nullopt;
            const auto delta=up*(-2*tire.travel);
            auto last=*first;last.center=last.center+delta;
            const auto area=unite(bounds(*first),bounds(last));
            for(std::size_t i=0;i<n;++i){
                if(!overlaps(area,aabbs[i]))continue;
                const auto a=intersect_narrow(*first,posed[i]),b=intersect_narrow(last,posed[i]);
                if((a&&a->depth>1e-6)||(b&&b->depth>1e-6)||
                   (tire.travel>0&&sweep(*first,posed[i],delta,{}))){
                    report.blocked_wheels.insert(tire.id);break;
                }
            }
        }
        ++report.poses;
    }
    return report;
}
// Only directed trees of authored mechanical hinges have known kinematics.
// Flex-only bodies, hitches and legacy servos are not silently approximated.
struct ArticulationGeometry {
    std::size_t groups{},root{};
    std::vector<TravelJoint> joints;
    std::vector<TravelSolid> solids;
    std::vector<TravelWheel> wheels;
};
inline std::optional<ArticulationGeometry> articulation_geometry(const frame::Design& d,const Vehicle& v){
    if(v.owned_bodies().size()<2||
       std::none_of(d.blocks.parts.begin(),d.blocks.parts.end(),domain::authored_joint_part))return std::nullopt;
    domain::Plan plan;
    frame::MultiAssembly multi;
    if(frame::uses_multi(d)){
        if(frame::compile_multi(d,multi)!=frame::Fault::none)return std::nullopt;
        plan=multi.plan;
    }else if(domain::plan(d.blocks,plan)!=domain::Fault::none)return std::nullopt;
    const auto groups=plan.clusters.size();
    if(plan.links.size()+1!=groups)return std::nullopt;
    std::vector<TravelJoint> joints;
    std::set<std::size_t> known{plan.root};
    for(std::size_t pass=0;pass<groups;++pass){
        for(const auto& link:plan.links){
            if(!domain::authored_joint_edge(link.type))return std::nullopt;
            if(!known.contains(link.a)||known.contains(link.b))continue;
            const auto part=std::find_if(d.blocks.parts.begin(),d.blocks.parts.end(),[&](const auto& p){return p.id==link.part_a;});
            if(part==d.blocks.parts.end())return std::nullopt;
            const auto axis=link.type==domain::Edge::steering?link.basis.y:link.basis.x;
            const double limit=runtime::number(part->settings,"suspension_joint","angle_deg",30)*std::acos(-1.0)/180;
            joints.push_back({link.a,link.b,link.part_a,link.part_b,link.pivot,{double(axis.x),double(axis.y),double(axis.z)},limit});
            known.insert(link.b);
        }
    }
    if(known.size()!=groups)return std::nullopt;
    std::vector<TravelSolid> solids;
    for(const auto& p:d.blocks.parts){
        const auto& spec=*domain::find_spec(p.kind);
        if(spec.has(domain::Flag::wheel))continue;
        for(auto cell:domain::footprint(spec,p.anchor,p.yaw))
            solids.push_back({plan.owner.at(p.id),p.id,{{double(cell.x),double(cell.y),double(cell.z)},{0.5,0.5,0.5}}});
    }
    for(const auto& beam:multi.geometry)solids.push_back({multi.beams.at(beam.id),0,
        {beam.shape.center,beam.shape.half,beam.shape.axes}});
    std::vector<TravelWheel> wheels;
    for(const auto& w:v.wheels())wheels.push_back({plan.owner.at(w.id),w});
    return ArticulationGeometry{groups,plan.root,std::move(joints),std::move(solids),std::move(wheels)};
}
inline std::optional<ArticulationTravel> inspect_articulation_travel(const frame::Design& d,const Vehicle& v){
    const auto g=articulation_geometry(d,v);
    if(!g)return std::nullopt;
    return scan_articulation_travel(g->groups,g->root,g->joints,g->solids,g->wheels);
}
}
