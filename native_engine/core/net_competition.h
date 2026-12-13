#pragma once
#include "physics_math.h"
#include "player_id.h"
#include <array>
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace cv::net {
enum class Competition:std::uint8_t {none,duel,teams,service_duel,race,capture,slalom,highland_capture};
enum class MatchPhase:std::uint8_t {none,waiting,running,first_wins,second_wins,draw};
inline bool is_capture(Competition mode){return mode==Competition::capture||mode==Competition::highland_capture;}
inline unsigned match_capacity(Competition mode){return (mode==Competition::teams||is_capture(mode))?4u:mode==Competition::none?0u:2u;}
inline const char* competition_name(Competition mode){
    switch(mode){case Competition::duel:return "duel";case Competition::teams:return "teams 2x2";case Competition::service_duel:return "service duel";case Competition::race:return "sprint race";case Competition::capture:return "capture 2x2";case Competition::highland_capture:return "Highland capture 2x2";case Competition::slalom:return "slalom race";default:return "sandbox";}
}
struct MatchMember {
    PlayerId id{};unsigned team{},credits{},repairs{};bool alive{};
    std::uint32_t activations{},hits{},damage_events{};
    unsigned checkpoints{};std::uint32_t finish_tick{};
};
inline constexpr unsigned race_countdown_ticks=360;
inline constexpr unsigned race_checkpoints=3;
inline constexpr unsigned slalom_checkpoints=5;
struct RaceGate {double x,z,half_width;};
inline constexpr std::array<RaceGate,race_checkpoints> sprint_gates{{{0,-8,14},{0,7,14},{0,23,14}}};
inline constexpr std::array<RaceGate,slalom_checkpoints> slalom_gates{{{-10,-13,6},{10,-4,6},{-10,5,6},{10,14,6},{0,25,10}}};
inline bool is_race(Competition mode){return mode==Competition::race||mode==Competition::slalom;}
inline unsigned gate_count(Competition mode){return mode==Competition::slalom?slalom_checkpoints:race_checkpoints;}
inline RaceGate race_gate(Competition mode,unsigned index){return mode==Competition::slalom?slalom_gates.at(index):sprint_gates.at(index);}
// Score only a forward crossing of the rendered gate plane; interpolate
// the crossing point so fast vehicles cannot tunnel through a thin gate.
inline void race_observe(MatchMember& m,Vec3 previous,Vec3 center,std::uint64_t elapsed,Competition mode=Competition::race){
    if(!is_race(mode)||!m.alive||m.checkpoints>=gate_count(mode)||!finite(previous)||!finite(center)||!elapsed||elapsed>21600)return;
    const auto gate=race_gate(mode,m.checkpoints);
    if(previous.z>=gate.z||center.z<gate.z)return;
    const double fraction=(gate.z-previous.z)/(center.z-previous.z);
    const auto crossing=previous+(center-previous)*fraction;
    if(std::abs(crossing.x-gate.x)<=gate.half_width&&std::abs(crossing.y-1)<=3){
        ++m.checkpoints;if(m.checkpoints==gate_count(mode))m.finish_tick=static_cast<std::uint32_t>(elapsed);
    }
}
inline MatchPhase race_outcome(const MatchMember& a,const MatchMember& b,std::uint64_t elapsed,std::uint64_t limit=21600){
    if(a.finish_tick||b.finish_tick){
        if(a.finish_tick==b.finish_tick)return MatchPhase::draw;
        return !b.finish_tick||(a.finish_tick&&a.finish_tick<b.finish_tick)?MatchPhase::first_wins:MatchPhase::second_wins;
    }
    if(!a.alive&&!b.alive)return MatchPhase::draw;
    if(!a.alive)return MatchPhase::second_wins;
    if(!b.alive)return MatchPhase::first_wins;
    if(elapsed<limit)return MatchPhase::running;
    return a.checkpoints==b.checkpoints?MatchPhase::draw:a.checkpoints>b.checkpoints?MatchPhase::first_wins:MatchPhase::second_wins;
}
inline constexpr std::uint32_t capture_target=3600;
inline constexpr double capture_radius=6.0;
inline constexpr std::array<double,3> capture_x{0,-20,20};
inline constexpr unsigned capture_mask_limit=(1u<<(2*capture_x.size()))-1;
inline const char* capture_zone_name(unsigned zone){return zone==0?"Center":zone==1?"West":"East";}
struct CaptureState {
    std::uint32_t first{},second{};
    unsigned occupancy{}; // two bits per zone: 0 empty, 1 team 1, 2 team 2, 3 contested
    bool operator==(const CaptureState&)const=default;
    unsigned zone(unsigned index)const{return index<capture_x.size()?(occupancy>>(2*index))&3u:0u;}
    void step(unsigned mask){
        occupancy=mask&capture_mask_limit;
        if(first>=capture_target||second>=capture_target)return;
        std::uint32_t a=0,b=0;
        for(unsigned i=0;i<capture_x.size();++i){if(zone(i)==1)++a;else if(zone(i)==2)++b;}
        first=std::min(capture_target,first+a);second=std::min(capture_target,second+b);
    }
};
inline bool inside_capture(Vec3 center,unsigned zone=0){
    return zone<capture_x.size()&&finite(center)&&std::abs(center.y-1)<=3&&std::hypot(center.x-capture_x[zone],center.z)<=capture_radius;
}
inline const char* capture_occupancy_name(unsigned mask){return mask==1?"team 1":mask==2?"team 2":mask==3?"contested":"empty";}
inline MatchPhase capture_outcome(const CaptureState& score,unsigned first_alive,unsigned second_alive,std::uint64_t elapsed,std::uint64_t limit=21600){
    if(!first_alive&&!second_alive)return MatchPhase::draw;
    if(!first_alive)return MatchPhase::second_wins;
    if(!second_alive)return MatchPhase::first_wins;
    if(score.first>=capture_target&&score.second>=capture_target)return MatchPhase::draw;
    if(score.first>=capture_target)return MatchPhase::first_wins;
    if(score.second>=capture_target)return MatchPhase::second_wins;
    if(elapsed<limit)return MatchPhase::running;
    return score.first==score.second?MatchPhase::draw:score.first>score.second?MatchPhase::first_wins:MatchPhase::second_wins;
}

} // namespace cv::net
