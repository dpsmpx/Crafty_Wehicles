#pragma once
#include "vehicle_model.h"
#include <string_view>

namespace cv::domain {
using vehicle::Cell;
using vehicle::Rotation;
using vehicle::Vec3;
enum Flag : unsigned { wheel=1u, drive=2u, steer=4u, offroad=8u, electric=16u, weapon=32u, turret=64u, freight=128u, coupler=256u, wheel_mount=512u };
struct Spec {
    std::string_view id, name;
    Cell size;
    double mass, durability;
    Vec3 color;
    unsigned flags;
    double power, armor, capacity, generation, draw, damage, cooldown, range, magazine, reserve, reload;
    std::string_view actuator, equipment, logic;
    double actuator_force, actuator_speed, actuator_range;
    constexpr bool has(Flag f) const { return (flags & f)!=0; }
};
// Snapshot of scripts/domain/catalog.gd at the native migration base.
// Stable string identifiers are part of the persisted schema; array position is not.
inline constexpr std::array<Spec,78> specs{{
    {"block", "Block", {1,1,1}, 22.0, 60, {0.23, 0.53, 0.65}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"cab", "Cab", {1,1,1}, 35.0, 140, {0.95, 0.68, 0.22}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"motor", "Motor", {1,1,1}, 45.0, 67.5, {0.67, 0.32, 0.19}, 0, 650.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_drive", "Drive wheel", {1,1,1}, 9.0, 65, {0.12, 0.15, 0.18}, Flag::wheel | Flag::drive, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_steer", "Steer wheel", {1,1,1}, 9.0, 65, {0.16, 0.19, 0.22}, Flag::wheel | Flag::steer, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_free", "Free wheel", {1,1,1}, 9.0, 65, {0.2, 0.22, 0.25}, Flag::wheel, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"armor", "Armor", {1,1,1}, 65.0, 180, {0.37, 0.43, 0.38}, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"pulse", "Pulse", {1,1,1}, 28.0, 60, {0.53, 0.28, 0.67}, Flag::weapon, 0, 0, 0, 0, 0, 25, 0.45, 45.0, 8, 40, 1.6, "", "", "", 1, 1, 1},
    {"cargo", "Cargo", {1,1,1}, 100.0, 60, {0.83, 0.55, 0.20}, Flag::freight, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"coupler", "Coupler", {1,1,1}, 16.0, 100, {0.53, 0.58, 0.61}, Flag::coupler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"beam_2", "Beam 2", {1,1,2}, 40.0, 60, {0.24, 0.50, 0.60}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"beam_3", "Beam 3", {1,1,3}, 57.0, 85.5, {0.24, 0.50, 0.60}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"platform", "Platform", {3,1,2}, 72.0, 108, {0.40, 0.48, 0.52}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"pillar", "Pillar", {1,2,1}, 36.0, 60, {0.35, 0.56, 0.63}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"armor_long", "Long armor", {1,1,2}, 110.0, 260, {0.37, 0.43, 0.38}, 0, 0, 180, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"trailer_hitch", "Trailer hitch", {1,1,1}, 18.0, 100, {0.65, 0.48, 0.24}, Flag::coupler, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"rapid", "Rapid", {1,1,1}, 22.0, 60, {0.27, 0.46, 0.56}, Flag::weapon, 0, 0, 0, 0, 0, 9, 0.15, 32.0, 18, 72, 1.8, "", "", "", 1, 1, 1},
    {"heavy_pulse", "Heavy pulse", {1,1,1}, 65.0, 97.5, {0.56, 0.25, 0.34}, Flag::weapon, 0, 0, 0, 0, 0, 55, 1.2, 55.0, 3, 15, 2.5, "", "", "", 1, 1, 1},
    {"turret", "Turret", {1,1,1}, 48.0, 72, {0.48, 0.35, 0.63}, Flag::weapon | Flag::turret, 0, 0, 0, 0, 0, 18, 0.55, 40.0, 10, 40, 1.7, "", "", "", 1, 1, 1},
    {"battery", "Battery", {1,1,1}, 32.0, 60, {0.24,0.64,0.40}, Flag::electric, 0, 0, 120.0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"generator", "Generator", {1,1,1}, 38.0, 60, {0.68,0.50,0.22}, Flag::electric, 0, 0, 0, 12.0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wire", "Wire", {1,1,1}, 4.0, 60, {0.78,0.39,0.18}, Flag::electric, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"switch", "Switch", {1,1,1}, 8.0, 60, {0.35,0.42,0.48}, Flag::electric, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"electric_motor", "Electric motor", {1,1,1}, 34.0, 60, {0.21,0.56,0.62}, Flag::electric, 850.0, 0, 0, 0, 20.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"lamp", "Lamp", {1,1,1}, 6.0, 60, {0.72,0.69,0.39}, Flag::electric, 0, 0, 0, 0, 2.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"servo", "Servo", {1,1,1}, 42.0, 63, {0.35,0.53,0.70}, Flag::electric, 0, 0, 0, 0, 8.0, 0, 0, 0, 0, 0, 0, "servo", "", "", 1, 1, 1.5707963267948966},
    {"piston", "Piston", {1,1,1}, 45.0, 67.5, {0.46,0.58,0.68}, Flag::electric, 0, 0, 0, 0, 10.0, 0, 0, 0, 0, 0, 0, "piston", "", "", 1, 1, 1},
    {"actuator_head", "Actuator head", {1,1,1}, 18.0, 60, {0.57,0.65,0.68}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"gripper", "Gripper", {1,1,1}, 24.0, 60, {0.66,0.52,0.30}, Flag::electric, 0, 0, 0, 0, 6.0, 0, 0, 0, 0, 0, 0, "", "gripper", "", 1, 1, 1},
    {"winch", "Winch", {1,1,1}, 28.0, 60, {0.45,0.52,0.58}, Flag::electric, 0, 0, 0, 0, 9.0, 0, 0, 0, 0, 0, 0, "", "winch", "", 1, 1, 1},
    {"sensor_distance", "Distance sensor", {1,1,1}, 5.0, 60, {0.28,0.65,0.69}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "distance", 1, 1, 1},
    {"sensor_speed", "Speed sensor", {1,1,1}, 5.0, 60, {0.28,0.65,0.69}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "speed", 1, 1, 1},
    {"sensor_tilt", "Tilt sensor", {1,1,1}, 5.0, 60, {0.28,0.65,0.69}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "tilt", 1, 1, 1},
    {"sensor_position", "Position sensor", {1,1,1}, 5.0, 60, {0.28,0.65,0.69}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "position", 1, 1, 1},
    {"logic_and", "AND gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "and", 1, 1, 1},
    {"logic_or", "OR gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "or", 1, 1, 1},
    {"logic_not", "NOT gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "not", 1, 1, 1},
    {"logic_compare", "Comparator", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "compare", 1, 1, 1},
    {"logic_timer", "Timer", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "timer", 1, 1, 1},
    {"logic_input", "Input controller", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "input", 1, 1, 1},
    {"light_block", "Light block", {1,1,1}, 12.0, 45, {0.63,0.72,0.74}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"reinforced_block", "Reinforced block", {1,1,1}, 38.0, 125, {0.30,0.37,0.42}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"beam_5", "Beam 5", {1,1,5}, 89.0, 133.5, {0.24,0.50,0.60}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"crossbeam_3", "Crossbeam 3", {3,1,1}, 52.0, 78, {0.32,0.53,0.58}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"motor_light", "Light motor", {1,1,1}, 26.0, 60, {0.72,0.43,0.24}, 0, 420.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"motor_heavy", "Heavy motor", {1,1,1}, 85.0, 127.5, {0.53,0.24,0.15}, 0, 1250.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_offroad_drive", "Off-road drive wheel", {1,1,1}, 15.0, 65, {0.18,0.18,0.15}, Flag::wheel | Flag::drive | Flag::offroad, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_offroad_steer", "Off-road steering wheel", {1,1,1}, 15.0, 65, {0.18,0.18,0.15}, Flag::wheel | Flag::steer | Flag::offroad, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"wheel_offroad_free", "Off-road free wheel", {1,1,1}, 15.0, 65, {0.18,0.18,0.15}, Flag::wheel | Flag::offroad, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"logic_xor", "XOR gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "xor", 1, 1, 1},
    {"logic_nand", "NAND gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "nand", 1, 1, 1},
    {"logic_nor", "NOR gate", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "nor", 1, 1, 1},
    {"logic_add", "Signal addition", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "add", 1, 1, 1},
    {"logic_subtract", "Signal subtraction", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "subtract", 1, 1, 1},
    {"logic_multiply", "Signal multiplication", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "multiply", 1, 1, 1},
    {"logic_min", "Signal minimum", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "min", 1, 1, 1},
    {"logic_max", "Signal maximum", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "max", 1, 1, 1},
    {"logic_latch", "Set/reset latch", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "latch", 1, 1, 1},
    {"logic_edge", "Rising edge detector", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "edge", 1, 1, 1},
    {"logic_constant", "Constant signal", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "constant", 1, 1, 1},
    {"sensor_charge", "Charge sensor", {1,1,1}, 5.0, 60, {0.46,0.40,0.68}, Flag::electric, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, "", "", "charge", 1, 1, 1},
    {"battery_light", "Light battery", {1,1,1}, 16.0, 60, {0.35,0.70,0.48}, Flag::electric, 0, 0, 50.0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"battery_large", "Large battery", {1,1,1}, 65.0, 97.5, {0.19,0.49,0.31}, Flag::electric, 0, 0, 300.0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"generator_heavy", "Heavy generator", {1,1,1}, 80.0, 120, {0.62,0.44,0.20}, Flag::electric, 0, 0, 0, 32.0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"electric_motor_light", "Light electric motor", {1,1,1}, 20.0, 60, {0.38,0.62,0.66}, Flag::electric, 450.0, 0, 0, 0, 9.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"electric_motor_heavy", "Heavy electric motor", {1,1,1}, 70.0, 105, {0.18,0.44,0.52}, Flag::electric, 1500.0, 0, 0, 0, 40.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"servo_heavy", "Heavy servo", {1,1,1}, 72.0, 108, {0.27,0.40,0.65}, Flag::electric, 0, 0, 0, 0, 16.0, 0, 0, 0, 0, 0, 0, "servo", "", "", 1.8, 0.8, 1.5707963267948966},
    {"piston_long", "Long-stroke piston", {1,1,1}, 65.0, 97.5, {0.37,0.55,0.63}, Flag::electric, 0, 0, 0, 0, 16.0, 0, 0, 0, 0, 0, 0, "piston", "", "", 1.25, 1, 1.5},
    {"radiator", "Powered radiator", {1,1,1}, 18.0, 60, {0.35,0.60,0.68}, Flag::electric, 0, 0, 0, 0, 2.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"axle_mount", "Drop axle mount", {1,1,1}, 14.0, 100, {0.43,0.47,0.52}, Flag::wheel_mount, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"suspension_mount", "Independent suspension mount", {1,1,1}, 18.0, 110, {0.48,0.51,0.56}, Flag::wheel_mount, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"paired_axle", "Paired axle crossmember", {3,1,1}, 48.0, 160, {0.42,0.48,0.54}, Flag::wheel_mount, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"suspension_hinge", "Passive suspension hinge", {1,1,1}, 18.0, 120, {0.38,0.48,0.57}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"suspension_carrier", "Suspension arm carrier", {1,1,1}, 12.0, 100, {0.49,0.57,0.63}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"suspension_arm", "Trailing suspension arm", {1,1,1}, 14.0, 130, {0.37,0.46,0.52}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"suspension_hub", "Wheel hub bearing", {1,1,1}, 10.0, 110, {0.50,0.53,0.57}, Flag::wheel_mount, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"steering_pivot", "Powered steering pivot", {1,1,1}, 20.0, 130, {0.35,0.48,0.62}, Flag::electric, 0, 0, 0, 0, 6.0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
    {"steering_knuckle", "Steering knuckle", {1,1,1}, 14.0, 125, {0.53,0.57,0.62}, Flag::wheel_mount, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", "", 1, 1, 1},
}};
// Build a sorted index at compile time. Keep the canonical array in
// its original order, including pointer identity used by model recipes.
inline constexpr auto spec_id_order=[]{
    std::array<std::size_t,specs.size()> order{};
    for(std::size_t i=0;i<order.size();++i){
        std::size_t j=i;
        while(j>0&&specs[i].id<specs[order[j-1]].id){
            order[j]=order[j-1];--j;
        }
        order[j]=i;
    }
    return order;
}();
static_assert([]{
    for(std::size_t i=1;i<spec_id_order.size();++i)
        if(!(specs[spec_id_order[i-1]].id<specs[spec_id_order[i]].id))return false;
    return true;
}(),"catalog identifiers must be unique");
inline constexpr const Spec* find_spec(std::string_view id) {
    // Preserve the cheap lookup for the three original building staples.
    for(std::size_t i=0;i<3;++i)if(specs[i].id==id)return &specs[i];
    std::size_t first=0,last=spec_id_order.size();
    while(first<last){
        const auto middle=first+(last-first)/2;
        const auto& spec=specs[spec_id_order[middle]];
        const int cmp=id.compare(spec.id);
        if(cmp==0)return &spec;
        if(cmp<0)last=middle;else first=middle+1;
    }
    return nullptr;
}
// Exact legacy basis order, including schema-1 yaw 0..3.
// Native prototype orientation numbers must not be used for imported designs.
constexpr auto legacy_rotations() {
    std::array<Rotation,24> a{};
    constexpr Cell up{0,1,0};
    constexpr std::array<Cell,6> forward{{{0,0,1},{1,0,0},{0,0,-1},{-1,0,0},{0,1,0},{0,-1,0}}};
    constexpr std::array<Cell,5> ups{{{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}}};
    std::size_t n=0;
    for (std::size_t i=0;i<4;++i) a[n++]={vehicle::cross(up,forward[i]),up,forward[i]};
    for (auto u:ups) for (auto f:forward) if (vehicle::dot(u,f)==0) a[n++]={vehicle::cross(u,f),u,f};
    return a;
}
inline constexpr auto bases=legacy_rotations();
// Preserve the canonical order without allocating a temporary vector.
template<class Emit>
inline void for_each_footprint(const Spec& s,Cell anchor,unsigned yaw,Emit&& emit){
    if(yaw>=bases.size()||!vehicle::inside(anchor))return;
    for(int x=-(s.size.x/2);x<=s.size.x/2;++x)
        for(int y=0;y<s.size.y;++y)for(int z=0;z<s.size.z;++z)
            emit(vehicle::add(anchor,vehicle::transform(bases[yaw],{x,y,z})));
}
// For the positive catalog dimensions, matches the centered X loop
// even for an even width. Used only after anchor/orientation validation.
inline constexpr std::size_t footprint_count(const Spec& s){
    return std::size_t(2*(s.size.x/2)+1)*std::size_t(s.size.y)*std::size_t(s.size.z);
}
inline std::vector<Cell> footprint(const Spec& s, Cell anchor, unsigned yaw) {
    std::vector<Cell> out;
    if(yaw>=bases.size()||!vehicle::inside(anchor))return out;
    if(s.size.x>0&&s.size.y>0&&s.size.z>0)out.reserve(footprint_count(s));
    for_each_footprint(s,anchor,yaw,[&](Cell cell){out.push_back(cell);});
    return out;
}
} // namespace cv::domain
