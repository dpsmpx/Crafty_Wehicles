#pragma once
#include "scene_wheel_contact.h"
#include "map_objects.h"
#include "logic_runtime.h"
#include "transmission.h"
#include "fracture.h"
#include "frame_fracture.h"
#include "frame_multi.h"
#include "thermal_runtime.h"
#include "combat_pulse.h"
namespace cv::physics {
struct DriverInput {double throttle{},steer{};bool brake{};};
// Progressive bump stop supplements the existing linear spring only
// below its mechanical minimum travel. Keep the same bounded load budget.
inline double suspension_bump(double length,double rest,double travel){
    return std::max(0.0,rest-travel-length);
}
inline double suspension_load(double length,double rest,double travel,double spring,double damping,double speed,double max_force){
    const double bump=suspension_bump(length,rest,travel);
    const double progress=std::min(1.0,bump/std::max(0.01,travel));
    return std::clamp(spring*(rest-length)+spring*bump*progress-damping*speed,0.0,max_force);
}
// Implicit local damping for a compliant normal contact. Freeze the spring
// geometry for this tick and evaluate the damper at speed + dt*inverse*F.
// Clamp only after solving the scalar response, preserving the original
// unilateral force cap. Other forces and other contacts are not integrated
// in this local prediction.
inline double suspension_implicit_load(double length,double rest,double travel,double spring,double damping,
                                       double speed,double max_force,double inverse,double dt){
    const double bump=suspension_bump(length,rest,travel);
    const double progress=std::min(1.0,bump/std::max(0.01,travel));
    const double elastic=spring*(rest-length)+spring*bump*progress;
    return std::clamp((elastic-damping*speed)/(1+damping*dt*inverse),0.0,max_force);
}
// Same local velocity feedback for a discrete sidewall compression.
inline double tire_side_implicit_load(double depth,double spring,double damping,double speed,
                                      double max_force,double inverse,double dt){
    return std::clamp((spring*2*depth-damping*speed)/(1+damping*dt*inverse),0.0,max_force);
}
// Speculative contact limits the isolated normal closing speed to the
// fraction that fits the remaining gap over this tick. The force cap is
// retained; saturation, other forces and rotation can still cause overlap.
inline double tire_predictive_side_load(double speed,double fraction,double inverse,double dt,double max_force){
    return std::clamp(std::max(0.0,-speed)*(1-std::clamp(fraction,0.0,1.0))/(inverse*dt),0.0,max_force);
}
// Rotational tire: a scalar wheel angular DOF with a bounded contact
// impulse. Inertia is a reduced disc approximation; the body already
// includes wheel mass. This is not a finite-cylinder contact solver.
inline double tire_free_spin(double omega,double drive,double radius,double inertia,double brake_torque,double dt){
    const double next=omega+drive*radius*dt/inertia;
    const double brake_step=std::max(0.0,brake_torque)*dt/inertia;
    return std::clamp(next-std::clamp(next,-brake_step,brake_step),-300.0,300.0);
}
// Spend one bounded angular impulse budget across pre-contact braking
// and the subsequent tire reaction. Static braking can oppose either sign,
// but never creates spin or reverses the current wheel rotation.
inline double tire_apply_brake(double omega,double inertia,double& budget){
    const double required=std::abs(omega)*inertia;
    if(budget>=required){budget-=required;return 0;}
    const double remaining=omega-std::copysign(budget/inertia,omega);
    budget=0;
    return remaining;
}
// Rolling loss is a dissipative axle torque, not a contact impulse
// that could accelerate the wheel while slowing its chassis.
inline double tire_rolling_loss(double omega,double radius,double inertia,double mass_share,double drag,double dt){
    const double torque=std::max(0.0,drag)*mass_share*std::abs(omega)*radius*radius;
    const double step=torque*dt/inertia;
    return omega-std::clamp(omega,-step,step);
}
// Preserve the nominal rolling-loss calibration at load=mass_share*g,
// but use the measured compressive normal load instead of design mass.
// An unloaded tread, even if geometrically touching, dissipates no spin.
inline double tire_loaded_rolling_loss(double omega,double radius,double inertia,double normal_load,double drag,double dt){
    return tire_rolling_loss(omega,radius,inertia,std::max(0.0,normal_load)/9.81,drag,dt);
}
// The point response includes both translation and rotation. Allocate
// each tire its chassis mass fraction and conservatively share a dynamic
// support's response across this vehicle's possible wheel contacts.
// This remains a simultaneous force approximation, not a coupled solver.
inline double tire_point_inverse_mass(const Body& chassis,const Body* support,Vec3 point,Vec3 direction,
                                      double mass_share,std::size_t possible_contacts){
    const double fraction=std::min(1.0,mass_share*chassis.inverse_mass());
    const double chassis_response=std::max(1/mass_share,chassis.point_inverse_mass(point,direction)/fraction);
    const double support_response=support?support->point_inverse_mass(point,direction)*static_cast<double>(possible_contacts):0;
    return chassis_response+support_response;
}
inline double tire_contact_request(double omega,double speed,double radius,double inertia,double point_inverse_mass,double dt){
    // Solve relative rim/ground speed prior to the combined friction limit.
    return (omega*radius-speed)/(dt*(radius*radius/inertia+point_inverse_mass));
}
// Local two-axis effective mass. Polarization of the point response
// recovers the off-diagonal term for orthonormal contact tangents.
inline double tire_cross_inverse_mass(const Body& chassis,const Body* support,Vec3 point,
                                     Vec3 heading,Vec3 lateral,double mass_share,std::size_t possible_contacts,
                                     double longitudinal_inverse,double lateral_inverse){
    const auto diagonal=(heading+lateral)/std::sqrt(2.0);
    return tire_point_inverse_mass(chassis,support,point,diagonal,mass_share,possible_contacts)
        -0.5*(longitudinal_inverse+lateral_inverse);
}
struct TireTangentialForce {double longitudinal{},lateral{};};
// One relaxed coordinate-descent sweep and a longitudinal refinement.
// Each coordinate update reduces the local quadratic slip energy for an
// SPD response. The existing radial friction-circle projection scales the
// resulting impulse toward zero, preserving that energy bound. This is
// still a local approximation, not a simultaneous multi-wheel solve.
inline TireTangentialForce tire_tangent_request(double slip,double lateral_speed,double longitudinal_inverse,
                                                double lateral_inverse,double cross_inverse,double dt){
    const double bound=0.999*std::sqrt(longitudinal_inverse*lateral_inverse);
    const double coupled=std::clamp(cross_inverse,-bound,bound);
    double longitudinal=slip/longitudinal_inverse;
    const double lateral=0.22*(-lateral_speed-coupled*longitudinal)/lateral_inverse;
    longitudinal=(slip-coupled*lateral)/longitudinal_inverse;
    return {longitudinal/dt,lateral/dt};
}
// With the wheel already stationary, the remaining brake impulse may
// hold it locked. Beyond that capacity the rim responds with its inertia.
// This is the minimizer of the local longitudinal kinetic-energy change
// for a fixed lateral impulse and a bounded opposing brake impulse.
inline double tire_locked_longitudinal(double rhs,double inverse,double radius,double inertia,double brake_budget){
    const double lock_limit=brake_budget/radius;
    const double locked=rhs/inverse;
    if(std::abs(locked)<=lock_limit)return locked;
    return (rhs+std::copysign(brake_budget*radius/inertia,rhs))/(inverse+radius*radius/inertia);
}
inline TireTangentialForce tire_locked_tangent_request(double slip,double lateral_speed,double longitudinal_inverse,
                                                       double lateral_inverse,double cross_inverse,double radius,
                                                       double inertia,double brake_budget,double dt){
    const double bound=0.999*std::sqrt(longitudinal_inverse*lateral_inverse);
    const double coupled=std::clamp(cross_inverse,-bound,bound);
    double longitudinal=tire_locked_longitudinal(slip,longitudinal_inverse,radius,inertia,brake_budget);
    const double lateral=0.22*(-lateral_speed-coupled*longitudinal)/lateral_inverse;
    longitudinal=tire_locked_longitudinal(slip-coupled*lateral,longitudinal_inverse,radius,inertia,brake_budget);
    return {longitudinal/dt,lateral/dt};
}
inline double tire_reaction(double omega,double force,double radius,double inertia,double dt){
    return std::clamp(omega-force*radius*dt/inertia,-300.0,300.0);
}
} // namespace cv::physics
