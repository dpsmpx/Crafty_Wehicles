#pragma once
#include "vehicle_model.h"
namespace cv::physics {
using vehicle::Vec3;
inline Vec3 operator+(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 operator-(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 operator*(Vec3 a,double b){return {a.x*b,a.y*b,a.z*b};}
inline Vec3 operator/(Vec3 a,double b){return a*(1/b);}
inline double dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double norm(Vec3 a){return std::sqrt(dot(a,a));}
inline bool finite(Vec3 a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
struct Quat {
    double w=1,x=0,y=0,z=0;
};
inline Quat operator*(Quat a,Quat b){
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
            a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
inline Quat conjugate(Quat q){return {q.w,-q.x,-q.y,-q.z};}
inline std::optional<Quat> normalized(Quat q){
    const auto n=std::hypot(std::hypot(q.w,q.x),std::hypot(q.y,q.z));
    if(!std::isfinite(n)||n<1e-12)return std::nullopt;
    return Quat{q.w/n,q.x/n,q.y/n,q.z/n};
}
inline Vec3 rotate(Quat q,Vec3 p){
    const Vec3 v{q.x,q.y,q.z};
    const auto t=cross(v,p)*2;
    return p+t*q.w+cross(v,t);
}
inline Quat rotation_delta(Vec3 omega,double dt){
    const double speed=norm(omega),half=speed*dt*0.5;
    const double factor=speed>1e-12?std::sin(half)/speed:dt*0.5;
    return {std::cos(half),omega.x*factor,omega.y*factor,omega.z*factor};
}
struct Tensor {
    double xx{},yy{},zz{},xy{},xz{},yz{};
    Vec3 apply(Vec3 v)const{return {xx*v.x+xy*v.y+xz*v.z,xy*v.x+yy*v.y+yz*v.z,xz*v.x+yz*v.y+zz*v.z};}
    std::optional<Tensor> inverse()const{
        const double a=yy*zz-yz*yz,b=xx*zz-xz*xz,c=xx*yy-xy*xy;
        const double d=xz*yz-xy*zz,e=xy*yz-xz*yy,f=xy*xz-xx*yz;
        const double det=xx*a+xy*d+xz*e;
        // Sylvester criterion for a positive definite inertia matrix.
        if(!std::isfinite(det)||!(xx>0)||!(c>0)||!(det>1e-12))return std::nullopt;
        Tensor result{a/det,b/det,c/det,d/det,e/det,f/det};
        if(!finite({result.xx,result.yy,result.zz})||!finite({result.xy,result.xz,result.yz}))return std::nullopt;
        return result;
    }
};
} // namespace cv::physics
