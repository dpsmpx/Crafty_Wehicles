#pragma once
#include <algorithm>
#include <cmath>
namespace cv::play {
// Presentation only. Accumulate every simulated tick, not merely the last
// report in a rendered frame. Multiple events of a type deliberately coalesce.
struct AudioFrame {
    enum Cue : unsigned { pulse=1, impact=2, goal=4, success=8, failure=16 };
    unsigned cues=0, engine=0;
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
