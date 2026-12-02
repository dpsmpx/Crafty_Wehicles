#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace cv::play {
// Presentation only. Accumulate every simulated tick, not merely the last
// report in a rendered frame. Multiple events of a type deliberately coalesce.
struct AudioFrame {
    enum Cue : unsigned { pulse=1, impact=2, goal=4, success=8, failure=16, coupling=32, mechanism=64, remote_pulse=128 };
    unsigned cues=0, engine=0, remote_gain=0, remote_pan=50;
    unsigned rolling=0,rolling_gain=0,rolling_pan=50;
    unsigned remote_equipment=0,equipment_gain=0,equipment_pan=50;
    std::uint64_t packed()const{
        using U=std::uint64_t;
        return U(cues&255u)|(U(std::min(engine,100u))<<8)|(U(std::min(remote_gain,100u))<<15)|(U(std::min(remote_pan,100u))<<22)
            |(U(std::min(rolling,100u))<<29)|(U(std::min(rolling_gain,100u))<<36)|(U(std::min(rolling_pan,100u))<<43)
            |(U(remote_equipment&3u)<<50)|(U(std::min(equipment_gain,100u)*31u/100u)<<52)|(U(std::min(equipment_pan,100u)*31u/100u)<<57);
    }
    void observe(double force,double speed,bool fired,bool damaged){
        if(fired)cues|=pulse;
        if(damaged)cues|=impact;
        engine=0;
        if(std::isfinite(force)&&std::isfinite(speed)&&std::abs(force)>1)
            engine=static_cast<unsigned>(std::clamp(22.0+std::abs(speed)*3.0+std::min(std::abs(force)/500.0,30.0),0.0,100.0));
    }
    void objective(unsigned before,unsigned after,bool ended,bool won){
        if(after>before)cues|=goal;
        if(ended){cues|=won?success:failure;engine=0;}
    }
};
}
