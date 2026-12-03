#pragma once
#include "physics_math.h"
#include <memory>
namespace cv::physics {
enum class Surface {asphalt,grass,gravel,mud,ice};
struct SurfaceProfile {double grip,drag,offroad;};
inline SurfaceProfile surface_profile(Surface s){
    switch(s){
        case Surface::grass:return {1.85,0.10,1.12};
        case Surface::gravel:return {1.55,0.18,1.18};
        case Surface::mud:return {0.95,0.65,1.35};
        case Surface::ice:return {0.45,0.035,1};
        default:return {2.5,0,0.88};
    }
}

struct GroundSample {double height{};Vec3 normal{0,1,0};Surface surface=Surface::asphalt;};
inline bool valid_surface(Surface s){return static_cast<unsigned>(s)<=static_cast<unsigned>(Surface::ice);}
// Regular triangulated heightfield. Outside the rectangle the edge height
// extends continuously; each outside dimension has zero slope.
class Heightfield {
    std::size_t nx_{},nz_{};
    double x0_{},z0_{},spacing_{};
    std::vector<double> heights_;
    std::vector<Surface> materials_;
public:
    static std::optional<Heightfield> create(std::size_t nx,std::size_t nz,double x0,double z0,double spacing,std::vector<double> heights,std::vector<Surface> materials={}){
        if(nx<2||nz<2||nx>129||nz>129||!std::isfinite(x0)||!std::isfinite(z0)||std::abs(x0)>10000||std::abs(z0)>10000||!std::isfinite(spacing)||spacing<0.25||spacing>10||heights.size()!=nx*nz)return std::nullopt;
        if(!materials.empty()&&materials.size()!=(nx-1)*(nz-1))return std::nullopt;
        for(auto h:heights)if(!std::isfinite(h)||std::abs(h)>1000)return std::nullopt;
        for(auto s:materials)if(!valid_surface(s))return std::nullopt;
        Heightfield f;f.nx_=nx;f.nz_=nz;f.x0_=x0;f.z0_=z0;f.spacing_=spacing;f.heights_=std::move(heights);f.materials_=std::move(materials);return f;
    }
    GroundSample sample(double x,double z,Surface fallback)const{
        if(!std::isfinite(x)||!std::isfinite(z)||heights_.empty())return {0,{0,1,0},fallback};
        const double raw_x=(x-x0_)/spacing_,raw_z=(z-z0_)/spacing_;
        const double u=std::clamp(raw_x,0.0,double(nx_-1)),v=std::clamp(raw_z,0.0,double(nz_-1));
        const auto ix=std::min(static_cast<std::size_t>(u),nx_-2),iz=std::min(static_cast<std::size_t>(v),nz_-2);
        const double a=u-double(ix),b=v-double(iz);
        const auto h=[&](std::size_t i,std::size_t j){return heights_[j*nx_+i];};
        const double h00=h(ix,iz),h10=h(ix+1,iz),h01=h(ix,iz+1),h11=h(ix+1,iz+1);
        double height,dx,dz;
        // Fixed diagonal between (1,0) and (0,1); renderer must use this too.
        if(a+b<=1){dx=h10-h00;dz=h01-h00;height=h00+a*dx+b*dz;}
        else{dx=h11-h01;dz=h11-h10;height=h11+(a-1)*dx+(b-1)*dz;}
        if(raw_x<0||raw_x>double(nx_-1))dx=0;
        if(raw_z<0||raw_z>double(nz_-1))dz=0;
        Vec3 normal{-dx/spacing_,1,-dz/spacing_};
        normal=normal/norm(normal);
        const auto material=materials_.empty()?fallback:materials_[iz*(nx_-1)+ix];
        return {height,normal,material};
    }
    std::size_t width()const{return nx_;}
    std::size_t depth()const{return nz_;}
    double spacing()const{return spacing_;}
    double x_origin()const{return x0_;}
    double z_origin()const{return z0_;}
    const std::vector<double>& heights()const{return heights_;}
    const std::vector<Surface>& materials()const{return materials_;}
};
struct Ground {
    double height{};
    Surface base=Surface::asphalt;
    std::optional<double> boundary;
    Surface beyond=Surface::mud;
    std::shared_ptr<const Heightfield> field{};
    Surface at(Vec3 p)const{return boundary&&p.z>=*boundary?beyond:base;}
    bool valid()const{return std::isfinite(height)&&(!boundary||std::isfinite(*boundary))&&valid_surface(base)&&valid_surface(beyond);}
    GroundSample sample(Vec3 p)const{
        if(!field)return {height,{0,1,0},at(p)};
        auto s=field->sample(p.x,p.z,at(p));s.height+=height;return s;
    }
};
struct WheelHit {double length{};Vec3 point{},normal{0,1,0};Surface surface=Surface::asphalt;};
// Bounded suspension ray for a vertical-radius wheel approximation.
// For an uneven field, seek the first bracketed intersection and bisect it.
// Sub-cell features narrower than the sampling interval may be missed.
inline std::optional<WheelHit> wheel_contact(const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length){
    if(!ground.valid()||!finite(mount)||!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return std::nullopt;
    const auto hit=[&](double t){
        const auto p=mount-up*t;const auto s=ground.sample(p);
        return WheelHit{t,{p.x,s.height,p.z},s.normal,s.surface};
    };
    if(!ground.field){
        const auto t=(mount.y-ground.height-radius)/up.y;
        if(t>max_length||t<-radius)return std::nullopt;
        return hit(t);
    }
    const auto gap=[&](double t){const auto p=mount-up*t;return p.y-radius-ground.sample(p).height;};
    double lo=-radius;
    if(gap(lo)<0)return std::nullopt;
    // At most 48 samples, then 14 bisections; no unbounded ray work.
    constexpr int divisions=48;
    for(int i=1;i<=divisions;++i){
        double hi=-radius+(max_length+radius)*double(i)/divisions;
        if(gap(hi)<=0){
            for(int j=0;j<14;++j){const double mid=(lo+hi)*0.5;if(gap(mid)>0)lo=mid;else hi=mid;}
            return hit(hi);
        }
        lo=hi;
    }
    return std::nullopt;
}
} // namespace cv::physics
