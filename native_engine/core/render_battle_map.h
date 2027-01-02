#pragma once
#include "bot_memory.h"
#include "render_weapon_guides.h"

namespace cv::render {
// A fixed overhead view of the offline arena. Screen right is -X when
// looking along the starting +Z axis. Scale accounts for the larger yard.
inline void append_battle_map(Batches& out,const Arena& arena,const OrbitCamera& camera,
                              double aspect,PlayerId locked,const play::BotMemory* sightings=nullptr,
                              std::optional<Vec3> destination={}){
    if(!std::isfinite(aspect)||aspect<1||!arena.ground().field)return;
    const auto& terrain=*arena.ground().field;
    const auto span=terrain.spacing()*double(std::max(terrain.width()-1,terrain.depth()-1));
    if(span<=0)return;
    const SightPlane plane(camera);
    const auto unit=0.16*std::tan(camera.fov/2)/360;
    const auto center=camera.eye()-plane.back*0.16+plane.right*((360*aspect-112)*unit)+plane.up*(110*unit);
    // Keep every layer at its own depth and compensate the perspective
    // change so the thin lines and icons stay registered at the screen edge.
    const auto origin=camera.eye();
    const auto scale=144.0/span;
    const auto cx=terrain.x_origin()+terrain.spacing()*double(terrain.width()-1)*0.5;
    const auto cz=terrain.z_origin()+terrain.spacing()*double(terrain.depth()-1)*0.5;
    const auto at=[&](double x,double y,double layer){
        return origin+(center-origin+(plane.right*x+plane.up*y)*unit)*(1-layer*unit/0.16);
    };
    const auto rect=[&](double x,double y,double w,double h,double layer,Vec3 color){
        plane.strip(out,at(x,y,layer),w,h,unit*(1-layer*unit/0.16),color);
    };
    const Vec3 slate{0.29,0.44,0.52},grid{0.18,0.30,0.36};
    rect(0,0,158,158,0,slate);
    rect(0,0,154,154,1,{0.08,0.13,0.17});
    for(double line:{-36.0,0.0,36.0}){
        rect(line,0,1.3,144,2,grid);
        rect(0,line,144,1.3,2,grid);
    }
    for(const auto& [id,box]:arena.world().obstacles()){
        (void)id;
        const auto bounds3=bounds(box);
        const auto left=std::max(-72.0,(cx-bounds3.high.x)*scale),right=std::min(72.0,(cx-bounds3.low.x)*scale);
        const auto low=std::max(-72.0,(bounds3.low.z-cz)*scale),high=std::min(72.0,(bounds3.high.z-cz)*scale);
        if(left<right&&low<high)rect((left+right)/2,(low+high)/2,std::max(2.0,right-left),
             std::max(2.0,high-low),3,{0.58,0.77,0.82});
    }
    if(destination){
        const auto x=std::clamp((cx-destination->x)*scale,-66.0,66.0);
        const auto y=std::clamp((destination->z-cz)*scale,-66.0,66.0);
        for(double sign:{-1.0,1.0}){
            rect(x+sign*7,y,2,16,4,{0.25,2.25,2.4});
            rect(x,y+sign*7,16,2,4,{0.25,2.25,2.4});
        }
    }
    for(const auto& [id,v]:arena.vehicles()){
        if(!v.cab_operational())continue;
        const auto& pose=v.body().pose();
        const bool observed=sightings&&id!=1&&!arena.allies(1,id);
        const auto* contact=observed?sightings->find(id):nullptr;
        if(observed&&!contact)continue;
        const auto point=contact?contact->position:pose.center;
        const auto x=std::clamp((cx-point.x)*scale,-68.0,68.0);
        const auto y=std::clamp((point.z-cz)*scale,-68.0,68.0);
        if(contact&&!contact->visible){
            // A hollow box stays at the last observation, never the hidden pose.
            rect(x,y,10,10,5,{1.9,1.12,0.42});
            rect(x,y,6,6,6,{0.08,0.13,0.17});
            continue;
        }
        if(id==1){
            const auto forward=rotate(pose.rotation,{0,0,1});
            const Vec3 player{0.3,2.4,1.65};
            const auto tip=at(x-7*forward.x,y+7*forward.z,10);
            for(double side:{-1.0,1.0}){
                const auto tail=at(x+4*forward.x+side*5*forward.z,y-4*forward.z+side*5*forward.x,10);
                append_link(out,tip,tail,1.55*unit,player);
            }
            const auto dx=std::sin(camera.yaw),dy=-std::cos(camera.yaw);
            const auto length=std::min({23.0,(74-std::copysign(1.0,dx)*x)/std::max(0.001,std::abs(dx)),
                (74-std::copysign(1.0,dy)*y)/std::max(0.001,std::abs(dy))});
            append_link(out,at(x,y,6),at(x+dx*length,y+dy*length,6),unit,{2.1,2.3,2.4});
        }else{
            if(id==locked)rect(x,y,16,16,4,{2.5,1.85,0.2});
            rect(x,y,12,12,5,{0.04,0.07,0.09});
            rect(x,y,9,9,6,arena.allies(1,id)?Vec3{0.28,1.65,2.5}:Vec3{2.5,0.48,0.25});
        }
    }
}
}
