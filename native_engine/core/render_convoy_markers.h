#pragma once
#include "render_match_markers.h"
namespace cv::render {
inline constexpr Vec3 convoy_station{0,1,12},convoy_staging{8,1,26};
inline void append_convoy_ring(Batches& batches,const physics::Ground& ground,Vec3 center,double radius,double lift,unsigned sides,Vec3 color){
    const Vec3 p{center.x,ground.sample(center).height+lift,center.z};
    for(unsigned k=0;k<sides;++k){
        const double a=2*std::acos(-1.0)*k/sides,b=2*std::acos(-1.0)*(k+1)/sides;
        append_link(batches,p+Vec3{radius*std::cos(a),0,radius*std::sin(a)},p+Vec3{radius*std::cos(b),0,radius*std::sin(b)},0.06,color);
    }
}
inline void append_convoy_square(Batches& batches,const physics::Ground& ground,Vec3 center,double lift,Vec3 color){
    const Vec3 p{center.x,ground.sample(center).height+lift,center.z};
    constexpr double r=2.5;
    const std::array<Vec3,4> corners{p+Vec3{-r,0,-r},p+Vec3{r,0,-r},p+Vec3{r,0,r},p+Vec3{-r,0,r}};
    for(unsigned k=0;k<4;++k)append_link(batches,corners[k],corners[(k+1)%4],0.06,color);
}
inline void append_convoy_station(Batches& batches,const physics::Ground& ground){
    append_convoy_ring(batches,ground,convoy_station,4,0.07,24,{0.15,0.85,0.4});
}
inline void append_convoy_recovery(Batches& batches,const physics::Ground& ground,Vec3 center,bool under_tow){
    append_convoy_ring(batches,ground,center,3,0.09,16,under_tow?Vec3{0.25,0.65,0.95}:Vec3{0.95,0.55,0.12});
}
inline void append_convoy_waypoint(Batches& batches,const physics::Ground& ground,Vec3 center,unsigned id){
    append_convoy_square(batches,ground,center,0.08,id==2?Vec3{0.95,0.65,0.15}:Vec3{0.65,0.4,0.95});
}
inline void append_convoy_staging(Batches& batches,const physics::Ground& ground){
    append_convoy_square(batches,ground,convoy_staging,0.07,{0.2,0.6,0.95});
}
}
