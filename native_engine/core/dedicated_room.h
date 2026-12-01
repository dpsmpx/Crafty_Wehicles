#pragma once
#include "lan_session.h"
#include "convoy_session.h"
#include "fixed_step.h"
#include <fstream>
#include <memory>
#include <sstream>
namespace cv::net {
// Owner-thread-only headless runtime; no renderer, Activity, or JNI dependency.
struct DedicatedConfig {
    std::uint16_t port=27851;
    unsigned capacity=8,grace_seconds=30;
    bool lan{},discover{},cooperative{};
    Competition competition=Competition::none;
};
class DedicatedRoom {
    SocketRuntime runtime_;
    std::optional<LanHost> host_;
    core::FixedStep clock_;
    std::ofstream journal_;
    std::uint32_t written_round_{};
    bool failed_{};
    bool requested_discovery_{};
    DedicatedRoom()=default;
public:
    static std::unique_ptr<DedicatedRoom> create(DedicatedConfig config,std::uint64_t epoch,const std::string& journal_path={}){
        if(!epoch||config.capacity<1||config.capacity>8||config.grace_seconds>30||
           static_cast<unsigned>(config.competition)>3||
           (config.cooperative&&config.competition!=Competition::none)||
           (config.discover&&!config.lan))return {};
        if(config.competition!=Competition::none)config.capacity=match_capacity(config.competition);
        auto room=std::unique_ptr<DedicatedRoom>(new DedicatedRoom());
        if(!room->runtime_.ready())return {};
        const auto map=config.cooperative?play::convoy_yard():play::match_yard();
        const std::string_view bind=config.lan?"0.0.0.0":"127.0.0.1";
        room->host_=LanHost::create(map,epoch,bind,config.port,config.cooperative,config.capacity,false,config.competition,
                                   std::uint64_t(config.grace_seconds)*120);
        if(!room->host_)return {};
        if(!journal_path.empty()){
            room->journal_.open(journal_path,std::ios::app);
            if(!room->journal_)return {};
        }
        room->requested_discovery_=config.discover;
        if(config.discover)room->host_->enable_discovery(bind);
        return room;
    }
    const LanHost& host()const{return *host_;}
    bool advance(std::chrono::nanoseconds elapsed){
        if(failed_)return false;
        const auto n=clock_.advance(elapsed);
        for(unsigned i=0;i<n;++i){
            if(!host_->tick()){failed_=true;return false;}
            if(journal_.is_open())for(const auto& record:host_->history())if(record.round>written_round_){
                journal_<<history_json(record)<<'\n';journal_.flush();
                if(!journal_){failed_=true;return false;}
                written_round_=record.round;
            }
        }
        return true;
    }
    void lock(bool enabled){host_->lock_admission(enabled);}
    bool kick(PlayerId id){return host_->kick(id);}
    std::string status()const{
        std::ostringstream out;
        out<<"TCP port "<<host_->port().value_or(0)<<" | epoch "<<host_->epoch()<<"\n"
           <<"Simulation 120 Hz | tick "<<host_->host().tick()<<" | dropped "<<clock_.dropped_ticks()<<"\n"
           <<"Players "<<host_->host().arena().vehicles().size()<<"/"<<host_->capacity()
           <<" | reserved "<<host_->reserved()<<" | sockets "<<host_->connections()<<"\n"
           <<"Admission "<<(host_->admission_locked()?"locked":"open")<<" | discovery "
           <<(host_->discovery_endpoint()?"enabled":requested_discovery_?"unavailable":"off")<<"\n"
           <<"Round "<<host_->round()<<" | phase "<<static_cast<unsigned>(host_->match_phase())
           <<" | elapsed "<<host_->match_elapsed()/120<<" s | history "<<host_->history().size()<<"\n"
           <<"Keyframes "<<host_->keyframes()<<" | deltas "<<host_->deltas()<<" | TX peak "<<host_->peak_pending()<<" B\nPlayers:";
        for(const auto& [id,v]:host_->host().arena().vehicles()){(void)v;out<<" #"<<id;}
        if(host_->cargo())out<<"\nCargo "<<host_->cargo()->completed()<<"/"<<host_->cargo()->total();
        return out.str();
    }
    std::string history_text()const{
        std::string out;
        for(const auto& record:host_->history()){out+=history_json(record);out+='\n';}
        return out;
    }
};
}
