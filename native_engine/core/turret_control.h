#pragma once
#include "arena.h"

namespace cv::play {
using namespace cv::physics;

// Local match assistance. A lock steers only the selected turrets. It never
// rotates the camera, issues a fire request or changes a shot's destination.
class TargetLock {
    PlayerId target_{};
    static bool clear_lane(const Arena& arena,unsigned group,PlayerId id){
        const auto* target=arena.vehicle(id);
        if(!target||id==1||arena.allies(1,id)||!target->cab_operational())return false;
        const auto goal=TurretAim::at(target->body().pose().center);
        for(const auto& sight:arena.vehicle(1)->turret_sights(group,arena.ground(),goal))
            if(arena.owner(sight.ray.target)==id)return true;
        return false;
    }
public:
    PlayerId target()const{return target_;}
    void clear(){target_=0;}
    bool acquire(const Arena& arena,unsigned group,double yaw){
        clear();
        const auto view=TurretAim::camera(yaw).world;
        const auto origin=arena.vehicle(1)->body().pose().center;
        double best=std::cos(12*std::acos(-1.0)/180);
        for(const auto& [id,v]:arena.vehicles()){
            const auto offset=v.body().pose().center-origin;
            const auto distance=std::hypot(offset.x,offset.z);
            if(distance<1e-6)continue;
            const auto alignment=dot(offset,view)/distance;
            if(alignment>best&&clear_lane(arena,group,id)){
                best=alignment;
                target_=id;
            }
        }
        return target_!=0;
    }
    void update(const Arena& arena,unsigned group,std::uint64_t tick){
        // Recheck geometry at 20 Hz. Death is immediate and a lost lock
        // never transfers to another vehicle without another tap.
        if(!target_)return;
        const auto* v=arena.vehicle(target_);
        if(!v||!v->cab_operational()||!arena.vehicle(1)->cab_operational()||
           (tick%6==0&&!clear_lane(arena,group,target_)))clear();
    }
};
}
