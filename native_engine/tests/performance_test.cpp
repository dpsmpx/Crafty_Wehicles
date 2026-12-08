#include "performance_monitor.h"
#include <cstdlib>
#include <iostream>
#include <sstream>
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
    check(m.snapshot().window_over_budget==2048&&m.snapshot().total_frames==3000&&m.snapshot().long_intervals==0,"strict budget versus long interval");
    f.ms=17;auto long_frame=m.record(f);check(long_frame&&long_frame->long_interval&&!long_frame->stutter,"long interval without stall");
    f.ms=8;for(int i=0;i<2048;++i)check(bool(m.record(f)),"overwrite ring");
    s=m.snapshot();check(s.window_over_budget==0&&s.window_long_intervals==0&&s.long_intervals==1&&s.over_budget==3001&&s.total_frames==5049,"rolling counters expire independently");
    check(pacing_target(0,90,false)==90&&pacing_target(0,0,false)==120&&pacing_target(120,60,true)==60&&pacing_target(120,60,false)==120&&pacing_target(30,120,true)==30,"pacing reference");
    m.set_target(60);check(m.snapshot().count==0&&m.snapshot().total_frames==0,"new target resets observation epoch");
    f.ms=16.7;auto jitter=m.record(f);check(jitter&&jitter->over_budget&&!jitter->long_interval,"small vsync jitter is not a long interval");
    m.set_target(60);check(m.snapshot().count==1,"unchanged target retains observations");
    m.reset();check(m.snapshot().window_over_budget==0&&m.snapshot().window_long_intervals==0,"reset clears window");
    std::ostringstream offline,editor,lan,invalid;
    write_simulation_metrics(offline,false,false,240,2,2000);
    check(offline.str()==" physics_hz=120 dropped=2 mode=play lan=0","offline tick rate");
    write_simulation_metrics(editor,true,false,0,0,2000);
    check(editor.str()==" physics_hz=N/A dropped=N/A mode=edit lan=0","editor tick rate unavailable");
    write_simulation_metrics(lan,false,true,0,0,2000);
    check(lan.str()==" physics_hz=N/A dropped=N/A mode=play lan=1","LAN tick rate unavailable");
    write_simulation_metrics(invalid,false,false,0,0,0);
    check(invalid.str().find("physics_hz=N/A")!=std::string::npos,"no division by zero");
    struct Sample {
        double total_ms=10,integrate_ms=1,ccd_ms=2,contacts_ms=3,solve_ms=4;
        unsigned box_tests=12,sweep_tests=3,swept_index_builds=1,index_rebuilds=2,index_refits=4;
    };
    WorldTickMetrics first,second,combined;
    first.observe(Sample{});Sample cheap;cheap.total_ms=5;cheap.solve_ms=1;cheap.box_tests=4;
    second.observe(cheap);second.observe(cheap);
    combined.merge(first);combined.merge(second);
    check(combined.count==3&&combined.total==20&&combined.maximum==10&&combined.over_budget==1&&combined.sat==20,"tick weighted aggregation");
    std::ostringstream sample_out,empty_out;
    combined.write(sample_out);WorldTickMetrics{}.write(empty_out);
    check(sample_out.str().find("world_tick_samples=3 world_tick_ms=6.66667 world_tick_max_ms=10")!=std::string::npos,"tick summary");
    check(empty_out.str().find("world_tick_samples=0 world_tick_ms=N/A")!=std::string::npos,"no stale physics metrics");
    std::cout<<"performance checks passed\n";
}
