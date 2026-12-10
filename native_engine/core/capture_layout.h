#pragma once
#include "net_protocol.h"
namespace cv::play {
// The selected arena, not its terrain dimensions, determines capture geometry.
inline constexpr std::array<double,3> highland_capture_x{{0,-28,28}};
inline double offline_zone_x(unsigned zone,bool highland){
    return highland?highland_capture_x[zone]:net::capture_x[zone];
}
inline double offline_zone_radius(bool highland){return highland?9.0:net::capture_radius;}
inline bool inside_offline_zone(const physics::Ground& g,physics::Vec3 p,unsigned zone,bool highland){
    if(zone>=net::capture_x.size()||!physics::finite(p))return false;
    if(!highland)return net::inside_capture(p,zone);
    return std::abs(p.y-g.sample(p).height-1)<=3&&
        std::hypot(p.x-offline_zone_x(zone,true),p.z)<=offline_zone_radius(true);
}
}
