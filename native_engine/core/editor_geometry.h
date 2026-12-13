#pragma once
#include "editor.h"
#include "render_camera.h"
namespace cv::editor {
enum class Tool {select,part,node,beam,flex};
struct Ray {Vec3 origin,direction;};
// Same perspective and basis as the renderer, with Android's top-left
// normalized screen coordinates. No GPU readback or inverse matrix needed.
inline std::optional<Ray> screen_ray(const render::OrbitCamera& camera,double x,double y,double aspect){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(aspect)||x<0||x>1||y<0||y>1||aspect<=0||!camera.matrix(aspect))return std::nullopt;
    const auto eye=camera.eye();auto f=camera.target-eye;f=f/norm(f);
    auto right=cross(f,{0,1,0});right=right/norm(right);
    const auto up=cross(right,f);
    const auto scale=std::tan(camera.fov*0.5);
    auto dir=f+right*((2*x-1)*scale*aspect)+up*((1-2*y)*scale);
    return Ray{eye,dir/norm(dir)};
}
inline std::optional<Vec3> plane_hit(const Ray& r,double y){
    if(std::abs(r.direction.y)<1e-8)return std::nullopt;
    const auto t=(y-r.origin.y)/r.direction.y;
    if(t<0||t>200)return std::nullopt;
    return r.origin+r.direction*t;
}
inline Cell snap(Vec3 v,double scale=1){
    return {int(std::lround(v.x*scale)),int(std::lround(v.y*scale)),int(std::lround(v.z*scale))};
}
// Snap the nearest occupied cell of a rotated multi-cell part to the
// clicked face, rather than snapping its anchor into adjacent geometry.
inline Cell face_anchor(const domain::Spec& spec,Cell face,Cell normal,unsigned orientation){
    int nearest=0;
    domain::for_each_footprint(spec,{},orientation,[&](Cell offset){
        nearest=std::min(nearest,vehicle::dot(offset,normal));
    });
    const int distance=1-nearest;
    return vehicle::add(face,{normal.x*distance,normal.y*distance,normal.z*distance});
}
}
