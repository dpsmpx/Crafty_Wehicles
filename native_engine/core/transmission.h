#pragma once
#include "part_settings.h"
namespace cv::physics {
struct GearOutput {double demand{},multiplier=1;bool brake{},blocked{};int gear=5;};
// Normalize the two signed requests together before the gearbox. A turn
// consumes the same motor/gear budget as driving. Positive yaw drives -X
// forward, even in reverse. A single driven line cannot produce a pivot.
struct TrackInput {
    double throttle,turn;
    // Progressive governor on the turning request only. Opposite input
    // remains available to arrest a spin. Never write the chassis velocity.
    static double governed_turn(double steer,double yaw_rate){
        constexpr double full_rate=1.15;
        if(steer==0)return 0;
        const double ratio=yaw_rate/(full_rate*steer);
        return steer*std::clamp((1-ratio)/0.4,0.0,1.0);
    }
    double peak()const{
        return std::copysign(std::min(1.0,std::abs(throttle)+std::abs(turn)),throttle<0?-1.0:1.0);
    }
    double share(double x,double low,double high)const{
        const double sum=std::abs(throttle)+std::abs(turn);
        if(sum<1e-10)return 0;
        const double side=high-low<1e-8?0:std::clamp((2*x-low-high)/(high-low),-1.0,1.0);
        return (throttle-side*turn)/(throttle<0?-sum:sum);
    }
};
class Transmission {
    enum class Mode {direct,automatic,manual};
    Mode mode_=Mode::direct;
    bool differential_=false,rotational_=false,tracked_=false;
    std::array<double,4> force_{1.45,1.15,0.90,0.68},speed_{8,15,24,35};
    int gear_=1;
    double shift_left_=0;
public:
    explicit Transmission(const domain::Settings& settings={}){
        auto it=settings.find("transmission");if(it==settings.end())return;
        const auto get=[&](const char* key,std::string_view fallback)->std::string_view{
            auto x=it->second.find(key);if(x==it->second.end())return fallback;
            auto p=std::get_if<std::string>(&x->second);return p?std::string_view(*p):fallback;
        };
        auto mode=get("mode","direct"),profile=get("profile","road");
        const auto steering=get("steering_mode","axle");
        tracked_=steering=="tracked";
        differential_=tracked_||steering=="differential";
        rotational_=get("tire_model","force")=="rotational";
        if(mode=="auto")mode_=Mode::automatic;
        else if(mode=="manual")mode_=Mode::manual;
        if(profile=="crawl"){force_={1.80,1.40,1.05,0.80};speed_={5,10,16,24};}
        else if(profile=="sport"){force_={1.25,1.05,0.85,0.72};speed_={11,20,31,45};}
    }
    bool differential()const{return differential_;}
    bool tracked()const{return tracked_;}
    bool rotational()const{return rotational_;}
    // Reduce the inner side only. No turn can create extra motor force,
    // and throttle remains required (no unpowered stationary pivot).
    static double differential_share(double x,double low,double high,double steer){
        if(high-low<1e-8)return 1;
        const double side=std::clamp((2*x-low-high)/(high-low),-1.0,1.0);
        return 1-std::max(0.0,side*std::clamp(steer,-1.0,1.0));
    }
    bool shift(int direction){
        if(mode_!=Mode::manual||shift_left_>0||(direction!=1&&direction!=-1))return false;
        int target=std::clamp(gear_+direction,0,4);if(target==gear_)return false;
        gear_=target;shift_left_=0.25;return true;
    }
    GearOutput step(double throttle,double signed_speed,double dt,bool braking){
        if(!std::isfinite(throttle)||!std::isfinite(signed_speed)||!std::isfinite(dt)||dt<=0||dt>1)return {0,0,true,false,5};
        throttle=std::clamp(throttle,-1.0,1.0);
        if(mode_==Mode::direct)return {braking?0:throttle,1,braking,false,5};
        shift_left_=std::max(0.0,shift_left_-dt);
        if(mode_==Mode::automatic&&shift_left_<=0){
            int old=gear_;
            if(throttle<0)gear_=1;
            else if(gear_<4&&signed_speed>=speed_[static_cast<std::size_t>(gear_-1)]*0.86&&throttle>0.05&&!braking)++gear_;
            else if(gear_>1&&signed_speed<speed_[static_cast<std::size_t>(gear_-2)]*0.64)--gear_;
            if(old!=gear_)shift_left_=0.25;
        }
        int shown=gear_>0&&throttle<0&&signed_speed<=2?-1:gear_;
        if(gear_==0)return {0,0,braking,false,shown};
        if(braking)return {0,0,true,false,shown};
        if((throttle<0&&signed_speed>2)||(throttle>0&&signed_speed<-2))return {0,0,true,true,shown};
        if(shift_left_>0)return {0,0,false,false,shown};
        double limit=throttle<0?6:speed_[static_cast<std::size_t>(gear_-1)];
        double factor=throttle<0?1:force_[static_cast<std::size_t>(gear_-1)];
        return {throttle*std::clamp((limit-std::abs(signed_speed))/(limit*0.18),0.0,1.0),factor,false,false,shown};
    }
};
} // namespace cv::physics
