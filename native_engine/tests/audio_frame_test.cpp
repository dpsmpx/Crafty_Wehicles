#include "audio_frame.h"
#include <cstdlib>
#include <limits>
using cv::play::AudioFrame;
static void check(bool value){if(!value)std::abort();}
int main(){
    AudioFrame a;
    a.observe(2000,6,true,false);
    check(a.engine>0&&a.cues==AudioFrame::pulse);
    a.observe(0,4,false,true);
    check(a.engine==0&&a.cues==(AudioFrame::pulse|AudioFrame::impact));
    a.observe(-1000000,-500,false,false);
    check(a.engine==100);
    a.objective(1,2,false,false);
    check(a.cues&AudioFrame::goal);
    a.objective(2,2,true,true);
    check(a.engine==0&&(a.cues&AudioFrame::success));
    AudioFrame b;
    b.observe(std::numeric_limits<double>::quiet_NaN(),1,false,false);
    check(b.engine==0&&b.cues==0);
    b.objective(0,0,true,false);
    check(b.cues==AudioFrame::failure);
}
