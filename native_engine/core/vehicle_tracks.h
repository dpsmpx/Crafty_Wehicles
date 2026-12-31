#pragma once
#include "vehicle_telemetry.h"
#include <span>
#include <tuple>

namespace cv::physics {
// Physics and presentation agree on which hubs form a belt. Never bridge
// a hinge, a detached body or a second mounting line on the same side.
template<class Wheel,class Visit>
inline void for_track_rows(std::vector<Wheel*>& wheels,Visit visit){
    std::sort(wheels.begin(),wheels.end(),[](auto* a,auto* b){
        return std::tie(a->owner,a->mount.x,a->mount.z,a->id)<std::tie(b->owner,b->mount.x,b->mount.z,b->id);
    });
    for(std::size_t first=0,last=0;first<wheels.size();first=last){
        const auto* start=wheels[first];
        last=first+1;
        while(last<wheels.size()&&wheels[last]->owner==start->owner&&wheels[last]->mount.x==start->mount.x)++last;
        if(wheels[last-1]->mount.z!=start->mount.z)visit(std::span<Wheel*>(wheels.data()+first,last-first));
    }
}

// Project the post-contact rim velocities onto one belt speed. Weight by
// I/r² to conserve momentum along the belt without adding kinetic energy.
inline void couple_track_row(std::span<WheelState*> row,double dt){
    double momentum=0,mass=0;
    for(const auto* w:row){
        mass+=w->inertia/(w->radius*w->radius);
        momentum+=w->angular_speed*w->inertia/w->radius;
    }
    for(auto* w:row){
        w->angular_speed=momentum/(mass*w->radius);
        w->rotation=std::remainder(w->previous_rotation+w->angular_speed*dt,2*std::acos(-1.0));
    }
}
}
