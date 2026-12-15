#pragma once
#include "articulation_travel.h"
namespace cv::engineering {
// A bounded interval proof, not another discrete sampling certificate.
// Every tested pair has one of three outcomes. Unresolved pairs include
// touching envelopes and regions not refined within the diagnostic budget.
enum class ClearanceResult {clear,blocked,unresolved};
struct ArticulationClearance {
    std::size_t clear_pairs{},blocked_pairs{},unresolved_pairs{},evaluations{};
    bool budget_limited{},depth_limited{};
    std::set<PartId> blocked_wheels,unresolved_wheels;
    std::set<std::pair<PartId,PartId>> blocked_parts,blocked_wheel_parts,unresolved_parts,unresolved_wheel_parts;
    std::set<std::pair<std::size_t,std::size_t>> blocked_groups,unresolved_groups;
};
struct ClearanceShape {
    std::size_t group{};
    Box envelope;
    const WheelState* wheel{};
};
// Upper bound for point travel in an ancestor's angular interval.
// The chain of pivot-to-pivot distances bounds the radius in ALL poses,
// including independently rotated descendants. Arc length bounds chord.
inline std::vector<double> travel_motion_radii(const std::vector<TravelJoint>& joints,
        const std::vector<std::size_t>& path,const Box& shape,std::size_t shared){
    std::vector<double> result(joints.size());
    auto center=shape.center;double reach=norm(shape.half);
    for(std::size_t i=path.size();i>shared;--i){
        const auto k=path[i-1];const auto& j=joints[k];
        reach+=norm(center-j.pivot);center=j.pivot;
        result[k]=reach*j.limit;
    }
    return result;
}
// Fixed separating axis at midpoint remains separating if its gap exceeds
// the sum of the two maximum point displacements. SAT with enclosing boxes
// is conservative for the entire swept prism, including tire compression.
template<class Movement>
inline bool interval_separated_projected(const Box& a,const Box& b,Movement movement){
    const auto delta=b.center-a.center;
    return !separating_axes(a,b,[&](Vec3 axis){
        const auto length=norm(axis);if(length<1e-9)return true;
        axis=axis/length;
        return std::abs(dot(delta,axis))-radius(a,axis)-radius(b,axis)<=movement(axis)+1e-8;
    });
}
inline bool interval_separated(const Box& a,const Box& b,double movement){
    return interval_separated_projected(a,b,[&](Vec3){return movement;});
}
// Shared ancestors are fixed at neutral for this relative-motion proof.
// A joint axis is invariant if all remaining ancestors on its path have
// exactly parallel axes. Rotation displaces points only perpendicular to
// such a fixed axis. The other joints keep the full isotropic bound.
inline void travel_invariant_axes(const std::vector<TravelJoint>& joints,const std::vector<std::size_t>& path,
        std::size_t shared,std::vector<bool>& invariant){
    for(std::size_t i=shared;i<path.size();++i){
        const auto k=path[i];
        invariant[k]=true;
        for(std::size_t j=shared;j<i;++j)
            if(norm(cross(joints[k].axis,joints[path[j]].axis))!=0){invariant[k]=false;break;}
    }
}
inline double projected_travel_motion(Vec3 axis,const std::vector<TravelJoint>& joints,
        const std::vector<double>& weights,const std::vector<double>& half,const std::vector<bool>& invariant){
    double movement=0;
    for(std::size_t i=0;i<joints.size();++i){
        const auto factor=invariant[i]?std::min(1.0,norm(cross(axis,joints[i].axis))+1e-12):1.0;
        movement+=weights[i]*half[i]*factor;
    }
    return movement;
}
inline bool exact_travel_overlap(const ClearanceShape& a,const ClearanceShape& b,
        const std::vector<TravelTransform>& pose){
    const auto solid=pose[b.group].shape(b.envelope);
    if(!a.wheel){
        const auto hit=intersect(pose[a.group].shape(a.envelope),solid);
        return hit&&hit->depth>1e-6;
    }
    const auto& w=*a.wheel;const auto& transform=pose[a.group];
    const auto up=rotate(transform.rotation,{0,1,0}),forward=rotate(transform.rotation,{0,0,1});
    auto first=tire_shape(transform.point(w.mount)-up*(w.rest-w.travel),up,forward,w.radius);
    if(!first)return false; // validated geometry; no proof is made from this alone
    auto last=*first;const auto delta=up*(-2*w.travel);last.center=last.center+delta;
    if(!overlaps(unite(bounds(*first),bounds(last)),bounds(solid)))return false;
    const auto start=intersect_narrow(*first,solid),end=intersect_narrow(last,solid);
    return (start&&start->depth>1e-6)||(end&&end->depth>1e-6)||
           (w.travel>0&&bool(sweep(*first,solid,delta,{})));
}
inline std::optional<ArticulationClearance> scan_articulation_clearance(const ArticulationGeometry& g,
        std::size_t budget=50000,unsigned max_depth=10){
    if(g.joints.empty()||g.groups>60||g.solids.size()>1024||g.wheels.size()>256||max_depth>16||
       !travel_pose_fraction(g.groups,g.root,g.joints,std::vector<double>(g.joints.size())))return std::nullopt;
    const auto n=g.joints.size();
    std::vector<std::vector<std::size_t>> paths(g.groups);
    for(std::size_t i=0;i<n;++i){
        const auto& joint=g.joints[i];
        paths[joint.child]=paths[joint.parent];paths[joint.child].push_back(i);
    }
    const auto valid_box=[](const Box& b){
        return finite(b.center)&&finite(b.half)&&b.half.x>0&&b.half.y>0&&b.half.z>0&&
            std::all_of(b.axes.begin(),b.axes.end(),[](auto axis){return finite(axis)&&std::abs(norm(axis)-1)<1e-6;})&&
            std::abs(dot(b.axes[0],b.axes[1]))<1e-6&&std::abs(dot(b.axes[0],b.axes[2]))<1e-6&&
            std::abs(dot(b.axes[1],b.axes[2]))<1e-6;
    };
    for(const auto& solid:g.solids)if(solid.group>=g.groups||!valid_box(solid.shape))return std::nullopt;
    for(const auto& item:g.wheels){
        const auto& w=item.wheel;
        if(item.group>=g.groups||!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.travel)||
           w.travel<0||w.rest<w.travel||!std::isfinite(w.radius)||w.radius<=0||w.radius>2)return std::nullopt;
        if(!tire_shape(w.mount-Vec3{0,w.rest,0},{0,1,0},{0,0,1},w.radius))return std::nullopt;
    }
    ArticulationClearance report;
    std::set<std::pair<PartId,PartId>> mates;
    for(const auto& joint:g.joints)mates.emplace(std::min(joint.base,joint.head),std::max(joint.base,joint.head));
    const auto check_pair=[&](const ClearanceShape& a,const ClearanceShape& b){
        if(report.evaluations>=budget){report.budget_limited=true;return ClearanceResult::unresolved;}
        const auto& ap=paths[a.group];const auto& bp=paths[b.group];
        std::size_t shared=0;
        while(shared<ap.size()&&shared<bp.size()&&ap[shared]==bp[shared])++shared;
        // Common ancestor rotations are rigid motion of BOTH shapes and
        // cannot change their overlap; set those angles to zero.
        auto weights=travel_motion_radii(g.joints,ap,a.envelope,shared);
        const auto other=travel_motion_radii(g.joints,bp,b.envelope,shared);
        std::vector<double> center(n),half(n);
        std::vector<bool> invariant(n);
        travel_invariant_axes(g.joints,ap,shared,invariant);
        travel_invariant_axes(g.joints,bp,shared,invariant);
        for(std::size_t i=0;i<n;++i){weights[i]+=other[i];if(weights[i]>0)half[i]=1;}
        const auto visit=[&](auto&& self,unsigned depth)->ClearanceResult{
            if(report.evaluations>=budget){report.budget_limited=true;return ClearanceResult::unresolved;}
            ++report.evaluations;
            const auto pose=travel_pose_fraction(g.groups,g.root,g.joints,center);
            if(!pose)return ClearanceResult::unresolved;
            if(exact_travel_overlap(a,b,*pose))return ClearanceResult::blocked;
            double largest=0;std::size_t split=0;
            for(std::size_t i=0;i<n;++i){
                const auto term=weights[i]*half[i];
                if(term>largest){largest=term;split=i;}
            }
            if(largest==0)return ClearanceResult::clear; // constant relative pose
            if(interval_separated_projected((*pose)[a.group].shape(a.envelope),(*pose)[b.group].shape(b.envelope),
                [&](Vec3 axis){return projected_travel_motion(axis,g.joints,weights,half,invariant);}))
                return ClearanceResult::clear;
            if(depth==max_depth){report.depth_limited=true;return ClearanceResult::unresolved;}
            const auto old_center=center[split],old_half=half[split];
            half[split]=old_half*0.5;center[split]=old_center-half[split];
            const auto low=self(self,depth+1);
            auto high=ClearanceResult::unresolved;
            if(low!=ClearanceResult::blocked){
                center[split]=old_center+half[split];high=self(self,depth+1);
            }
            center[split]=old_center;half[split]=old_half;
            if(low==ClearanceResult::blocked||high==ClearanceResult::blocked)return ClearanceResult::blocked;
            return low==ClearanceResult::clear&&high==ClearanceResult::clear?ClearanceResult::clear:ClearanceResult::unresolved;
        };
        return visit(visit,0);
    };
    const auto count=[&](ClearanceResult result){
        if(result==ClearanceResult::clear)++report.clear_pairs;
        else if(result==ClearanceResult::blocked)++report.blocked_pairs;
        else ++report.unresolved_pairs;
    };
    for(std::size_t i=0;i<g.solids.size();++i)for(std::size_t k=i+1;k<g.solids.size();++k){
        const auto& a=g.solids[i];const auto& b=g.solids[k];
        if(a.group==b.group||(a.part&&b.part&&mates.contains({std::min(a.part,b.part),std::max(a.part,b.part)})))continue;
        const auto result=check_pair({a.group,a.shape,nullptr},{b.group,b.shape,nullptr});count(result);
        const auto group=std::minmax(a.group,b.group);
        if(result==ClearanceResult::blocked){
            report.blocked_groups.emplace(group.first,group.second);
            if(a.part&&b.part)report.blocked_parts.emplace(std::min(a.part,b.part),std::max(a.part,b.part));
        }else if(result==ClearanceResult::unresolved){
            report.unresolved_groups.emplace(group.first,group.second);
            if(a.part&&b.part)report.unresolved_parts.emplace(std::min(a.part,b.part),std::max(a.part,b.part));
        }
    }
    for(const auto& item:g.wheels){
        const auto& w=item.wheel;
        const Box envelope{w.mount-Vec3{0,w.rest,0},{tire_half_width,w.radius+w.travel,w.radius}};
        for(const auto& solid:g.solids){
            const auto result=check_pair({item.group,envelope,&w},{solid.group,solid.shape,nullptr});count(result);
            if(result==ClearanceResult::blocked){
                report.blocked_wheels.insert(w.id);
                if(solid.part)report.blocked_wheel_parts.emplace(w.id,solid.part);
            }
            else if(result==ClearanceResult::unresolved){
                report.unresolved_wheels.insert(w.id);
                if(solid.part)report.unresolved_wheel_parts.emplace(w.id,solid.part);
            }
        }
    }
    return report;
}
}
