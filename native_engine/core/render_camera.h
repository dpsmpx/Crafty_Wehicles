#pragma once
#include "physics_math.h"
namespace cv::render {
using namespace cv::physics;
using Matrix=std::array<float,16>;
inline Matrix multiply(const Matrix& a,const Matrix& b){
    Matrix r{};
    for(std::size_t c=0;c<4;++c)for(std::size_t row=0;row<4;++row)for(std::size_t k=0;k<4;++k)r[c*4+row]+=a[k*4+row]*b[c*4+k];
    return r;
}
inline std::optional<Matrix> perspective(double fov,double aspect,double near_plane,double far_plane){
    if(!std::isfinite(fov)||fov<=0.01||fov>=3.13||!std::isfinite(aspect)||aspect<=0||!std::isfinite(near_plane)||!std::isfinite(far_plane)||near_plane<=0||far_plane<=near_plane)return std::nullopt;
    const auto t=1/std::tan(fov*0.5);
    Matrix m{};m[0]=float(t/aspect);m[5]=float(t);m[10]=float((far_plane+near_plane)/(near_plane-far_plane));m[11]=-1;m[14]=float(2*far_plane*near_plane/(near_plane-far_plane));return m;
}
inline std::optional<Matrix> look_at(Vec3 eye,Vec3 target,Vec3 up={0,1,0}){
    if(!finite(eye)||!finite(target)||!finite(up))return std::nullopt;
    auto f=target-eye;if(norm(f)<1e-8)return std::nullopt;f=f/norm(f);
    auto s=cross(f,up);if(norm(s)<1e-8)return std::nullopt;s=s/norm(s);
    auto u=cross(s,f);
    return Matrix{float(s.x),float(u.x),float(-f.x),0,float(s.y),float(u.y),float(-f.y),0,float(s.z),float(u.z),float(-f.z),0,float(-dot(s,eye)),float(-dot(u,eye)),float(dot(f,eye)),1};
}
struct OrbitCamera {
    Vec3 target{};
    double yaw=0.7,pitch=0.4,distance=10,fov=1.0;
    Vec3 eye()const{return target+Vec3{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)}*distance;}
    bool orbit(double horizontal,double vertical){
        if(!std::isfinite(horizontal)||!std::isfinite(vertical))return false;
        yaw=std::remainder(yaw+horizontal,2*std::acos(-1.0));pitch=std::clamp(pitch+vertical,-1.45,1.45);return true;
    }
    bool zoom(double factor){
        if(!std::isfinite(factor)||factor<=0)return false;
        distance=std::clamp(distance*factor,2.0,80.0);return true;
    }
    std::optional<Matrix> matrix(double aspect)const{
        auto v=look_at(eye(),target),p=perspective(fov,aspect,0.1,500);
        if(!v||!p)return std::nullopt;
        return multiply(*p,*v);
    }
};
} // namespace cv::render
