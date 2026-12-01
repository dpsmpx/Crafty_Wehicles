#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
namespace cv::net {
// Only local monotonic timestamps are used. RTT includes TCP queueing,
// host scheduling and client polling; snapshot variation is not one-way
// latency or packet loss. Neither value affects the authoritative world.
class LinkTelemetry {
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
private:
    std::optional<double> rtt_,jitter_,last_rtt_,arrival_variation_;
    std::optional<Time> received_;
    std::uint64_t last_tick_{},samples_{},timeouts_{},snapshot_samples_{},gap_events_{};
    static double milliseconds(Time a,Time b){return std::chrono::duration<double,std::milli>(b-a).count();}
public:
    void echo(Time sent,Time now){
        if(now<sent)return;
        const double sample=milliseconds(sent,now);
        if(last_rtt_){
            const double delta=std::abs(sample-*last_rtt_);
            jitter_=jitter_.value_or(0)+(delta-jitter_.value_or(0))/8;
        }
        last_rtt_=sample;rtt_=rtt_?*rtt_+(sample-*rtt_)/8:sample;++samples_;
    }
    void timeout(){++timeouts_;}
    void snapshot(std::uint64_t tick,Time now){
        if(received_){
            if(tick<=last_tick_||now<*received_)return;
            const auto gap=tick-last_tick_;
            if(gap>6)++gap_events_;
            const double difference=std::abs(milliseconds(*received_,now)-double(gap)*1000/120);
            arrival_variation_=arrival_variation_?*arrival_variation_+(difference-*arrival_variation_)/8:difference;
        }
        last_tick_=tick;received_=now;++snapshot_samples_;
    }
    std::optional<double> rtt()const{return rtt_;}
    std::optional<double> jitter()const{return jitter_;}
    std::optional<double> arrival_variation()const{return arrival_variation_;}
    std::optional<double> snapshot_age(Time now=Clock::now())const{
        if(!received_||now<*received_)return std::nullopt;
        return milliseconds(*received_,now);
    }
    std::uint64_t samples()const{return samples_;}
    std::uint64_t timeouts()const{return timeouts_;}
    std::uint64_t snapshot_samples()const{return snapshot_samples_;}
    std::uint64_t gap_events()const{return gap_events_;}
};
}
