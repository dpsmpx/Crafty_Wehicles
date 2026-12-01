#include "performance_monitor.h"
#include <cstdlib>
#include <iostream>
using namespace cv::diagnostics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    constexpr auto pre=defaults(Channel::prerelease),rel=defaults(Channel::release);
    static_assert(pre.fps_limit==0&&!pre.vsync&&pre.extended_log&&pre.extended_overlay&&pre.stutter_log);
    static_assert(rel.fps_limit==120&&rel.vsync&&!rel.extended_log&&!rel.extended_overlay&&!rel.stutter_log);
    Monitor m;check(m.snapshot().count==0,"empty");
    Frame f;f.ms=8;
    for(int i=0;i<2000;++i)check(bool(m.record(f)),"normal");
    auto s=m.snapshot();check(s.fps==125&&s.low1==125&&s.low01==125&&s.over_budget==0,"normal statistics");
    f.ms=110;f.dropped_ticks=3;
    auto e=m.record(f);check(e&&e->over_budget&&e->stutter&&e->freeze&&e->physics_overrun,"lag event");
    s=m.snapshot();check(s.stutters==1&&s.freezes==1&&s.dropped_ticks==3&&s.max_ms==110&&s.low01<s.low1,"slow frames");
    check(m.latest()&&!m.latest()->gpu_percent&&!m.latest()->resident_bytes,"unavailable metrics");
    f.gpu_percent=101;check(!m.record(f)&&m.snapshot().count==2001,"invalid metrics");
    m.reset();check(m.snapshot().count==0&&!m.latest(),"reset");
    f=Frame{};f.ms=10;
    for(int i=0;i<3000;++i)check(bool(m.record(f)),"ring");
    check(m.snapshot().count==2048&&m.snapshot().over_budget==3000,"bounded history");
    std::cout<<"performance checks passed\n";
}
