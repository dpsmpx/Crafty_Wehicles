#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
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
struct Event {bool over_budget{},stutter{},freeze{},physics_overrun{};};
struct Summary {
    std::size_t count{};
    double fps{},low1{},low01{},p99_ms{},max_ms{};
    std::uint64_t over_budget{},stutters{},freezes{},dropped_ticks{};
};
// O(1) recording with bounded memory. Sort only on explicit snapshot request.
// 2048 frames provide at least two samples for the slowest 0.1% when full.
class Monitor {
    static constexpr std::size_t capacity=2048;
    std::array<double,capacity> frames_{};
    std::size_t next_{},count_{};
    double budget_;
    std::uint64_t over_{},stutter_{},freeze_{},dropped_{};
    std::optional<Frame> latest_;
public:
    explicit Monitor(double target_hz=120):budget_(1000.0/(std::isfinite(target_hz)&&target_hz>=1&&target_hz<=1000?target_hz:120)){}
    std::optional<Event> record(const Frame& f){
        if(!std::isfinite(f.ms)||f.ms<=0||f.ms>3600000||!metric(f.cpu_ms,3600000)||!metric(f.gpu_ms,3600000)||!metric(f.cpu_percent,100)||!metric(f.gpu_percent,100))return std::nullopt;
        Event e{f.ms>budget_,f.ms>std::max(25.0,2*budget_),f.ms>=100,f.dropped_ticks>0};
        frames_[next_]=f.ms;next_=(next_+1)%capacity;count_=std::min(count_+1,capacity);
        over_+=e.over_budget;stutter_+=e.stutter;freeze_+=e.freeze;dropped_+=f.dropped_ticks;
        latest_=f;return e;
    }
    const std::optional<Frame>& latest()const{return latest_;}
    Summary snapshot()const{
        Summary s;
        s.count=count_;s.over_budget=over_;s.stutters=stutter_;s.freezes=freeze_;s.dropped_ticks=dropped_;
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
    void reset(){next_=count_=0;over_=stutter_=freeze_=dropped_=0;latest_.reset();}
};
} // namespace cv::diagnostics
