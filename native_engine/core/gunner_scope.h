#pragma once
#include "render_weapon_guides.h"

namespace cv::play {
using namespace cv::physics;

// Only the live view is placed at the firing port. The chase camera remains
// available to recording, audio and third-person view at its original zoom.
class GunnerScope {
    bool active_{};
    double pitch_{},magnification_=3;
    render::OrbitCamera view_;
    std::optional<TurretSight> primary_;
public:
    bool active()const{return active_;}
    double magnification()const{return magnification_;}
    std::optional<double> elevation()const{return active_?std::optional<double>{-pitch_}:std::nullopt;}
    const render::OrbitCamera& view(const render::OrbitCamera& chase)const{
        return primary_?view_:chase;
    }
    void close(){active_=false;primary_.reset();}
    void open(){active_=true;pitch_=0;magnification_=3;}
    void input(render::OrbitCamera& chase,double yaw,double pitch,double zoom,bool locked){
        if(!active_){chase.orbit(yaw,pitch);chase.zoom(zoom);return;}
        if(!locked)chase.orbit(yaw/magnification_,0);
        if(std::isfinite(pitch))pitch_=std::clamp(pitch_+pitch/magnification_,-TurretAim::raise_limit,-TurretAim::depression);
        if(std::isfinite(zoom)&&zoom>0)magnification_=std::clamp(magnification_/zoom,2.0,5.0);
    }
    TurretAim aim(double yaw,std::optional<Vec3> target={})const{
        auto result=target?TurretAim::at(*target):TurretAim::camera(yaw);
        result.elevation=elevation();
        return result;
    }
    // Hide only the sight's own rotating assembly in the live draw pass.
    // Other parts, including obstructing parts of this vehicle, remain solid.
    std::optional<render::Key> prepare(render::OrbitCamera& chase,const Vehicle& vehicle,unsigned group,
                                       const Ground& ground,std::uint32_t player,std::optional<Vec3> target={}){
        if(!active_)return std::nullopt;
        const auto sights=vehicle.turret_sights(group,ground);
        if(sights.empty()){close();return std::nullopt;}
        primary_=sights.front();
        const auto origin=primary_->ray.start;
        if(target){
            const auto offset=*target-origin;
            if(std::hypot(offset.x,offset.z)>1e-6)chase.yaw=std::atan2(-offset.x,-offset.z);
        }
        view_.yaw=chase.yaw;view_.pitch=pitch_;
        view_.fov=2*std::atan(std::tan(chase.fov/2)/magnification_);
        view_.target={};
        view_.target=origin-view_.eye();
        return render::Key{render::Kind::part,primary_->part,0,player};
    }
    template<class IsEnemy>
    void draw(render::Batches& out,IsEnemy enemy)const{
        if(!primary_)return;
        const render::SightPlane plane(view_);
        // The fixed scale indicates camera bearing. The colored mark uses
        // the actual barrel direction and can lag or reach a mechanical stop.
        const auto center=view_.eye()-plane.back*0.2;
        const double unit=plane.scale(view_,center);
        const Vec3 bright{2.1,2.3,2.35},ink{0.03,0.04,0.05};
        const auto tick=[&](double x,double y,double w,double h){
            const auto at=center+(plane.right*x+plane.up*y)*unit;
            plane.strip(out,at,w+2,h+2,unit,ink);
            plane.strip(out,at+plane.back*unit,w,h,unit,bright);
        };
        for(double side:{-1.0,1.0}){
            tick(side*129,0,174,2);
            if(side<0)tick(0,-97,2,110);
            for(int i=1;i<=5;++i)tick(side*36*i,0,2,i%2?12:20);
            for(int i=1;i<=(side<0?3:1);++i)tick(0,side*36*i,i%2?12:20,2);
        }
        tick(0,0,3,3);
        const auto& ray=primary_->ray;
        const auto direction=ray.end-ray.start;
        const auto forward=-dot(direction,plane.back);
        const auto dx=dot(direction,plane.right),dy=dot(direction,plane.up);
        const auto span=std::hypot(dx,dy);
        const auto radius=forward*std::tan(view_.fov/2);
        if(forward<=0||span>radius*0.84){
            // A chevron at the edge points towards an off-screen barrel.
            const auto axis=span>1e-8?(plane.right*dx+plane.up*dy)/span:plane.right;
            const auto tip=center+axis*(300*unit);
            for(double side:{-1.0,1.0})
                render::append_link(out,tip,tip-axis*(14*unit)+cross(plane.back,axis)*(side*10*unit),2*unit,{2.4,1.6,0.24});
            return;
        }
        const auto mark=center+(plane.right*dx+plane.up*dy)*(360*unit/radius)+plane.back*(3*unit);
        render::append_crosshair(out,plane,mark,unit,*primary_,enemy(ray.target));
    }
};
}
