#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace cv::net {
// A two-snapshot presentation clock, independent of authoritative physics.
// Keep the cursor monotonic even if a faster snapshot arrives before the
// previous interpolation finishes. Never extrapolate this clock.
class PresentationClock {
    std::uint64_t newest_{};
    unsigned interval_{};
    double behind_{};
    bool initialized_{};
    std::uint64_t discontinuities_{};
public:
    static constexpr unsigned max_gap=24;
    void reset(){newest_=0;interval_=0;behind_=0;initialized_=false;}
    void observe(std::uint64_t tick,std::uint64_t gap){
        if(initialized_&&tick<=newest_)return;
        if(!initialized_||!gap||gap>max_gap||tick-newest_!=gap){
            if(initialized_)++discontinuities_;
            newest_=tick;interval_=0;behind_=0;initialized_=true;return;
        }
        // Carry the previous cursor into the new interval, clamping forward
        // to the oldest available pose if it has already been retired.
        behind_=std::min(double(gap),behind_+double(tick-newest_));
        newest_=tick;interval_=static_cast<unsigned>(gap);
    }
    void advance(double seconds){
        if(!initialized_||!std::isfinite(seconds)||seconds<=0)return;
        behind_=std::max(0.0,behind_-120.0*std::min(seconds,0.25));
    }
    double alpha()const{return interval_?std::clamp(1.0-behind_/double(interval_),0.0,1.0):1.0;}
    double delay_ms()const{return behind_*1000.0/120.0;}
    std::uint64_t discontinuities()const{return discontinuities_;}
};
}
