#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <vector>
namespace cv::diagnostics {
// Distribution channel is not the CMake optimization/debug configuration.
// Signed prereleases must still use optimized Release compilation.
enum class Channel {prerelease,release};
struct Policy {
    unsigned fps_limit;
    bool vsync,extended_overlay,extended_log,stutter_log;
};
constexpr Policy defaults(Channel c){
    return c==Channel::prerelease?Policy{0,false,true,true,true}:Policy{120,true,false,false,false};
}
struct Frame {
    double ms{};
    std::optional<double> cpu_ms{},gpu_ms{};
    std::optional<double> cpu_percent{},gpu_percent{};
    std::optional<std::uint64_t> resident_bytes{};
    unsigned physics_ticks{},dropped_ticks{};
};
inline bool metric(std::optional<double> v,double max){
    return !v||(std::isfinite(*v)&&*v>=0&&*v<=max);
}
// A strict over-budget interval is not proof of a missed display present.
// A long interval is a pacing estimate (not a platform presentation counter).
struct Event {bool over_budget{},stutter{},freeze{},physics_overrun{},long_interval{};};
inline double pacing_target(unsigned cap,double refresh_hz,bool vsync_requested){
    const bool known=std::isfinite(refresh_hz)&&refresh_hz>=1&&refresh_hz<=1000;
    const double display=known?refresh_hz:120.0;
    if(!cap)return display;
    return vsync_requested?std::min(static_cast<double>(cap),display):static_cast<double>(cap);
}
// Host-testable journal fields. LAN receives snapshots, not local authoritative
// simulation ticks, and editor frames do not represent driving physics.
inline void write_simulation_metrics(std::ostream& out,bool editing,bool lan,
                                     std::uint64_t ticks,std::uint64_t dropped,double ms){
    out<<" physics_hz=";
    if(!editing&&!lan&&std::isfinite(ms)&&ms>0)out<<1000.0*static_cast<double>(ticks)/ms;
    else out<<"N/A";
    out<<" dropped=";
    if(!editing&&!lan)out<<dropped;else out<<"N/A";
    out<<" mode="<<(editing?"edit":"play")<<" lan="<<(lan?1:0);
}
// Exact per-world-step telemetry, not frame-weighted last-report sampling.
struct WorldTickMetrics {
    std::uint64_t count{},over_budget{},sat{},ccd{},swept_builds{},index_builds{},index_refits{};
    double total{},integrate{},sweep{},contacts{},solve{},maximum{};
    template<class Report> void observe(const Report& r){
        ++count;over_budget+=r.total_ms>1000.0/120.0;
        total+=r.total_ms;integrate+=r.integrate_ms;sweep+=r.ccd_ms;
        contacts+=r.contacts_ms;solve+=r.solve_ms;maximum=std::max(maximum,r.total_ms);
        sat+=r.box_tests;ccd+=r.sweep_tests;swept_builds+=r.swept_index_builds;
        index_builds+=r.index_rebuilds;index_refits+=r.index_refits;
    }
    void merge(const WorldTickMetrics& m){
        count+=m.count;over_budget+=m.over_budget;total+=m.total;integrate+=m.integrate;
        sweep+=m.sweep;contacts+=m.contacts;solve+=m.solve;maximum=std::max(maximum,m.maximum);
        sat+=m.sat;ccd+=m.ccd;swept_builds+=m.swept_builds;index_builds+=m.index_builds;index_refits+=m.index_refits;
    }
    void write(std::ostream& out)const{
        out<<" world_tick_samples="<<count;
        const double divisor=count?static_cast<double>(count):1.0;
        const auto field=[&](const char* name,double value){
            out<<' '<<name<<'=';
            if(count)out<<value;else out<<"N/A";
        };
        field("world_tick_ms",count?total/divisor:0);
        field("world_tick_max_ms",maximum);
        field("world_integrate_ms",count?integrate/divisor:0);
        field("world_ccd_ms",count?sweep/divisor:0);
        field("world_contacts_ms",count?contacts/divisor:0);
        field("world_solve_ms",count?solve/divisor:0);
        field("world_over_budget_pct",count?100.0*static_cast<double>(over_budget)/divisor:0);
        field("world_sat_avg",count?double(sat)/divisor:0);
        field("world_sweep_avg",count?double(ccd)/divisor:0);
        field("world_swept_builds_avg",count?double(swept_builds)/divisor:0);
        field("world_index_builds_avg",count?double(index_builds)/divisor:0);
        field("world_index_refits_avg",count?double(index_refits)/divisor:0);
    }
};
struct Summary {
    std::size_t count{};
    double fps{},low1{},low01{},p99_ms{},max_ms{};
    std::uint64_t over_budget{},stutters{},freezes{},dropped_ticks{},long_intervals{},total_frames{};
    std::size_t window_over_budget{},window_long_intervals{};
    double budget_ms{};
};
// O(1) recording with bounded memory. Sort only on explicit snapshot request.
// 2048 frames provide at least two samples for the slowest 0.1% when full.
class Monitor {
    static constexpr std::size_t capacity=2048;
    std::array<double,capacity> frames_{};
    std::array<Event,capacity> events_{};
    std::size_t next_{},count_{};
    double budget_;
    std::uint64_t over_{},stutter_{},freeze_{},dropped_{},long_{},total_{};
    std::size_t window_over_{},window_long_{};
    std::optional<Frame> latest_;
public:
    explicit Monitor(double target_hz=120):budget_(1000.0/(std::isfinite(target_hz)&&target_hz>=1&&target_hz<=1000?target_hz:120)){}
    void set_target(double hz){
        const double next=1000.0/(std::isfinite(hz)&&hz>=1&&hz<=1000?hz:120);
        if(std::abs(next-budget_)>1e-6){budget_=next;reset();}
    }
    std::optional<Event> record(const Frame& f){
        if(!std::isfinite(f.ms)||f.ms<=0||f.ms>3600000||!metric(f.cpu_ms,3600000)||!metric(f.gpu_ms,3600000)||!metric(f.cpu_percent,100)||!metric(f.gpu_percent,100))return std::nullopt;
        Event e{f.ms>budget_,f.ms>std::max(25.0,2*budget_),f.ms>=100,f.dropped_ticks>0,f.ms>1.5*budget_};
        if(count_==capacity){
            window_over_-=events_[next_].over_budget;
            window_long_-=events_[next_].long_interval;
        }
        frames_[next_]=f.ms;events_[next_]=e;next_=(next_+1)%capacity;count_=std::min(count_+1,capacity);
        window_over_+=e.over_budget;window_long_+=e.long_interval;
        over_+=e.over_budget;stutter_+=e.stutter;freeze_+=e.freeze;dropped_+=f.dropped_ticks;
        long_+=e.long_interval;++total_;
        latest_=f;return e;
    }
    const std::optional<Frame>& latest()const{return latest_;}
    Summary snapshot()const{
        Summary s;
        s.count=count_;s.over_budget=over_;s.stutters=stutter_;s.freezes=freeze_;s.dropped_ticks=dropped_;
        s.long_intervals=long_;s.total_frames=total_;s.window_over_budget=window_over_;s.window_long_intervals=window_long_;s.budget_ms=budget_;
        if(!count_)return s;
        std::vector<double> sorted(frames_.begin(),frames_.begin()+static_cast<std::ptrdiff_t>(count_));
        std::sort(sorted.begin(),sorted.end());
        double total=0;for(auto v:sorted)total+=v;
        s.fps=1000*static_cast<double>(count_)/total;
        const auto low=[&](double fraction){
            auto n=std::max<std::size_t>(1,static_cast<std::size_t>(std::ceil(static_cast<double>(count_)*fraction)));
            double sum=0;for(std::size_t i=0;i<n;++i)sum+=sorted[count_-1-i];
            return 1000*static_cast<double>(n)/sum;
        };
        s.low1=low(0.01);s.low01=low(0.001);
        s.p99_ms=sorted[static_cast<std::size_t>(std::ceil(static_cast<double>(count_)*0.99))-1];
        s.max_ms=sorted.back();return s;
    }
    void reset(){next_=count_=window_over_=window_long_=0;over_=stutter_=freeze_=dropped_=long_=total_=0;latest_.reset();}
};
} // namespace cv::diagnostics
