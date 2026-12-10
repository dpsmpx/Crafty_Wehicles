#pragma once
#include "lan_session.h"
#include "convoy_session.h"
#include "fixed_step.h"
#include "match_journal.h"
#include <memory>
#include <sstream>
#include <iomanip>
namespace cv::net {
// Owner-thread-only headless runtime; no renderer, Activity, or JNI dependency.
struct DedicatedConfig {
    std::uint16_t port=27851;
    unsigned capacity=8,grace_seconds=30;
    bool lan{},discover{},cooperative{},highland{};
    Competition competition=Competition::none;
    std::string code;
};
inline std::optional<maps::Definition> dedicated_map(std::string_view bytes,bool cooperative){
    if(bytes.empty()||bytes.size()>json::max_bytes)return std::nullopt;
    maps::Definition map;
    if(!maps::decode(bytes,map)||!maps::valid(map))return std::nullopt;
    const auto& terrain=map.terrain;
    if(map.spawn.x<terrain.x||map.spawn.z<terrain.z||
       map.spawn.x>terrain.x+(terrain.nx-1)*terrain.spacing||
       map.spawn.z>terrain.z+(terrain.nz-1)*terrain.spacing)return std::nullopt;
    auto wire=maps::encode(map);
    if(!wire||wire->size()>max_snapshot-16||(cooperative&&!CoopCargo::create(map)))return std::nullopt;
    return map;
}
class DedicatedRoom {
    SocketRuntime runtime_;
    std::optional<LanHost> host_;
    core::FixedStep clock_;
    MatchJournal journal_;
    std::uint32_t written_round_{};
    bool failed_{};
    bool requested_discovery_{},custom_map_{},lan_enabled_{};
    std::uint64_t measured_ticks_{},window_ticks_{},window_dropped_{},long_gaps_{};
    double window_seconds_{},window_work_ms_{},window_max_ms_{},actual_hz_{},mean_ms_{},max_ms_{},load_percent_{};
    std::uint64_t last_window_dropped_{},over_budget_ticks_{};
    double lifetime_max_ms_{};
    DedicatedRoom()=default;
public:
    static std::unique_ptr<DedicatedRoom> create(DedicatedConfig config,std::uint64_t epoch,const std::string& journal_path={},std::string_view map_bytes={}){
        if(!epoch||config.capacity<1||config.capacity>8||config.grace_seconds>30||
           static_cast<unsigned>(config.competition)>7||
           (config.highland&&(config.competition!=Competition::duel&&config.competition!=Competition::teams&&config.competition!=Competition::highland_capture))||
           (config.competition==Competition::highland_capture&&!config.highland)||
           (config.cooperative&&config.competition!=Competition::none)||
           (config.discover&&!config.lan)||(!map_bytes.empty()&&config.competition!=Competition::none))return {};
        if(config.competition!=Competition::none)config.capacity=match_capacity(config.competition);
        auto room=std::unique_ptr<DedicatedRoom>(new DedicatedRoom());
        if(!room->runtime_.ready())return {};
        auto map=map_bytes.empty()?std::optional<maps::Definition>(config.highland?play::highland_battlefield():config.cooperative?play::convoy_yard():play::match_yard()):dedicated_map(map_bytes,config.cooperative);
        if(!map)return {};
        room->custom_map_=!map_bytes.empty();
        const std::string_view bind=config.lan?"0.0.0.0":"127.0.0.1";
        room->host_=LanHost::create(*map,epoch,bind,config.port,config.cooperative,config.capacity,room->custom_map_,config.competition,
                                   std::uint64_t(config.grace_seconds)*120,config.code,config.highland);
        if(!room->host_)return {};
        room->host_->enable_dedicated_build_admin();
        if(!journal_path.empty()){
            if(!room->journal_.open(journal_path))return {};
        }
        room->requested_discovery_=config.discover;room->lan_enabled_=config.lan;
        if(config.discover)room->host_->enable_discovery(bind);
        return room;
    }
    const LanHost& host()const{return *host_;}
    // Local owner command, never part of status, history, discovery or protocol.
    std::optional<std::string> invitation()const{
        if(failed_||!lan_enabled_||!host_||host_->admission_locked()||!host_->port())return std::nullopt;
        return std::to_string(*host_->port())+"\n"+host_->local_invitation_code();
    }
#ifdef CV_NETWORK_TEST_HOOKS
    bool test_place(PlayerId id,Vec3 center,Vec3 velocity={}){return host_->test_place(id,center,velocity);}
#endif
    bool advance(std::chrono::nanoseconds elapsed){
        if(failed_)return false;
        const double seconds=std::max(0.0,std::chrono::duration<double>(elapsed).count());
        if(seconds>0.1)++long_gaps_;
        window_seconds_+=seconds;
        const auto dropped_before=clock_.dropped_ticks();
        const auto n=clock_.advance(elapsed);
        window_dropped_+=clock_.dropped_ticks()-dropped_before;
        for(unsigned i=0;i<n;++i){
            const auto begin=std::chrono::steady_clock::now();
            if(!host_->tick()){failed_=true;return false;}
            if(journal_.enabled())for(const auto& record:host_->history())if(record.round>written_round_){
                if(!journal_.append(record)){failed_=true;return false;}
                written_round_=record.round;
            }
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            ++measured_ticks_;++window_ticks_;window_work_ms_+=ms;window_max_ms_=std::max(window_max_ms_,ms);
            lifetime_max_ms_=std::max(lifetime_max_ms_,ms);
            if(ms>1000.0/120.0)++over_budget_ticks_;
        }
        if(window_seconds_>=1.0){
            actual_hz_=double(window_ticks_)/window_seconds_;
            mean_ms_=window_ticks_?window_work_ms_/double(window_ticks_):0;
            max_ms_=window_max_ms_;load_percent_=100*window_work_ms_/(window_seconds_*1000);
            last_window_dropped_=window_dropped_;window_ticks_=window_dropped_=0;window_seconds_=window_work_ms_=window_max_ms_=0;
        }
        return true;
    }
    double actual_hz()const{return actual_hz_;}
    std::uint64_t dropped_ticks()const{return clock_.dropped_ticks();}
    std::uint64_t long_gaps()const{return long_gaps_;}
    void lock(bool enabled){host_->lock_admission(enabled);}
    bool kick(PlayerId id){return host_->kick(id);}
    bool build_permission(PlayerId id,bool allowed){return host_->set_dedicated_build(id,allowed);}
    bool clear_construction(){return host_->dedicated_cleanup();}
    std::string status()const{
        std::ostringstream out;
        out<<std::fixed<<std::setprecision(2);
        out<<"Map "<<(custom_map_?"imported":host_->highland()?"Highland battlefield":"built-in")<<" | TCP port "<<host_->port().value_or(0)<<" | epoch "<<host_->epoch()<<"\n"
           <<"Simulation 120 Hz | tick "<<host_->host().tick()<<" | dropped "<<clock_.dropped_ticks()<<"\n"
           <<"Actual "<<actual_hz_<<" Hz | tick mean "<<mean_ms_<<" ms | max "<<max_ms_<<" ms | worker load "<<load_percent_<<"%\n"
           <<"Last window dropped "<<last_window_dropped_<<" | gaps >100 ms "<<long_gaps_<<" | measured ticks "<<measured_ticks_<<"\n"
           <<"Lifetime tick max "<<lifetime_max_ms_<<" ms | over 8.33 ms "<<over_budget_ticks_<<"\n"
           <<"Players "<<host_->host().arena().vehicles().size()<<"/"<<host_->capacity()
           <<" | reserved "<<host_->reserved()<<" | sockets "<<host_->connections()<<"\n"
           <<"Admission "<<(host_->admission_locked()?"locked":"open")<<" | code "<<(host_->code_required()?"required":"off")<<" | refused "<<host_->refused_joins()<<" | socket rejects "<<host_->refused_sockets()<<" | discovery "
           <<(host_->discovery_endpoint()?"enabled":requested_discovery_?"unavailable":"off")<<"\n"
           <<"Mode "<<competition_name(host_->competition())<<" | round "<<host_->round()<<" | phase "<<static_cast<unsigned>(host_->match_phase())
           <<" | countdown ticks "<<host_->countdown()<<" | elapsed "<<host_->match_elapsed()/120<<" s | history "<<host_->history().size()<<"\n"
           <<"TLS 1.3 | wire TX "<<host_->wire_tx()<<" B | RX "<<host_->wire_rx()<<" B\n"
           <<"Delta builds/reuses "<<host_->delta_builds()<<"/"<<host_->delta_reuses()<<" | no-peer publication skips "<<host_->skipped_state_ticks()<<"\n"
           <<"Adaptive peers "<<host_->throttled_peers()<<" | state skips "<<host_->adaptive_skips()<<" | queue deferrals "<<host_->deferred_frames()<<"\n"
           <<"Keyframes "<<host_->keyframes()<<" | deltas "<<host_->deltas()<<" | TX peak "<<host_->peak_pending()<<" B\nPlayers:";
        for(const auto& [id,v]:host_->host().arena().vehicles()){(void)v;out<<" #"<<id;}
        if(is_race(host_->competition()))for(const auto& member:host_->match_members())out<<"\nRacer #"<<member.id<<" | gates "<<member.checkpoints<<"/"<<gate_count(host_->competition())<<" | finish ticks "<<member.finish_tick;
        if(is_capture(host_->competition())){const auto& score=host_->capture_state();out<<"\nControl ticks "<<score.first<<" : "<<score.second<<" / "<<capture_target<<" | occupancy "<<score.occupancy;for(unsigned zone=0;zone<capture_x.size();++zone)out<<" | "<<capture_zone_name(zone)<<": "<<capture_occupancy_name(score.zone(zone));}
        if(host_->cargo())out<<"\nCargo "<<host_->cargo()->completed()<<"/"<<host_->cargo()->total();
        out<<"\nJournal "<<(journal_.enabled()?"enabled":"off")<<" | "<<journal_.bytes()<<" B | segments "<<journal_.segment_count()<<"/"<<MatchJournal::segments;
        if(journal_.failed())out<<" | WRITE FAILED / FULL";
        out<<"\n"<<host_->diagnostic_text();
        return out.str();
    }
    // Bounded, versioned local presentation snapshot, never a network packet.
    std::string dashboard()const{
        std::ostringstream out;
        out<<"SERVER_UI1\t"<<host_->port().value_or(0)<<"\t"<<host_->capacity()<<"\t"
           <<unsigned(host_->admission_locked())<<"\t"<<unsigned(host_->code_required())<<"\t"
           <<unsigned(host_->discovery_endpoint().has_value())<<"\t"<<journal_.bytes()<<"\t"<<journal_.segment_count()<<"\t"<<unsigned(journal_.failed())<<"\t"<<unsigned(host_->dedicated_build_admin())<<"\t"<<unsigned(host_->guest_build_allowed());
        for(const auto& [id,v]:host_->host().arena().vehicles()){
            (void)v;out<<"\n"<<id<<"\t"<<unsigned(host_->player_reserved(id))<<"\t"<<unsigned(host_->guest_build_allowed(id));
        }
        return out.str();
    }
    std::string history_text()const{
        std::string out;
        for(const auto& record:host_->history()){out+=history_json(record);out+='\n';}
        return out;
    }
};
}
