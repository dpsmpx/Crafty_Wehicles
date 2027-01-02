#pragma once
#include "vehicle_tire_forces.h"
#include "energy_runtime.h"
#include "combat_pulse.h"
#include "physics_ids.h"
namespace cv::physics {
struct WheelState {
    runtime::Id id{};
    BodyId owner{},support_body{};
    double mass_share{};
    Vec3 mount{},center{},attachment{};
    bool attached{},explicit_hub{},physical_steering{};
    double radius=domain::wheel_radius,rest{},travel{},spring{},damping{},max_force{},grip{},steer_factor{},drive{},brake{};
    bool offroad{},steering{},driven{},contact{};
    double angle{},compression{},load{},longitudinal{},lateral{},rotation{};
    double drive_request{}; // signed force before combined tire friction limit
    double longitudinal_speed{},lateral_speed{},friction_utilization{};
    bool grip_limited{};
    double bump_penetration{};
    double inertia=1,angular_speed{},slip_speed{},slip_ratio{};
    double suspension_length{},previous_length{},previous_angle{},previous_rotation{};
    Surface surface=Surface::asphalt;
    Vec3 normal{0,1,0};
    bool side_contact{};
    double side_penetration{},side_load{};
};
struct AxleLoad {
    BodyId owner{};
    double z{},load{},left{},right{},center{};
    unsigned wheels{},grounded{},bottomed{},limited{};
};
// Snapshot of the last physics step. Separate rigid bodies even when
// their design coordinates share an axle; no prediction of static balance.
inline std::vector<AxleLoad> axle_loads(const std::vector<WheelState>& wheels){
    std::map<std::pair<BodyId,double>,AxleLoad> groups;
    for(const auto& w:wheels){
        auto& a=groups[{w.owner,w.mount.z}];
        a.owner=w.owner;a.z=w.mount.z;++a.wheels;
        if(!w.contact)continue;
        ++a.grounded;a.load+=w.load;
        if(w.mount.x<0)a.left+=w.load;else if(w.mount.x>0)a.right+=w.load;else a.center+=w.load;
        a.bottomed+=w.bump_penetration>1e-8;a.limited+=w.grip_limited;
    }
    std::vector<AxleLoad> out;out.reserve(groups.size());
    for(const auto& [key,value]:groups){(void)key;out.push_back(value);}
    return out;
}
struct WinchTelemetry {
    PartId part{};
    BodyId cargo{};
    bool attached{};
    double length{},target{},force{},power{};
};
struct GripTelemetry {PartId part{};BodyId cargo{};bool attached{},queued{};double power{};};
struct MechanismTelemetry {PartId part{};JointKind kind{};double low{},high{},position{},target{};bool automatic{};double load{},work{},braking{},energy{};};
struct WeaponTelemetry {
    PartId part{};unsigned group{},loaded{},reserve{};double cooldown{},reload{},aim{};bool powered{},turret{},available{};
};
struct VehicleReport {
    StepReport chassis;
    WorldReport world;
    std::size_t grounded{};
    double motor_force{},requested_energy{},delivered_energy{},speed{};
    int gear=5;
    double heat{};
    std::size_t overheated{},damage_events{},pulses{},pulse_hits{},pulse_activations{};
    std::vector<PulseTrace> pulse_events;
    std::size_t damaging_hits{}; // Outgoing hits accepted by another vehicle, excluding props.
};
} // namespace cv::physics
