#pragma once
#include "arena.h"

namespace cv::play {
using namespace cv::physics;

// Local match assistance. A lock steers only the selected turrets. It never
// issues a fire request or changes a shot's destination.
class TargetLock {
    PlayerId target_{};
public:
    PlayerId target()const{return target_;}
    void clear(){target_=0;}
    bool acquire(const Arena& arena,unsigned group,double yaw,std::optional<double> elevation={}){
        clear();
        const auto view=TurretAim::camera(yaw).world;
        const auto origin=arena.vehicle(1)->body().pose().center;
        double best=std::cos(12*std::acos(-1.0)/180);
        for(const auto& [id,v]:arena.vehicles()){
            const auto offset=v.body().pose().center-origin;
            const auto distance=std::hypot(offset.x,offset.z);
            if(distance<1e-6)continue;
            const auto alignment=dot(offset,view)/distance;
            if(alignment>best&&arena.clear_turret_lane(1,id,group,elevation)){
                best=alignment;
                target_=id;
            }
        }
        return target_!=0;
    }
    void update(const Arena& arena,unsigned group,std::uint64_t tick,std::optional<double> elevation={}){
        // Recheck geometry at 20 Hz. Death is immediate and a lost lock
        // never transfers to another vehicle without another tap.
        if(!target_)return;
        const auto* v=arena.vehicle(target_);
        if(!v||!v->cab_operational()||!arena.vehicle(1)->cab_operational()||
           (tick%6==0&&!arena.clear_turret_lane(1,target_,group,elevation)))clear();
    }
};
}
