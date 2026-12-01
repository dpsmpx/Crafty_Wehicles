#pragma once
#include "render_mesh.h"
namespace cv::render {
enum class SpringStyle {simple,coil};
// Lightweight representation: two end segments plus a central box.
// Coil: a bounded 3D polyline made of instanced thin boxes; no per-frame
// mesh tessellation, but extra instances. Both share the same endpoints.
inline std::optional<Box> link_box(Vec3 a,Vec3 b,double radius){
    const auto d=b-a;const auto length=norm(d);
    if(!finite(a)||!finite(b)||!std::isfinite(radius)||radius<=0||length<1e-7)return std::nullopt;
    const auto z=d/length;
    auto x=cross(std::abs(z.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},z);x=x/norm(x);
    return Box{(a+b)*0.5,{radius,radius,length*0.5},{x,cross(z,x),z}};
}
inline void append_link(Batches& batch,Vec3 a,Vec3 b,double radius,Vec3 color){
    if(auto box=link_box(a,b,radius))batch.boxes.push_back(pack(Instance{{},0,*box,color}));
}
inline Batches scene_batches(const Scene& scene,SpringStyle style=SpringStyle::simple){
    auto out=batches(scene);
    for(const auto& r:scene.ropes)append_link(out,r.a,r.b,0.025,{0.35,0.28,0.16});
    for(const auto& s:scene.springs){
        const auto d=s.b-s.a;const auto length=norm(d);
        if(length<1e-7)continue;
        const auto axis=d/length;
        auto x=cross(std::abs(axis.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},axis);x=x/norm(x);
        const auto y=cross(axis,x);
        const auto start=s.a+d*0.1,end=s.a+d*0.9;
        append_link(out,s.a,start,0.025,{0.55,0.57,0.6});
        append_link(out,end,s.b,0.025,{0.55,0.57,0.6});
        if(style==SpringStyle::simple){
            append_link(out,start,end,0.075,{0.65,0.66,0.7});
            continue;
        }
        constexpr unsigned turns=6,steps=turns*8;
        const double radius=std::min(0.13,length*0.15);
        const auto point=[&](unsigned i){
            const double t=double(i)/steps,angle=2*std::acos(-1.0)*turns*t;
            const double taper=std::min({1.0,t*8,(1-t)*8});
            return start+(end-start)*t+(x*std::cos(angle)+y*std::sin(angle))*(radius*taper);
        };
        for(unsigned i=0;i<steps;++i)append_link(out,point(i),point(i+1),0.018,{0.65,0.66,0.7});
    }
    return out;
}
} // namespace cv::render
