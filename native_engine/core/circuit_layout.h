#pragma once
#include "render_scene.h"
namespace cv::play {
using physics::Vec3;
struct CircuitGate {Vec3 center,forward;double half_width;};
inline constexpr std::array<CircuitGate,4> circuit_gates{{
    {{-17,1,0},{0,0,1},6},{{0,1,17},{1,0,0},6},
    {{17,1,0},{0,0,-1},6},{{0,1,-17},{-1,0,0},6}
}};
inline constexpr unsigned circuit_laps=3;
inline constexpr unsigned circuit_gate_count=static_cast<unsigned>(circuit_gates.size());
inline constexpr unsigned circuit_total=circuit_gate_count*circuit_laps;
inline constexpr unsigned circuit_completed_laps(unsigned progress){return std::min(progress,circuit_total)/circuit_gate_count;}
static_assert(circuit_gate_count==4&&circuit_total==12);
static_assert(circuit_completed_laps(0)==0&&circuit_completed_laps(3)==0&&circuit_completed_laps(4)==1);
static_assert(circuit_completed_laps(11)==2&&circuit_completed_laps(12)==3&&circuit_completed_laps(100)==3);
}
