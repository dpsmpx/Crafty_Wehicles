#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>
namespace cv::net {
// Owner-thread policy. Observe after the transport pump, once per normal
// six-tick publication opportunity. Use hysteresis, not RTT as a bandwidth estimate.
class SnapshotPacing {
    unsigned level_{},pressure_{},quiet_{};
    std::uint64_t last_{};
public:
    static constexpr unsigned normal_ticks=6;
    unsigned interval()const{return normal_ticks<<level_;}
    bool throttled()const{return level_!=0;}
    void observe(std::size_t pending,bool replaced){
        if(pending||replaced){
            quiet_=0;
            if(++pressure_>=2){level_=std::min(2u,level_+1);pressure_=0;}
        }else{
            pressure_=0;
            if(++quiet_>=8){if(level_)--level_;quiet_=0;}
        }
    }
    bool due(std::uint64_t tick)const{return tick>=last_&&tick-last_>=interval();}
    void published(std::uint64_t tick){last_=tick;}
};
}
