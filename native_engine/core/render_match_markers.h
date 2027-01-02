#pragma once
#include "capture_layout.h"
#include "render_links.h"
#include "circuit_layout.h"

namespace cv::render {
struct CargoMarker {double x{},z{},radius{};};
inline bool valid_cargo_marker(const CargoMarker& marker){
    return std::isfinite(marker.x)&&std::isfinite(marker.z)&&std::isfinite(marker.radius)&&std::abs(marker.x)<=1000&&std::abs(marker.z)<=1000&&marker.radius>=0.1&&marker.radius<=100;
}
inline void append_cargo_marker(Batches& batches,const physics::Ground& ground,const CargoMarker& marker){
    if(!valid_cargo_marker(marker))return;
    const Vec3 point{marker.x,ground.sample({marker.x,0,marker.z}).height+0.07,marker.z};
    const double radius=marker.radius;
    const std::array<Vec3,4> corners{point+Vec3{-radius,0,-radius},point+Vec3{radius,0,-radius},point+Vec3{radius,0,radius},point+Vec3{-radius,0,radius}};
    for(unsigned k=0;k<4;++k)append_link(batches,corners[k],corners[(k+1)%4],0.04,{0.25,0.85,0.35});
}
// The same ground-hugging ring is used in the map studio and live match.
inline void append_cover_marker(Batches& out,const physics::Ground& g,Vec3 center,double radius,
                                unsigned order,bool exposed=false,double progress=0){
    constexpr unsigned count=36;
    const Vec3 cyan{0.12,2.1,2.5},green{0.18,2.4,0.65},orange{2.6,0.7,0.16};
    const auto tint=exposed?orange:cyan;
    const auto at=[&](double x,double z,double lift){
        auto p=center+Vec3{x,0,z};
        p.y=g.sample(p).height+lift;return p;
    };
    const auto point=[&](unsigned i){
        const auto angle=6.283185307179586*i/count;
        return at(radius*std::sin(angle),radius*std::cos(angle),0.12);
    };
    for(unsigned i=0;i<count;++i)
        append_link(out,point(i),point(i+1),0.085,i<progress*count?green:tint);
    // Ordinal ticks are visible from above as well as in chase view.
    for(unsigned i=0;i<order;++i){
        const double x=(double(i)-0.5*(order-1))*0.45;
        append_link(out,at(x,-0.36,0.16),at(x,0.36,0.16),0.11,tint);
    }
}
inline void append_capture_markers(Batches& batches,const physics::Ground& ground,const net::CaptureState& capture,bool highland=false){
        for(unsigned zone=0;zone<net::capture_x.size();++zone){
            const auto mask=capture.zone(zone);
            const Vec3 tint=mask==1?Vec3{0.25,0.55,1}:mask==2?Vec3{1,0.35,0.25}:mask==3?Vec3{1,0.8,0.2}:Vec3{0.5,0.8,0.5};
            constexpr unsigned segments=32;
            for(unsigned k=0;k<segments;++k){
                const double a=6.283185307179586*double(k)/segments,b=6.283185307179586*double(k+1)/segments;
                const double x=play::offline_zone_x(zone,highland),radius=play::offline_zone_radius(highland);
                Vec3 from{x+radius*std::cos(a),0,radius*std::sin(a)},to{x+radius*std::cos(b),0,radius*std::sin(b)};
                from.y=ground.sample(from).height+0.07;to.y=ground.sample(to).height+0.07;
                append_link(batches,from,to,0.08,tint);
            }
        }
}
inline void append_race_markers(Batches& batches,const physics::Ground& ground,net::Competition mode,std::optional<unsigned> progress){
    if(!net::is_race(mode))return;
        for(unsigned k=0;k<net::gate_count(mode);++k){
            const auto gate=net::race_gate(mode,k);
            const Vec3 point{gate.x,ground.sample({gate.x,0,gate.z}).height+0.07,gate.z};
            const Vec3 tint=progress&&k<*progress?Vec3{0.35,0.4,0.4}:progress&&k==*progress?Vec3{0.25,0.85,0.35}:Vec3{0.8,0.65,0.25};
            append_link(batches,point+Vec3{-gate.half_width,0,0},point+Vec3{gate.half_width,0,0},0.08,tint);
        }
}
// Offline circuit geometry uses the same immutable layout as the gate physics.
inline void append_circuit_markers(Batches& batches,const physics::Ground& ground,unsigned progress){
    for(unsigned k=0;k<play::circuit_gates.size();++k){
        const auto& gate=play::circuit_gates[k];
        const Vec3 point{gate.center.x,ground.sample(gate.center).height+0.07,gate.center.z};
        const Vec3 lateral{gate.forward.z,0,-gate.forward.x};
        const bool active=progress<play::circuit_total&&k==progress%play::circuit_gates.size();
        const Vec3 tint=active?Vec3{0.25,0.85,0.35}:Vec3{0.8,0.65,0.25};
        append_link(batches,point-lateral*gate.half_width,point+lateral*gate.half_width,0.08,tint);
        append_link(batches,point,point+gate.forward*2,0.06,tint);
    }
}
// Offline arenas use fixed-height circular service pads, unlike LAN squares.
inline void append_offline_service_markers(Batches& batches,bool resource){
    const unsigned pads=resource?2u:1u;
    for(unsigned id=1;id<=pads;++id){
        const auto station=net::service_station(id);
        const Vec3 point{station.x,0.06,station.z};
        constexpr unsigned sides=24;
        const Vec3 tint=id==1?Vec3{0.2,0.9,0.4}:Vec3{1,0.45,0.2};
        for(unsigned k=0;k<sides;++k){
            const double a=2*std::acos(-1.0)*k/sides,b=2*std::acos(-1.0)*(k+1)/sides;
            append_link(batches,point+Vec3{4*std::cos(a),0,4*std::sin(a)},point+Vec3{4*std::cos(b),0,4*std::sin(b)},0.04,tint);
        }
    }
}
// Pure presentation shared by live LAN, replay preview and offline export.
// An absent or unknown viewing player cannot imply any particular race progress.
inline void append_match_markers(Batches& batches,const physics::Ground& ground,const net::Roster& roster,
                                 std::optional<std::uint32_t> viewer=std::nullopt){
    if(net::is_capture(roster.competition))append_capture_markers(batches,ground,roster.capture,roster.competition==net::Competition::highland_capture);
    if(net::is_race(roster.competition)){
        const auto mode=roster.competition;
        std::optional<unsigned> progress;
        if(viewer){
            // Preserve the live lobby's initial green gate before members exist.
            if(roster.phase==net::MatchPhase::waiting)progress=0;
            for(const auto& member:roster.members)if(member.id==*viewer)progress=member.checkpoints;
        }
        append_race_markers(batches,ground,mode,progress);
    }
    if(roster.competition==net::Competition::service_duel){
        for(unsigned team=1;team<=2;++team){
            const auto station=net::service_station(team);const Vec3 point{station.x,ground.sample(station).height+0.07,station.z};
            const std::array<Vec3,4> corners{point+Vec3{-4,0,-4},point+Vec3{4,0,-4},point+Vec3{4,0,4},point+Vec3{-4,0,4}};
            for(unsigned k=0;k<4;++k)append_link(batches,corners[k],corners[(k+1)%4],0.06,{0.25,0.85,0.35});
        }
    }
}
}
