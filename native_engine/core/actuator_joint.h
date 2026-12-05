#pragma once
#include "rigid_body.h"
#include <utility>
#include <limits>
namespace cv::physics {
enum class JointKind {hinge,slider,fixed};
struct Actuator {
    std::uint32_t a{},b{};
    JointKind kind{};
    Vec3 local_a{},local_b{},axis_a{},side_a{};
    Quat rest{};
    double low{},high{},target{},speed=1,force=1000,power=0,break_impulse=1e6;
    double motor_impulse{},limit_impulse{};
    // Per-tick gross positive and dissipated motor-row work, in joules.
    // Unlimited by default for direct World fixtures; vehicles supply a budget.
    double motor_work{},brake_work{},work_budget=std::numeric_limits<double>::infinity();
    Vec3 linear_impulse{},angular_impulse{};
    bool broken=false;
};
inline Vec3 rotation_error(const Body& a,const Body& b,const Actuator& j){
    auto q=conjugate(a.pose().rotation)*b.pose().rotation*conjugate(j.rest);
    if(q.w<0)q={-q.w,-q.x,-q.y,-q.z};
    Vec3 v{q.x,q.y,q.z};
    double len=norm(v);
    return len<1e-10?v*2:v*(2*std::atan2(len,q.w)/len);
}
inline double joint_position(const Body& a,const Body& b,const Actuator& j){
    if(j.kind==JointKind::fixed)return 0;
    if(j.kind==JointKind::slider)return dot(b.point_from_local(j.local_b)-a.point_from_local(j.local_a),rotate(a.pose().rotation,j.axis_a));
    auto q=conjugate(a.pose().rotation)*b.pose().rotation*conjugate(j.rest);
    return std::remainder(2*std::atan2(dot({q.x,q.y,q.z},j.axis_a),q.w),2*std::acos(-1.0));
}
// Inside the range, allow only the travel remaining until each stop
// during the next tick. Outside, request bounded inward correction.
inline std::pair<double,double> actuator_limit_velocity(double position,double low,double high,double dt){
    const auto allowed=[dt](double gap){
        return gap>=0?gap/dt:std::max(-3.0,0.2*gap/dt);
    };
    return {-allowed(position-low),allowed(high-position)};
}
// For an impulse p on a row with inverse effective mass k, the exact
// change in kinetic energy at that row is p*(v + k*p/2).
inline double actuator_impulse_work(double impulse,double velocity,double inverse_mass){
    return impulse*(velocity+0.5*inverse_mass*impulse);
}
inline double actuator_energy_limited_impulse(double impulse,double velocity,double inverse_mass,double budget){
    if(impulse==0||actuator_impulse_work(impulse,velocity,inverse_mass)<=budget)return impulse;
    const double sign=impulse<0?-1.0:1.0, along=sign*velocity;
    const double root=std::sqrt(along*along+2*inverse_mass*budget);
    const double allowed=along>=0?(root+along>0?2*budget/(root+along):0):(root-along)/inverse_mass;
    return sign*std::min(std::abs(impulse),allowed);
}
inline double actuator_demand(double position,double target,double speed,double previous_load){
    if(std::abs(target-position)>0.01*speed)return 1;
    return 0.1+0.9*std::clamp(previous_load,0.0,1.0);
}
// Game catalog energy is abstract; explicit calibration, not measured
// electrical hardware efficiency. No regeneration is credited.
inline constexpr double actuator_joules_per_energy=800;
// Preserve the passive stop strength check and additionally bound the motor
// and combined reaction on its free axis. Linear and angular impulses have
// different units and must never be added to one another.
inline bool actuator_axis_overload(const Actuator& joint,Vec3 axis,bool angular,double motor,double limit){
    const auto structural=angular?joint.angular_impulse:joint.linear_impulse;
    return std::abs(motor)>joint.break_impulse||
        norm(structural+axis*limit)>joint.break_impulse||
        norm(structural+axis*(motor+limit))>joint.break_impulse;
}
inline void solve_actuator(Body& a,Body& b,Actuator& j,double dt){
    if(j.broken)return;
    const auto pa=a.point_from_local(j.local_a),pb=b.point_from_local(j.local_b),error=pb-pa;
    const auto axis=rotate(a.pose().rotation,j.axis_a),side=rotate(a.pose().rotation,j.side_a),other=cross(axis,side);
    const auto angular_error=rotate(a.pose().rotation,rotation_error(a,b,j));
    const auto row=[&](Vec3 n,bool angular,double desired,bool motor){
        if(j.broken)return;
        const double k=angular?a.angular_inverse_mass(n)+b.angular_inverse_mass(n):a.point_inverse_mass(pa,n)+b.point_inverse_mass(pb,n);
        if(k<=1e-12)return;
        const auto relative=angular?b.angular_velocity()-a.angular_velocity():b.point_velocity(pb)-a.point_velocity(pa);
        double value=(desired-dot(relative,n))/k;
        if(motor){
            const double cap=j.force*j.power*dt;
            const double next=std::clamp(j.motor_impulse+value,-cap,cap);
            const double velocity=dot(relative,n);
            value=actuator_energy_limited_impulse(next-j.motor_impulse,velocity,k,std::max(0.0,j.work_budget-j.motor_work));
            const double actual_motor=j.motor_impulse+value;
            // Do not debit work or apply the rejected increment if it
            // exceeds the connection strength. Earlier impulses remain.
            if(actuator_axis_overload(j,n,angular,actual_motor,j.limit_impulse)){j.broken=true;return;}
            const double work=actuator_impulse_work(value,velocity,k);
            j.motor_work+=std::max(0.0,work);j.brake_work+=std::max(0.0,-work);
            j.motor_impulse=actual_motor;
        }else{
            auto& total=angular?j.angular_impulse:j.linear_impulse;
            const auto next=total+n*value;
            if(norm(next)>j.break_impulse){j.broken=true;return;}
            total=next;
        }
        const auto impulse=n*value;
        if(angular){a.add_angular_impulse(impulse*(-1));b.add_angular_impulse(impulse);}
        else{a.add_impulse(impulse*(-1),pa);b.add_impulse(impulse,pb);}
    };
    const auto bias=[dt](double e){return std::clamp(-0.2*e/dt,-3.0,3.0);};
    for(auto n:{side,other}){
        row(n,false,bias(dot(error,n)),false);
        row(n,true,bias(dot(angular_error,n)),false);
    }
    if(j.kind==JointKind::fixed){
        row(axis,false,bias(dot(error,axis)),false);
        row(axis,true,bias(dot(angular_error,axis)),false);
        return;
    }
    const bool hinge=j.kind==JointKind::hinge;
    if(hinge)row(axis,false,bias(dot(error,axis)),false);
    else row(axis,true,bias(dot(angular_error,axis)),false);
    const double position=joint_position(a,b,j);
    const auto [lower,upper]=actuator_limit_velocity(position,j.low,j.high,dt);
    const double outside=position-std::clamp(position,j.low,j.high);
    if(std::abs(outside)<=1e-4&&j.power>0){
        const double desired=std::clamp(std::clamp((j.target-position)*8,-j.speed,j.speed),lower,upper);
        row(axis,hinge,desired,true);
    }
    // A separate projected limit row, not a bilateral motor or brake.
    // Remove this row's previous impulse when computing the free speed,
    // allowing it to release as other rows/contacts change the velocity.
    const double k=hinge?a.angular_inverse_mass(axis)+b.angular_inverse_mass(axis):
        a.point_inverse_mass(pa,axis)+b.point_inverse_mass(pb,axis);
    if(j.broken||k<=1e-12)return;
    const auto relative=hinge?b.angular_velocity()-a.angular_velocity():b.point_velocity(pb)-a.point_velocity(pa);
    const double free=dot(relative,axis)-k*j.limit_impulse;
    const double next=(std::clamp(free,lower,upper)-free)/k;
    if(actuator_axis_overload(j,axis,hinge,j.motor_impulse,next)){j.broken=true;return;}
    const auto impulse=axis*(next-j.limit_impulse);
    j.limit_impulse=next;
    if(hinge){a.add_angular_impulse(impulse*(-1));b.add_angular_impulse(impulse);}
    else{a.add_impulse(impulse*(-1),pa);b.add_impulse(impulse,pb);}
}
} // namespace cv::physics
