#pragma once
#include "collision.h"
#include "actuator_joint.h"
#include <chrono>
namespace cv::physics {
using BodyId=std::uint32_t;
struct Pin {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double max_impulse=1e6;
    bool broken=false;
    Vec3 accumulated{};
};
struct Rope {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double length{},max_impulse{},tension_impulse{};
    bool broken=false;
    double max_force{},break_force{}; // zero denotes legacy impulse limit
};
struct Spring {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double rest{},stiffness{},damping{},max_force{},break_force{};
    double impulse{},force{};
    bool broken=false;
};
struct JointBinding {
    bool actuator{};
    std::size_t index{};
    BodyId a{},b{};
    bool broken{};
};
struct WorldMerge {std::map<BodyId,BodyId> ids;std::size_t pin{},actuator{},rope{},spring{};};
struct FlexBinding {bool rope{};std::size_t index{};BodyId a{},b{};};
struct Impact {BodyId a{},b{};Vec3 point{};double speed{},impulse{};double severity()const{return std::max(0.0,speed-4)*impulse;}};
struct PlatformMotion {Vec3 travel{};double period{};};
inline bool valid_motion(const PlatformMotion& m){
    return finite(m.travel)&&std::isfinite(m.period)&&m.period>=2&&m.period<=120&&norm(m.travel)>=0.1&&norm(m.travel)<=30&&norm(m.travel)*std::acos(-1.0)/m.period<=2;
}
struct WorldReport {std::size_t broad_pairs{},box_tests{},contacts{},broken_pins{},broken_actuators{},broken_ropes{},broken_springs{};double max_depth{},normal_impulse{};std::map<BodyId,StepReport> ground_reports;std::vector<Impact> impacts;std::size_t sleeping{},skipped_integrations{},sweep_tests{},ccd_contacts{},sweep_broad_checks{},static_sleeping{},solver_passes{},sleeping_groups{},group_sleeping{},group_wakes{},angular_ccd{},angular_probes{},angular_exhausted{},shape_aabb_checks{},swept_shape_checks{},static_cache_hits{},static_cache_misses{},index_rebuilds{},index_refits{},swept_index_builds{};double integrate_ms{},ccd_ms{},contacts_ms{},solve_ms{},total_ms{};};
// Tick-local collision proxy: an already predicted wheel side hit against
// a static, prescribed-motion or unlinked dynamic obstacle.
// The wheel is rigidly carried for this CCD pass,
// not inserted into the chassis mass or ordinary collision geometry.
struct WheelSideSweep {BodyId owner{},obstacle{};Box initial;};
} // namespace cv::physics
