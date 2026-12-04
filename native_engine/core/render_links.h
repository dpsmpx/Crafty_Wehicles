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
inline void append_link(Batches& batch,Vec3 a,Vec3 b,double radius,Vec3 color,Material material=Material::legacy){
    if(auto box=link_box(a,b,radius))batch.boxes.push_back(pack(Instance{{},0,*box,color},material));
}
// Use the shared cylinder for round mechanical links; preserve exact
// endpoint positions, with the length along the primitive's local Y.
inline void append_round_link(Batches& batch,Vec3 a,Vec3 b,double radius,Vec3 color,Material material){
    if(auto box=link_box(a,b,radius)){
        const auto axes=box->axes;
        box->axes={axes[1],axes[2],axes[0]};
        box->half={radius,box->half.z,radius};
        box->kind=ShapeKind::prism24;
        batch.cylinders.push_back(pack(Instance{{},0,*box,color},material));
    }
}
// The coil samples depend only on tessellation, not the spring pose.
inline constexpr unsigned coil_turns=6,coil_steps=coil_turns*8;
struct CoilSample {double t,cosine,sine,taper;};
inline const std::array<CoilSample,coil_steps+1>& coil_samples(){
    static const auto samples=[]{
        std::array<CoilSample,coil_steps+1> result{};
        for(unsigned i=0;i<=coil_steps;++i){
            const double t=double(i)/coil_steps,angle=2*std::acos(-1.0)*coil_turns*t;
            result[i]={t,std::cos(angle),std::sin(angle),std::min({1.0,t*8,(1-t)*8})};
        }
        return result;
    }();
    return samples;
}
inline Batches scene_batches(const Scene& scene,SpringStyle style=SpringStyle::simple,bool detailed=false){
    auto out=batches(scene,scene.ropes.size()+scene.springs.size()*(style==SpringStyle::coil?coil_steps+2:3),detailed);
    for(const auto& r:scene.ropes){
        if(detailed)append_round_link(out,r.a,r.b,0.025,{0.35,0.28,0.16},Material::cable);
        else append_link(out,r.a,r.b,0.025,{0.35,0.28,0.16});
    }
    if(detailed)for(const auto& rod:scene.actuator_rods)
        append_round_link(out,rod.a,rod.b,0.085,{0.70,0.73,0.75},Material::metal);
    for(const auto& s:scene.springs){
        const auto d=s.b-s.a;const auto length=norm(d);
        if(length<1e-7)continue;
        const auto axis=d/length;
        auto x=cross(std::abs(axis.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},axis);x=x/norm(x);
        const auto y=cross(axis,x);
        const auto start=s.a+d*0.1,end=s.a+d*0.9;
        const auto mechanical_link=[&](Vec3 a,Vec3 b,double radius,Vec3 color){
            if(detailed)append_round_link(out,a,b,radius,color,Material::metal);
            else append_link(out,a,b,radius,color);
        };
        mechanical_link(s.a,start,0.025,{0.55,0.57,0.6});
        mechanical_link(end,s.b,0.025,{0.55,0.57,0.6});
        if(style==SpringStyle::simple){
            mechanical_link(start,end,0.075,{0.65,0.66,0.7});
            continue;
        }
        const double radius=std::min(0.13,length*0.15);
        const auto span=end-start;
        const auto& samples=coil_samples();
        const auto point=[&](const CoilSample& s){
            return start+span*s.t+(x*s.cosine+y*s.sine)*(radius*s.taper);
        };
        auto previous=point(samples.front());
        for(unsigned i=1;i<=coil_steps;++i){
            const auto next=point(samples[i]);
            // Keep the 48 low-cost box segments rather than expanding
            // each coil segment into a 96-triangle cylinder.
            append_link(out,previous,next,0.018,{0.65,0.66,0.7},detailed?Material::metal:Material::legacy);
            previous=next;
        }
    }
    return out;
}
} // namespace cv::render
