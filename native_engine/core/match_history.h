#pragma once
#include "net_roster.h"
#include <string>
namespace cv::net {
inline constexpr std::size_t history_limit=16;
inline bool valid_history(std::uint64_t epoch,const std::vector<Roster>& records){
    if(!epoch||records.size()>history_limit)return false;
    std::uint32_t round=0;std::uint64_t tick=0;
    std::optional<Competition> competition;
    for(const auto& record:records){
        if(!valid(record)||record.epoch!=epoch||record.phase<MatchPhase::first_wins||
           (competition&&record.competition!=*competition)||record.round<=round||(round&&record.round-round!=1)||record.tick<=tick||!record.players.empty()||!record.detached.empty()||!record.ready.empty())return false;
        round=record.round;tick=record.tick;competition=record.competition;
    }
    return true;
}
inline std::optional<Bytes> encode_history(std::uint64_t epoch,const std::vector<Roster>& records){
    if(!valid_history(epoch,records))return std::nullopt;
    Writer w;w.header(Kind::match_history,epoch);w.u8(static_cast<std::uint8_t>(records.size()));
    auto out=w.finish();
    for(const auto& record:records){
        auto packet=encode(record);if(!packet||packet->size()>217)return std::nullopt;
        out.push_back(static_cast<std::uint8_t>(packet->size()));out.insert(out.end(),packet->begin(),packet->end());
    }
    return out;
}
inline std::optional<std::vector<Roster>> decode_history(std::uint64_t epoch,std::span<const std::uint8_t> data){
    if(data.size()<14||data.size()>14+history_limit*218)return std::nullopt;
    Reader r(data.first(14));const auto e=r.header(Kind::match_history);const auto count=r.u8();
    if(!e||*e!=epoch||!r.done()||count>history_limit)return std::nullopt;
    std::size_t offset=14;std::vector<Roster> records;
    for(unsigned i=0;i<count;++i){
        if(offset==data.size())return std::nullopt;
        const auto size=data[offset++];if(size>data.size()-offset)return std::nullopt;
        auto record=decode_roster(data.subspan(offset,size));if(!record)return std::nullopt;
        records.push_back(std::move(*record));offset+=size;
    }
    if(offset!=data.size()||!valid_history(epoch,records))return std::nullopt;
    return records;
}
inline bool history_advances(const std::vector<Roster>& before,const std::vector<Roster>& after){
    if(before.empty())return true;
    if(after.empty()||after.back().round<before.back().round||after.front().round<before.front().round)return false;
    // Reliable history is a contiguous rolling window. Only a full window
    // may evict known results, and it may not skip unobserved rounds.
    if(after.front().round>before.front().round&&(after.size()!=history_limit||after.front().round>std::uint64_t(before.back().round)+1))return false;
    for(const auto& prior:before){
        if(prior.round<after.front().round)continue;
        auto it=std::find_if(after.begin(),after.end(),[&](const auto& r){return r.round==prior.round;});
        if(it==after.end()||encode(prior)!=encode(*it))return false;
    }
    return true;
}
inline const char* match_outcome(MatchPhase phase){
    switch(phase){case MatchPhase::first_wins:return "team_1";case MatchPhase::second_wins:return "team_2";case MatchPhase::draw:return "draw";default:return "unfinished";}
}
inline std::string history_json(const Roster& r){
    // All values are checked integers or fixed ASCII enumerator labels.
    std::string out="{\"epoch\":\""+std::to_string(r.epoch)+"\",\"round\":"+std::to_string(r.round)+",\"tick\":"+std::to_string(r.tick)+
        ",\"mode\":"+std::to_string(static_cast<unsigned>(r.competition))+",\"result\":\""+match_outcome(r.phase)+"\",\"elapsed_ticks\":"+std::to_string(r.elapsed)+",\"members\":[";
    bool first=true;
    for(const auto& m:r.members){
        if(!first){out+=",";}
        first=false;
        out+="{\"id\":"+std::to_string(m.id)+",\"team\":"+std::to_string(m.team)+",\"alive\":"+(m.alive?"true":"false")+
            ",\"activations\":"+std::to_string(m.activations)+",\"hits\":"+std::to_string(m.hits)+",\"damage_events\":"+std::to_string(m.damage_events)+
            ",\"repairs\":"+std::to_string(m.repairs)+",\"credits\":"+std::to_string(m.credits)+(is_race(r.competition)?",\"checkpoints\":"+std::to_string(m.checkpoints)+",\"finish_tick\":"+std::to_string(m.finish_tick):std::string{})+"}";
    }
    out+="]";
    if(is_capture(r.competition))out+=",\"capture_first\":"+std::to_string(r.capture.first)+",\"capture_second\":"+std::to_string(r.capture.second)+",\"capture_zones\":"+std::to_string(r.capture.occupancy);
    return out+"}";
}
}
