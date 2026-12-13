#pragma once
#include "net_competition.h"
#include "net_wire.h"
#include <set>
namespace cv::net {
// Cumulative authoritative presentation counters, separate from match scores.
struct SoundEvents {
    PlayerId id{};
    std::uint32_t pulse{},impact{},coupling{},mechanism{};
    bool operator==(const SoundEvents&)const=default;
};
struct Roster {
    std::uint64_t epoch{},tick{};
    unsigned capacity{};
    bool cooperative{};
    std::vector<PlayerId> players;
    std::vector<PlayerId> detached{};
    Competition competition=Competition::none;
    MatchPhase phase=MatchPhase::none;
    std::uint64_t elapsed{};
    std::vector<MatchMember> members{};
    std::uint32_t round{};
    std::vector<PlayerId> ready{};
    CaptureState capture{};
    unsigned countdown{}; // remaining server ticks, only in race waiting phase
    std::vector<SoundEvents> sounds{}; // live publication only; never recorded in history
};
inline bool valid(const Roster& r){
    if(!r.epoch||r.capacity<1||r.capacity>8||r.players.size()>r.capacity||r.detached.size()>r.players.size()||
       static_cast<unsigned>(r.competition)>7||static_cast<unsigned>(r.phase)>5||r.elapsed>r.tick||r.elapsed>21600)return false;
    if(r.countdown&&(!is_race(r.competition)||r.phase!=MatchPhase::waiting||r.countdown>race_countdown_ticks||
        r.players.size()!=r.capacity||r.ready!=r.players||!r.detached.empty()))return false;
    if(is_capture(r.competition)){
        if(r.capture.first>capture_target||r.capture.second>capture_target||r.capture.occupancy>capture_mask_limit||
           r.capture.first>2*r.elapsed||r.capture.second>2*r.elapsed||
           std::uint64_t(r.capture.first)+r.capture.second>capture_x.size()*r.elapsed||
           (r.phase==MatchPhase::waiting&&r.capture!=CaptureState{}))return false;
    }else if(r.capture!=CaptureState{})return false;
    PlayerId previous=0;
    for(auto id:r.players){if(id<=previous||id>1000000)return false;previous=id;}
    previous=0;
    for(auto id:r.detached){if(id<=previous||!std::binary_search(r.players.begin(),r.players.end(),id))return false;previous=id;}
    previous=0;
    for(auto id:r.ready){if(id<=previous||!std::binary_search(r.players.begin(),r.players.end(),id)||std::binary_search(r.detached.begin(),r.detached.end(),id))return false;previous=id;}
    if(!r.sounds.empty()){
        if(r.sounds.size()!=r.players.size())return false;
        for(std::size_t i=0;i<r.sounds.size();++i)if(r.sounds[i].id!=r.players[i])return false;
    }
    if(r.competition==Competition::none)return r.phase==MatchPhase::none&&r.members.empty()&&!r.elapsed&&!r.round&&r.ready.empty();
    if(r.cooperative||r.capacity!=match_capacity(r.competition)||r.phase==MatchPhase::none||!r.round||(r.phase==MatchPhase::running&&!r.ready.empty()))return false;
    if(r.phase==MatchPhase::waiting)return r.members.empty()&&!r.elapsed;
    if(r.members.size()!=r.capacity)return false;
    std::set<PlayerId> ids;unsigned alive1=0,alive2=0;
    for(std::size_t slot=0;slot<r.members.size();++slot){
        const auto& m=r.members[slot];
        if(!m.id||m.id>1000000||!ids.insert(m.id).second||m.team!=slot%2+1||m.credits>100||m.repairs>100||
           (r.competition!=Competition::service_duel&&(m.credits||m.repairs))||
           (r.competition==Competition::service_duel&&m.repairs>100-m.credits))return false;
        if(is_race(r.competition)){
            if(m.checkpoints>gate_count(r.competition)||(m.checkpoints==gate_count(r.competition))!=(m.finish_tick!=0)||(m.finish_tick&&(m.finish_tick!=r.elapsed||!m.alive))||m.checkpoints>r.elapsed||m.activations||m.hits)return false;
        }else if(m.checkpoints||m.finish_tick)return false;
        if(m.alive){if(m.team==1)++alive1;else ++alive2;}
    }
    for(auto id:r.players)if(!ids.contains(id))return false;
    if(is_capture(r.competition))return r.phase==capture_outcome(r.capture,alive1,alive2,r.elapsed);
    if(is_race(r.competition))return r.phase==race_outcome(r.members[0],r.members[1],r.elapsed);
    if(r.phase==MatchPhase::running)return alive1&&alive2&&r.elapsed<21600;
    if(r.phase==MatchPhase::first_wins)return alive1>alive2;
    if(r.phase==MatchPhase::second_wins)return alive2>alive1;
    return alive1==alive2;
}
inline std::optional<Bytes> encode(const Roster& r){
    if(!valid(r))return std::nullopt;
    const auto size=41+(r.players.size()+r.detached.size()+r.ready.size())*4+
        r.members.size()*(is_race(r.competition)?25u:20u)+(is_capture(r.competition)?9u:0u)+
        (is_race(r.competition)?4u:0u)+(r.sounds.empty()?0u:1+r.sounds.size()*20);
    Writer w;w.reserve(size);w.header(Kind::roster,r.epoch);w.u64(r.tick);w.u8(static_cast<std::uint8_t>(r.capacity));
    w.u8(r.cooperative?1:0);w.u8(static_cast<std::uint8_t>(r.players.size()));
    w.u8(static_cast<std::uint8_t>(r.detached.size()));w.u8(static_cast<std::uint8_t>(r.competition));
    w.u8(static_cast<std::uint8_t>(r.phase));w.u64(r.elapsed);w.u8(static_cast<std::uint8_t>(r.members.size()));w.u32(r.round);w.u8(static_cast<std::uint8_t>(r.ready.size()));
    for(auto id:r.players)w.u32(id);
    for(auto id:r.detached)w.u32(id);
    for(auto id:r.ready)w.u32(id);
    for(const auto& m:r.members){w.u32(m.id);w.u8(static_cast<std::uint8_t>(m.team));w.u8(static_cast<std::uint8_t>(m.credits));w.u8(static_cast<std::uint8_t>(m.repairs));w.u8(m.alive?1:0);w.u32(m.activations);w.u32(m.hits);w.u32(m.damage_events);if(is_race(r.competition)){w.u8(static_cast<std::uint8_t>(m.checkpoints));w.u32(m.finish_tick);}}
    if(is_race(r.competition))w.u32(r.countdown);
    if(is_capture(r.competition)){w.u32(r.capture.first);w.u32(r.capture.second);w.u8(static_cast<std::uint8_t>(r.capture.occupancy));}
    if(!r.sounds.empty()){
        w.u8(static_cast<std::uint8_t>(r.sounds.size()));
        for(const auto& s:r.sounds){w.u32(s.id);w.u32(s.pulse);w.u32(s.impact);w.u32(s.coupling);w.u32(s.mechanism);}
    }
    return w.finish();
}
inline std::optional<Roster> decode_roster(std::span<const std::uint8_t> data){
    if(data.size()<41||data.size()>378)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::roster);if(!epoch)return std::nullopt;
    Roster out;out.epoch=*epoch;out.tick=r.u64();out.capacity=r.u8();const auto mode=r.u8(),count=r.u8(),detached=r.u8();
    out.competition=static_cast<Competition>(r.u8());out.phase=static_cast<MatchPhase>(r.u8());out.elapsed=r.u64();const auto members=r.u8();out.round=r.u32();const auto ready=r.u8();
    const auto base=41+std::size_t(count+detached+ready)*4+std::size_t(members)*(is_race(out.competition)?25u:20u)+(is_capture(out.competition)?9u:0u)+(is_race(out.competition)?4u:0u);
    if(mode>1||count>8||detached>count||ready>count||members>4||(data.size()!=base&&(!count||data.size()!=base+1+std::size_t(count)*20)))return std::nullopt;
    out.cooperative=mode!=0;
    out.players.reserve(count);out.detached.reserve(detached);out.ready.reserve(ready);out.members.reserve(members);
    for(unsigned i=0;i<count;++i)out.players.push_back(r.u32());
    for(unsigned i=0;i<detached;++i)out.detached.push_back(r.u32());
    for(unsigned i=0;i<ready;++i)out.ready.push_back(r.u32());
    for(unsigned i=0;i<members;++i){
        MatchMember m{r.u32(),r.u8(),r.u8(),r.u8(),false};const auto alive=r.u8();if(alive>1)return std::nullopt;
        m.alive=alive!=0;m.activations=r.u32();m.hits=r.u32();m.damage_events=r.u32();if(is_race(out.competition)){m.checkpoints=r.u8();m.finish_tick=r.u32();}out.members.push_back(m);
    }
    if(is_race(out.competition))out.countdown=r.u32();
    if(is_capture(out.competition)){out.capture.first=r.u32();out.capture.second=r.u32();out.capture.occupancy=r.u8();}
    if(data.size()!=base){
        if(r.u8()!=count)return std::nullopt;
        out.sounds.reserve(count);
        for(unsigned i=0;i<count;++i)out.sounds.push_back({r.u32(),r.u32(),r.u32(),r.u32(),r.u32()});
    }
    return r.done()&&valid(out)?std::optional<Roster>(std::move(out)):std::nullopt;
}
inline bool advances(const Roster& before,const Roster& after){
    if(before.capacity!=after.capacity||before.cooperative!=after.cooperative||before.competition!=after.competition)return false;
    if(after.round!=before.round)return before.round<UINT32_MAX&&after.round==before.round+1&&before.phase>=MatchPhase::first_wins&&after.phase==MatchPhase::waiting;
    if(after.elapsed<before.elapsed||after.phase<before.phase)return false;
    for(const auto& s:after.sounds){
        const auto old=std::find_if(before.sounds.begin(),before.sounds.end(),[&](const auto& a){return a.id==s.id;});
        if(old!=before.sounds.end()&&(s.pulse<old->pulse||s.impact<old->impact||s.coupling<old->coupling||s.mechanism<old->mechanism))return false;
    }
    if(is_capture(before.competition)){
        if(after.capture.first<before.capture.first||after.capture.second<before.capture.second||
           after.capture.first-before.capture.first>2*(after.elapsed-before.elapsed)||
           after.capture.second-before.capture.second>2*(after.elapsed-before.elapsed)||
           std::uint64_t(after.capture.first-before.capture.first)+(after.capture.second-before.capture.second)>capture_x.size()*(after.elapsed-before.elapsed))return false;
        if(before.phase>=MatchPhase::first_wins&&after.capture!=before.capture)return false;
    }
    if(before.phase>=MatchPhase::first_wins&&
       (after.phase!=before.phase||after.elapsed!=before.elapsed))return false;
    if(!before.members.empty()){
        if(before.members.size()!=after.members.size())return false;
        for(std::size_t i=0;i<before.members.size();++i){
            const auto& a=before.members[i];const auto& b=after.members[i];
            if(a.id!=b.id||a.team!=b.team||b.credits>a.credits||b.repairs<a.repairs||b.activations<a.activations||b.hits<a.hits||b.damage_events<a.damage_events||(!a.alive&&b.alive)||b.checkpoints<a.checkpoints||(a.finish_tick&&a.finish_tick!=b.finish_tick))return false;
            if(is_race(before.competition)&&b.checkpoints-a.checkpoints>after.elapsed-before.elapsed)return false;
            if(before.phase>=MatchPhase::first_wins&&(a.credits!=b.credits||a.repairs!=b.repairs||a.alive!=b.alive||a.activations!=b.activations||a.hits!=b.hits||a.damage_events!=b.damage_events||a.checkpoints!=b.checkpoints||a.finish_tick!=b.finish_tick))return false;
        }
    }
    return true;
}
struct LobbyVote {std::uint64_t epoch{},serial{};std::uint32_t round{};bool rematch{},ready{};};
inline std::optional<Bytes> encode_vote(const LobbyVote& v){
    if(!v.epoch||!v.serial||!v.round)return std::nullopt;
    Writer w;w.reserve(27);w.header(Kind::lobby_vote,v.epoch);w.u64(v.serial);w.u32(v.round);w.u8(v.rematch?1:0);w.u8(v.ready?1:0);return w.finish();
}
inline std::optional<LobbyVote> decode_vote(std::span<const std::uint8_t> data){
    if(data.size()!=27)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::lobby_vote);if(!epoch)return std::nullopt;
    LobbyVote v{*epoch,r.u64(),r.u32(),false,false};const auto rematch=r.u8(),ready=r.u8();
    if(!r.done()||!v.serial||!v.round||rematch>1||ready>1)return std::nullopt;
    v.rematch=rematch!=0;v.ready=ready!=0;return v;
}
inline Vec3 service_station(unsigned team){return {0,1,team==1?-12.0:12.0};}
struct Echo {std::uint64_t epoch{},serial{};};
inline std::optional<Bytes> encode_echo(Kind kind,Echo e){
    if((kind!=Kind::ping&&kind!=Kind::pong)||!e.epoch||!e.serial)return std::nullopt;
    Writer w;w.reserve(21);w.header(kind,e.epoch);w.u64(e.serial);return w.finish();
}
inline std::optional<Echo> decode_echo(Kind kind,std::span<const std::uint8_t> data){
    if((kind!=Kind::ping&&kind!=Kind::pong)||data.size()!=21)return std::nullopt;
    Reader r(data);auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    Echo out{*epoch,r.u64()};return r.done()&&out.serial?std::optional<Echo>(out):std::nullopt;
}

} // namespace cv::net
