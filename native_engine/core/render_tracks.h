#pragma once
#include "render_scene_values.h"
#include "scene_wheel_contact.h"
#include "vehicle_tracks.h"

namespace cv::render {
// Follow the interpolated suspension and roller phase. Contact forces still
// come from the finite tire patches, never from decorative belt geometry.
inline void append_track_row(Scene& scene,const Body& body,const Pose& pose,
                             std::span<const WheelState*> row,double t){
    const auto basis=axes(pose.rotation);
    const auto hub=[&](const WheelState& w){
        const auto length=w.previous_length+t*(w.suspension_length-w.previous_length);
        return pose.center+rotate(pose.rotation,body.local_point(body.world_point(w.mount))-Vec3{0,length,0});
    };
    const auto strip=[&](Vec3 a,Vec3 b,double depth,double width){
        const double length=norm(b-a);
        if(length<1e-6)return;
        const auto tangent=(b-a)/length;
        scene.track_links.push_back({(a+b)*0.5,{width,depth,length*0.5+0.006},
            {basis[0],cross(tangent,basis[0]),tangent}});
    };
    const auto& first=*row.front();
    const double pi=std::acos(-1.0),pitch=2*pi*first.radius/10;
    const auto spin=first.previous_rotation+t*std::remainder(first.rotation-first.previous_rotation,2*pi);
    const auto radius=first.radius+0.015;
    constexpr double width=tire_half_width+0.06;
    for(double sign:{-1.0,1.0}){
        double phase=std::fmod(sign*spin*first.radius,pitch);
        if(phase<0)phase+=pitch;
        for(std::size_t k=1;k<row.size();++k){
            const auto offset=basis[1]*(sign*radius);
            const auto a=hub(*row[k-1])+offset,b=hub(*row[k])+offset;
            strip(a,b,0.028,width);
            const auto length=norm(b-a);
            if(length<1e-6)continue;
            const auto axis=(b-a)/length;
            // Keep the decorative rib count bounded on long custom builds.
            if(length<8)for(double p=phase;p<length;p+=pitch)
                strip(a+axis*p,a+axis*(p+0.075),0.044,width+0.018);
            phase=std::fmod(phase-length,pitch);
            if(phase<0)phase+=pitch;
        }
        const auto center=hub(sign<0?*row.front():*row.back());
        const auto arc=[&](double angle){
            return center+(basis[1]*std::cos(angle)+basis[2]*(sign*std::sin(angle)))*radius;
        };
        for(int i=0;i<8;++i)strip(arc(pi*i/8),arc(pi*(i+1)/8),0.035,width);
    }
}
}
