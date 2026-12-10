#pragma once
#include "lan_discovery.h"
#include "snapshot_pacing.h"
#include <sstream>
#include "link_telemetry.h"
#include "snapshot_delta.h"
#include "match_history.h"
#include "map_json.h"
#include "frame_json.h"
#include "highland_arena.h"
#include "capture_layout.h"
#include <random>
namespace cv::net {
inline std::optional<Bytes> hello(const frame::Design& d){
    auto json=frame::encode_json(d);if(!json||json->size()>max_snapshot)return std::nullopt;
    Writer w;w.header(Kind::hello,handshake_version);auto b=w.finish();
    b.insert(b.end(),json->begin(),json->end());return b;
}
inline std::optional<frame::Design> decode_hello(std::span<const std::uint8_t> bytes){
    if(bytes.size()<=13||bytes.size()>13+max_snapshot)return std::nullopt;
    Reader r(bytes.first(13));auto version=r.header(Kind::hello);
    if(!version||*version!=handshake_version||!r.done())return std::nullopt;
    frame::Design design;
    if(!frame::decode_json(std::string_view(reinterpret_cast<const char*>(bytes.data()+13),bytes.size()-13),design))return std::nullopt;
    return design;
}
struct ResumeToken {
    std::uint64_t first{},second{};
    bool valid()const{return first||second;}
    auto operator<=>(const ResumeToken&)const=default;
};
inline ResumeToken new_resume_token(){
    std::array<unsigned char,16> bytes{};
    if(RAND_bytes(bytes.data(),static_cast<int>(bytes.size()))!=1)return {};
    ResumeToken token{};
    for(unsigned i=0;i<8;++i){token.first=(token.first<<8)|bytes[i];token.second=(token.second<<8)|bytes[8+i];}
    return token;
}
inline std::optional<Bytes> resume_packet(std::uint64_t epoch,ResumeToken token){
    if(!epoch||!token.valid())return std::nullopt;
    Writer w;w.header(Kind::resume,epoch);w.u64(token.first);w.u64(token.second);return w.finish();
}
inline std::optional<std::pair<std::uint64_t,ResumeToken>> decode_resume(std::span<const std::uint8_t> data){
    if(data.size()!=29)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::resume);if(!epoch)return std::nullopt;
    ResumeToken token{r.u64(),r.u64()};
    if(!r.done()||!token.valid())return std::nullopt;
    return std::pair{*epoch,token};
}
struct Welcome {std::uint64_t epoch{},tick{};PlayerId player{};maps::Definition map;ResumeToken token{};};
inline std::optional<Bytes> welcome(std::uint64_t epoch,std::uint64_t tick,PlayerId player,std::string_view map,ResumeToken token){
    if(!epoch||!player||!token.valid()||map.size()>max_snapshot-16)return std::nullopt;
    Writer w;w.header(Kind::welcome,epoch);w.u64(tick);w.u32(player);w.u64(token.first);w.u64(token.second);auto b=w.finish();
    b.insert(b.end(),map.begin(),map.end());return b;
}
inline std::optional<Welcome> decode_welcome(std::span<const std::uint8_t> bytes){
    if(bytes.size()<=41||bytes.size()>25+max_snapshot)return std::nullopt;
    Reader r(bytes.first(41));auto epoch=r.header(Kind::welcome);if(!epoch)return std::nullopt;
    Welcome w;w.epoch=*epoch;w.tick=r.u64();w.player=r.u32();w.token={r.u64(),r.u64()};
    if(!r.done()||!w.player||w.player>1000000||!w.token.valid()||!maps::decode(std::string_view(reinterpret_cast<const char*>(bytes.data()+41),bytes.size()-41),w.map))return std::nullopt;
    return w;
}
// Revision announcements are tiny and reliable; full maps are pulled explicitly.
// Empty state is a bounded refusal (rate limit, pressure or invalid export).
struct LayoutMarker {std::uint64_t epoch{},revision{};};
inline Bytes layout_marker(Kind kind,LayoutMarker m){
    Writer w;w.header(kind,m.epoch);w.u64(m.revision);return w.finish();
}
inline std::optional<LayoutMarker> decode_layout_marker(Kind kind,std::span<const std::uint8_t> bytes){
    if(bytes.size()!=21)return std::nullopt;
    Reader r(bytes);auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    const auto revision=r.u64();if(!r.done()||!revision)return std::nullopt;
    return LayoutMarker{*epoch,revision};
}
inline std::optional<Bytes> layout_state(LayoutMarker m,std::string_view json){
    if(!m.epoch||!m.revision||json.size()>max_snapshot-16)return std::nullopt;
    auto b=layout_marker(Kind::layout_state,m);b.insert(b.end(),json.begin(),json.end());return b;
}
// Trusted LAN prototype. Identity is assigned to a TCP connection, never
// accepted from gameplay payloads. TLS 1.3; PSK rooms authenticate the
// shared invite key. Open rooms have no first-contact identity verification.
struct RoomResources {
    std::size_t sockets{},players{},designs{},reservations{},baselines{},baseline_bytes{},tx_bytes{},rx_bytes{};
};
class LanHost {
    TcpSocket listener_;
    Host host_;
    std::uint64_t epoch_;
    std::string map_json_;
    maps::Definition map_;
    std::optional<CoopCargo> cargo_;
    std::uint64_t cargo_stage_tick_{};
    unsigned capacity_=8;
    bool map_spawns_{},highland_{};
    std::uint64_t grace_ticks_=3600,match_elapsed_{};
    MatchPhase phase_=MatchPhase::none;
    Competition competition_=Competition::none;
    std::vector<MatchMember> members_;
    CaptureState capture_{};
    unsigned countdown_{};
    std::vector<Roster> history_;
    bool admission_locked_{};
    PlayerId build_operator_{};
    bool guest_build_{},dedicated_build_admin_{};
    std::map<PlayerId,bool> guest_build_overrides_;
    std::uint64_t build_revision_=1,layout_revision_=1;
    std::shared_ptr<TlsContext> tls_;
    std::uint64_t wire_tx_retired_{},wire_rx_retired_{};
    std::uint64_t delta_builds_{},delta_reuses_{},skipped_state_ticks_{},adaptive_skips_{},deferred_frames_{};
    std::uint64_t refused_joins_{},refused_sockets_{};
    std::uint64_t admitted_{},resumed_{},expired_{},kicked_{},transport_closes_{},protocol_closes_{},idle_closes_{};
    std::uint32_t round_{};
    std::map<PlayerId,frame::Design> designs_;
    struct Reservation {PlayerId id{};unsigned slot{};std::uint64_t expires{};};
    std::map<ResumeToken,Reservation> detached_;
    std::optional<DiscoveryResponder> discovery_;
    struct Connection {FramedSocket socket;PlayerId id{};unsigned slot{};std::uint64_t last{},echo_serial{},echo_tick{},last_send{},sent{},resync_serial{};std::shared_ptr<const Baseline> baseline{};bool force_full=false;ResumeToken token{};std::uint64_t vote_serial{};bool ready=false;SnapshotPacing pacing{};std::uint64_t last_replaced{};std::size_t send_budget=65536;std::uint64_t build_serial{},build_tick{},layout_tick{};bool layout_requested=false;};
    std::vector<Connection> connections_;
    PlayerId next_id_=1;
    std::uint64_t retired_replaced_{},slow_disconnects_{};
    std::size_t peak_pending_{};
    std::uint64_t keyframes_{},deltas_{},full_frames_{},state_bytes_{},full_equivalent_bytes_{},resyncs_{};
    LanHost(TcpSocket listener,Host host,std::uint64_t epoch,std::string json,maps::Definition map,std::optional<CoopCargo> cargo,unsigned capacity,bool map_spawns,Competition competition,std::uint64_t grace,bool highland)
        :listener_(std::move(listener)),host_(std::move(host)),epoch_(epoch),map_json_(std::move(json)),map_(std::move(map)),cargo_(std::move(cargo)),capacity_(capacity),map_spawns_(map_spawns),highland_(highland),grace_ticks_(grace),phase_(competition!=Competition::none?MatchPhase::waiting:MatchPhase::none),competition_(competition),round_(competition==Competition::none?0u:1u){host_.set_competition(competition);}
    Vec3 match_spawn(unsigned slot)const{if(highland_)return play::highland_starts.at(slot);if(is_race(competition_))return {slot==0?-8.0:8.0,1,-22};return {capacity_==4?(slot<2?-10.0:10.0):0.0,1,slot%2==0?-12.0:12.0};}
    bool reverse_spawn(unsigned slot)const{return highland_&&play::highland_reverse_heading(slot);}
    bool new_round(){
        if(round_==UINT32_MAX)return false;
        auto fresh=Arena::create(map_);if(!fresh)return false;
        for(const auto& c:connections_)if(c.id){
            auto it=designs_.find(c.id);if(it==designs_.end()||!fresh->spawn(c.id,it->second,match_spawn(c.slot),reverse_spawn(c.slot)))return false;
        }
        if(!host_.reset_world(std::move(*fresh)))return false;
        ++round_;phase_=MatchPhase::waiting;match_elapsed_=0;members_.clear();capture_={};countdown_=0;
        for(auto& c:connections_)if(c.id){c.ready=false;c.force_full=true;}
        return true;
    }
    bool send_build_policy(Connection& c){
        return !free_play_layout()||c.socket.queue(encode_build_policy({epoch_,build_revision_,guest_build_allowed(c.id)}));
    }
    bool send_layout_revision(Connection& c){
        return !free_play_layout()||c.socket.queue(layout_marker(Kind::layout_revision,{epoch_,layout_revision_}));
    }
    void publish_layout_change(std::size_t before){
        if(before==host_.arena().sandbox_count())return;
        ++layout_revision_;
        for(auto& c:connections_)if(c.id&&c.socket.open()&&!send_layout_revision(c))c.socket.close();
    }
    bool send_history(Connection& c){
        if(competition_==Competition::none)return true;
        auto packet=encode_history(epoch_,history_);return packet&&c.socket.queue(*packet);
    }
    bool record_result(){
        Roster result{epoch_,host_.tick(),capacity_,false,{}};
        result.competition=competition_;result.phase=phase_;result.elapsed=match_elapsed_;result.members=members_;result.round=round_;result.capture=capture_;
        if(!valid(result)||(!history_.empty()&&history_.back().round>=round_))return false;
        if(history_.size()==history_limit)history_.erase(history_.begin());
        history_.push_back(std::move(result));
        for(auto& c:connections_)if(c.id&&!send_history(c))c.socket.close();
        return true;
    }
    bool join(Connection& c,std::span<const std::uint8_t> data){
        if(auto resume=decode_resume(data)){
            if(resume->first!=epoch_)return false;
            auto it=detached_.find(resume->second);
            if(it==detached_.end()||host_.tick()>=it->second.expires)return false;
            const auto saved=it->second;
            auto packet=welcome(epoch_,host_.tick(),saved.id,map_json_,resume->second);
            if(!packet||!c.socket.queue(*packet)||!host_.stop_peer(saved.id,true))return false;
            c.id=saved.id;c.slot=saved.slot;c.token=resume->second;c.last=host_.tick();detached_.erase(it);++resumed_;return send_history(c)&&send_build_policy(c)&&send_layout_revision(c);
        }
        if(admission_locked_||(phase_!=MatchPhase::none&&phase_!=MatchPhase::waiting))return false;
        auto design=decode_hello(data);if(!design||next_id_==0||next_id_>1000000||!maps::admission(map_,*design).empty())return false;
        if(host_.arena().vehicles().size()>=capacity_)return false;
        if(is_race(competition_)&&std::any_of(design->blocks.parts.begin(),design->blocks.parts.end(),[](const auto& p){const auto* spec=domain::find_spec(p.kind);return !spec||spec->has(domain::Flag::weapon);}))return false;
        // Slots are bounded and non-overlapping for ordinary cars. The
        // physical world validates actual construction overlap.
        std::set<unsigned> used;
        for(const auto& peer:connections_)if(peer.id)used.insert(peer.slot);
        for(const auto& [token,reservation]:detached_){(void)token;used.insert(reservation.slot);}
        ResumeToken token{};
        for(unsigned tries=0;tries<8;++tries){
            token=new_resume_token();
            if(token.valid()&&!detached_.contains(token)&&std::none_of(connections_.begin(),connections_.end(),[&](const auto& peer){return peer.id&&peer.token==token;}))break;
            token={};
        }
        if(!token.valid())return false;
        for(unsigned slot=0;slot<(competition_==Competition::none?8u:capacity_);++slot)if(!used.contains(slot)){
            Vec3 origin{-21+14*double(slot%4),1,-12+24*double(slot/4)};
            if(phase_!=MatchPhase::none)origin=match_spawn(slot);
            else if(map_spawns_){
                // First slot uses the authored spawn, others form a fixed
                // ring around it. Keep candidate centers inside the map.
                constexpr std::array<std::array<int,2>,8> offsets{{{0,0},{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1}}};
                origin=map_.spawn;
                origin.x+=8.0*offsets[slot][0];origin.z+=8.0*offsets[slot][1];
                const auto& terrain=map_.terrain;
                if(origin.x<terrain.x||origin.z<terrain.z||
                   origin.x>terrain.x+(terrain.nx-1)*terrain.spacing||
                   origin.z>terrain.z+(terrain.nz-1)*terrain.spacing)continue;
                origin.y+=host_.arena().ground().sample(origin).height-host_.arena().ground().sample(map_.spawn).height;
            }
            if(!host_.join(next_id_,*design,origin,reverse_spawn(slot)))continue;
            c.id=next_id_++;c.slot=slot;c.last=host_.tick();c.token=token;++admitted_;
            if(phase_!=MatchPhase::none){designs_.emplace(c.id,std::move(*design));if(!host_.team(c.id,slot%2+1))return false;}
            auto packet=welcome(epoch_,host_.tick(),c.id,map_json_,c.token);
            return packet&&c.socket.queue(*packet)&&send_history(c)&&send_build_policy(c)&&send_layout_revision(c);
        }
        return false;
    }
public:
    static std::optional<LanHost> create(const maps::Definition& map,std::uint64_t epoch,std::string_view bind="127.0.0.1",std::uint16_t port=0,bool cooperative=false,unsigned capacity=8,bool map_spawns=false,Competition competition=Competition::none,std::uint64_t grace=3600,std::string_view code={},bool highland=false){
        if(!valid_room_code(code)||!epoch||capacity<1||capacity>8||grace>3600||static_cast<unsigned>(competition)>7||(competition!=Competition::none&&(cooperative||capacity!=match_capacity(competition)||map_spawns)))return std::nullopt;
        if(highland&&(cooperative||map_spawns||(competition!=Competition::duel&&competition!=Competition::teams&&competition!=Competition::highland_capture)))return std::nullopt;
        if(competition==Competition::highland_capture&&!highland)return std::nullopt;
        auto cargo=cooperative?CoopCargo::create(map):std::nullopt;
        if(cooperative&&(!cargo||(cargo->relay()&&capacity<2)))return std::nullopt;
        auto json=maps::encode(map);
        if(!json||json->size()>max_snapshot-16)return std::nullopt;
        if(highland){
            const auto official=maps::encode(play::highland_battlefield());
            if(!official||*official!=*json)return std::nullopt;
        }
        auto arena=Arena::create(map);if(!arena)return std::nullopt;
        if(highland)for(const auto& start:play::highland_starts)if(!play::highland_spawn_clear(arena->ground(),start))return std::nullopt;
        auto socket=TcpSocket::listen(bind,port);if(!socket)return std::nullopt;
        LanHost room(std::move(*socket),Host(std::move(*arena),epoch),epoch,std::move(*json),map,std::move(cargo),capacity,map_spawns,competition,grace,highland);
        room.tls_=TlsContext::create(true,code);if(!room.tls_)return std::nullopt;
        return room;
    }
    const Host& host()const{return host_;}
    bool free_play_layout()const{
        return !cargo_&&competition_==Competition::none&&map_.goals.empty()&&map_.targets.empty()&&
            map_.time_limit==0&&!map_.rules.enabled();
    }
    bool guest_build_allowed()const{return guest_build_;}
    bool guest_build_allowed(PlayerId id)const{
        if(!id||id==build_operator_)return false;
        const auto it=guest_build_overrides_.find(id);
        return it==guest_build_overrides_.end()?guest_build_:it->second;
    }
    bool build_admin(PlayerId player)const{
        return !dedicated_build_admin_&&free_play_layout()&&player&&(!build_operator_||build_operator_==player)&&
            std::any_of(connections_.begin(),connections_.end(),[&](const auto& c){return c.id==player&&c.socket.open();});
    }
    void publish_build_policy(){
        ++build_revision_;
        for(auto& c:connections_)if(c.id&&c.socket.open()&&!send_build_policy(c))c.socket.close();
    }
    bool set_guest_build(PlayerId player,bool allowed){
        if(!build_admin(player)||build_revision_==UINT64_MAX)return false;
        const bool changed=build_operator_!=player||guest_build_!=allowed||!guest_build_overrides_.empty();
        build_operator_=player;guest_build_=allowed;guest_build_overrides_.clear();
        if(changed)publish_build_policy();
        return true;
    }
    bool set_player_build(PlayerId player,PlayerId target,bool allowed){
        if(!build_admin(player)||!target||target==player||!host_.arena().vehicle(target)||build_revision_==UINT64_MAX)return false;
        const bool changed=build_operator_!=player||guest_build_allowed(target)!=allowed;
        build_operator_=player;
        if(allowed==guest_build_)guest_build_overrides_.erase(target);
        else guest_build_overrides_[target]=allowed;
        if(changed)publish_build_policy();
        return true;
    }
    // Selected only by the local dedicated runtime at creation.
    void enable_dedicated_build_admin(){dedicated_build_admin_=true;}
    bool dedicated_build_admin()const{return dedicated_build_admin_&&free_play_layout();}
    bool set_dedicated_build(PlayerId target,bool allowed){
        if(!dedicated_build_admin()||build_revision_==UINT64_MAX)return false;
        if(!target){
            const bool changed=guest_build_!=allowed||!guest_build_overrides_.empty();
            guest_build_=allowed;guest_build_overrides_.clear();
            if(changed)publish_build_policy();
            return true;
        }
        if(!host_.arena().vehicle(target))return false;
        const bool changed=guest_build_allowed(target)!=allowed;
        if(allowed==guest_build_)guest_build_overrides_.erase(target);
        else guest_build_overrides_[target]=allowed;
        if(changed)publish_build_policy();
        return true;
    }
    bool dedicated_cleanup(){
        if(!dedicated_build_admin())return false;
        const auto before=host_.arena().sandbox_count();
        const auto result=host_.sandbox_cleanup("lan_sandbox_clear");
        publish_layout_change(before);
        return result=="Temporary objects cleared"||result=="No temporary objects";
    }
    // Local operator path only, not a TCP packet handler.
    std::string sandbox_command(PlayerId player,std::string_view action,std::string_view payload={}){
        if(!free_play_layout()||dedicated_build_admin_)return "Sandbox tools unavailable in this mode";
        if(!std::any_of(connections_.begin(),connections_.end(),[&](const auto& c){return c.id==player&&c.id&&c.socket.open();}))
            return "Only the connected room host can build";
        if(build_operator_&&build_operator_!=player)return "Only the connected room host can build";
        if(action=="lan_live_map_export"){
            if(!payload.empty())return "Invalid sandbox command";
            const auto json=maps::encode(host_.arena().sandbox_layout(map_));
            return json?"SANDBOX MAP JSON\n"+*json:"Sandbox map export failed";
        }
        build_operator_=player;
        const auto before=host_.arena().sandbox_count();
        const auto result=host_.sandbox_command(player,action,payload);
        publish_layout_change(before);return result;
    }
    std::uint64_t layout_revision()const{return layout_revision_;}
    std::uint64_t epoch()const{return epoch_;}
    const std::vector<Roster>& history()const{return history_;}
    bool admission_locked()const{return admission_locked_;}
    bool code_required()const{return tls_->protected_room();}
    std::string local_invitation_code()const{return tls_->invitation_code();}
    std::uint64_t delta_builds()const{return delta_builds_;}
    std::uint64_t adaptive_skips()const{return adaptive_skips_;}
    std::uint64_t deferred_frames()const{return deferred_frames_;}
    std::size_t throttled_peers()const{return static_cast<std::size_t>(std::count_if(connections_.begin(),connections_.end(),[](const auto& c){return c.id&&c.socket.open()&&c.pacing.throttled();}));}
    unsigned peer_snapshot_interval(PlayerId id)const{for(const auto& c:connections_)if(c.id==id&&c.socket.open())return c.pacing.interval();return 0;}
#ifdef CV_NETWORK_TEST_HOOKS
    // Test-only deterministic application-level TX backpressure; no public network command.
    bool test_place(PlayerId id,Vec3 center,Vec3 velocity={}){return host_.test_place(id,center,velocity);}
    bool test_send_budget(PlayerId id,std::size_t bytes){
        for(auto& c:connections_)if(c.id==id&&c.socket.open()){c.send_budget=std::min<std::size_t>(bytes,65536);return true;}
        return false;
    }
#endif
    std::uint64_t delta_reuses()const{return delta_reuses_;}
    std::uint64_t skipped_state_ticks()const{return skipped_state_ticks_;}
    std::optional<Fingerprint> fingerprint()const{return tls_->fingerprint();}
    std::uint64_t wire_tx()const{auto total=wire_tx_retired_;for(const auto& c:connections_)total+=c.socket.sent();return total;}
    std::uint64_t wire_rx()const{auto total=wire_rx_retired_;for(const auto& c:connections_)total+=c.socket.received();return total;}
    std::uint64_t refused_joins()const{return refused_joins_;}
    std::uint64_t refused_sockets()const{return refused_sockets_;}
    RoomResources resources()const{
        RoomResources out;out.sockets=connections_.size();out.players=host_.arena().vehicles().size();
        out.designs=designs_.size();out.reservations=detached_.size();
        std::set<const Baseline*> seen;
        for(const auto& c:connections_){
            out.tx_bytes+=c.socket.pending();out.rx_bytes+=c.socket.buffered_receive();
            if(c.baseline&&seen.insert(c.baseline.get()).second){++out.baselines;out.baseline_bytes+=c.baseline->bytes.size();}
        }
        return out;
    }
    bool resources_consistent()const{
        const auto players=host_.arena().vehicles().size();
        const bool match=competition_!=Competition::none;
        // Only competitive rooms keep an extra blueprint for round rebuilds.
        // Sandbox and cargo rooms retain the live vehicle, not that extra copy.
        if(connections_.size()>12||players>capacity_||designs_.size()!=(match?players:0))return false;
        std::set<PlayerId> active;
        std::set<unsigned> slots;
        std::set<ResumeToken> tokens;
        unsigned pending=0;
        const auto claim=[&](PlayerId id,unsigned slot,const ResumeToken& token){
            return id&&slot<(match?capacity_:8u)&&token.valid()&&host_.arena().vehicle(id)&&
                (!match||designs_.contains(id))&&active.insert(id).second&&slots.insert(slot).second&&tokens.insert(token).second;
        };
        for(const auto& c:connections_){
            if(!c.socket.open())return false;
            if(c.id){if(!claim(c.id,c.slot,c.token))return false;}
            else if(++pending>4)return false;
        }
        for(const auto& [token,reservation]:detached_){
            if(!claim(reservation.id,reservation.slot,token))return false;
        }
        return active.size()==players;
    }
    std::uint64_t admitted()const{return admitted_;}
    std::uint64_t resumed()const{return resumed_;}
    std::uint64_t expired()const{return expired_;}
    std::uint64_t kicked()const{return kicked_;}
    std::uint64_t transport_closes()const{return transport_closes_;}
    std::uint64_t protocol_closes()const{return protocol_closes_;}
    std::uint64_t idle_closes()const{return idle_closes_;}
    std::string diagnostic_text()const{
        std::ostringstream out;
        out<<"Session joins "<<admitted_<<" | resumes "<<resumed_<<" | expired "<<expired_<<" | kicks "<<kicked_
           <<" | transport closes "<<transport_closes_<<" | invalid messages "<<protocol_closes_<<" | idle "<<idle_closes_<<" | slow "<<slow_disconnects_;
        const auto usage=resources();
        out<<"\nResources | sockets "<<usage.sockets<<" | designs "<<usage.designs<<" | baselines "<<usage.baselines<<" ("<<usage.baseline_bytes<<" B)"
           <<" | queued TX/RX "<<usage.tx_bytes<<"/"<<usage.rx_bytes<<" B";
        for(const auto& c:connections_)if(c.id&&c.socket.open()){
            out<<"\n#"<<c.id<<" | "<<120/c.pacing.interval()<<" Hz | TX queue "<<c.socket.pending()<<" B | TX/RX "<<c.socket.sent()<<"/"<<c.socket.received()
               <<" B | input age "<<host_.tick()-c.last<<" ticks | superseded "<<c.socket.replaced();
        }
        for(const auto& [token,reservation]:detached_){(void)token;out<<"\n#"<<reservation.id<<" | reserved "<<(reservation.expires>host_.tick()?reservation.expires-host_.tick():0)<<" ticks";}
        return out.str();
    }
    void lock_admission(bool locked){admission_locked_=locked;}
    bool kick(PlayerId id){
        if(!id||!host_.arena().vehicle(id)||!host_.leave(id))return false;
        for(auto& c:connections_)if(c.id==id){c.id=0;c.socket.close();}
        std::erase_if(detached_,[&](const auto& item){return item.second.id==id;});
        guest_build_overrides_.erase(id);designs_.erase(id);++kicked_;return true;
    }
    std::optional<std::uint16_t> port()const{return listener_.port();}
    std::size_t connections()const{return connections_.size();}
    unsigned capacity()const{return capacity_;}
    bool highland()const{return highland_;}
    std::size_t reserved()const{return detached_.size();}
    // Local administration only. Do not expose resume tokens or transport identity.
    bool player_reserved(PlayerId id)const{
        return std::any_of(detached_.begin(),detached_.end(),[id](const auto& entry){return entry.second.id==id;});
    }
    MatchPhase match_phase()const{return phase_;}
    Competition competition()const{return competition_;}
    const CaptureState& capture_state()const{return capture_;}
    const std::vector<MatchMember>& match_members()const{return members_;}
    std::uint32_t round()const{return round_;}
    std::uint64_t match_elapsed()const{return match_elapsed_;}
    unsigned countdown()const{return countdown_;}
    std::uint64_t replaced_snapshots()const{
        auto count=retired_replaced_;for(const auto& c:connections_)count+=c.socket.replaced();return count;
    }
    std::size_t peak_pending()const{return peak_pending_;}
    std::uint64_t keyframes()const{return keyframes_;}
    std::uint64_t deltas()const{return deltas_;}
    std::uint64_t full_frames()const{return full_frames_;}
    std::uint64_t state_bytes()const{return state_bytes_;}
    std::uint64_t full_equivalent_bytes()const{return full_equivalent_bytes_;}
    std::uint64_t resyncs()const{return resyncs_;}
    std::uint64_t slow_disconnects()const{return slow_disconnects_;}
    bool enable_discovery(std::string_view bind,std::uint16_t udp_port=discovery_port){
        if(discovery_)return true;
        discovery_=DiscoveryResponder::create(bind,udp_port);return discovery_.has_value();
    }
    std::optional<std::uint16_t> discovery_endpoint()const{return discovery_?discovery_->port():std::nullopt;}
    const std::optional<CoopCargo>& cargo()const{return cargo_;}
    bool tick(){
        for(unsigned i=0;i<8;++i){
            auto socket=listener_.accept();if(!socket)break;
            const auto pending=std::count_if(connections_.begin(),connections_.end(),[](const auto& c){return !c.id;});
            // Four temporary handshake slots are separate from eight admitted players.
            if(connections_.size()<12&&pending<4)connections_.push_back({FramedSocket(std::move(*socket),tls_,true),0,0,host_.tick()});
            else ++refused_sockets_;
        }
        for(auto& c:connections_){
            if(!c.socket.open())continue;
            if(!c.socket.pump(c.send_budget)){if(!c.id){++refused_joins_;}else{++transport_closes_;}continue;}
            if(!c.socket.pending()||c.socket.sent()!=c.sent){c.last_send=host_.tick();c.sent=c.socket.sent();}
            else if(host_.tick()-c.last_send>=240){++slow_disconnects_;c.socket.close();continue;}
            for(unsigned i=0;i<64&&c.socket.open();++i){
                auto packet=c.socket.pop();if(!packet)break;
                if(!c.id){if(!join(c,*packet)){++refused_joins_;c.socket.close();}}
                else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::lobby_vote)){
                    auto vote=decode_vote(*packet);
                    if(!vote||vote->epoch!=epoch_||vote->serial<=c.vote_serial||vote->round>round_){++protocol_closes_;c.socket.close();continue;}
                    c.vote_serial=vote->serial;
                    if(vote->round==round_&&competition_!=Competition::none&&
                       ((phase_==MatchPhase::waiting&&!vote->rematch)||(phase_>=MatchPhase::first_wins&&vote->rematch)))c.ready=vote->ready;
                }else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::resync)){
                    auto request=decode_resync(*packet);
                    if(!request||request->epoch!=epoch_||request->serial<=c.resync_serial){++protocol_closes_;c.socket.close();continue;}
                    c.resync_serial=request->serial;
                    if(!c.force_full){c.force_full=true;++resyncs_;}
                }else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::ping)){
                    auto echo=decode_echo(Kind::ping,*packet);
                    if(!echo||echo->epoch!=epoch_||echo->serial<=c.echo_serial){++protocol_closes_;c.socket.close();continue;}
                    // Diagnostic traffic must not extend drive freshness or
                    // the idle deadline, and cannot flood the reply queue.
                    const bool permitted=!c.echo_serial||host_.tick()-c.echo_tick>=30;
                    c.echo_serial=echo->serial;
                    if(permitted){
                        c.echo_tick=host_.tick();auto reply=encode_echo(Kind::pong,*echo);
                        if(!reply||!c.socket.queue(*reply))c.socket.close();
                    }
                }else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::layout_request)){
                    auto request=decode_layout_marker(Kind::layout_request,*packet);
                    if(!request||request->epoch!=epoch_||request->revision>layout_revision_||!free_play_layout()){
                        ++protocol_closes_;c.socket.close();continue;
                    }
                    const bool fresh=!c.layout_requested||host_.tick()-c.layout_tick>=120;
                    if(fresh){c.layout_requested=true;c.layout_tick=host_.tick();}
                    std::string json;
                    if(fresh&&c.socket.pending()<=max_frame/2){
                        auto encoded=maps::encode(host_.arena().sandbox_layout(map_));
                        if(encoded&&encoded->size()<=max_snapshot-16)json=std::move(*encoded);
                    }
                    auto reply=layout_state({epoch_,layout_revision_},json);
                    if(!reply||!c.socket.queue(*reply))c.socket.close();
                }else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::build_request)){
                    auto request=decode_build_request(*packet);
                    if(!request||request->epoch!=epoch_||request->serial<=c.build_serial){++protocol_closes_;c.socket.close();continue;}
                    const bool fresh=!c.build_serial||host_.tick()-c.build_tick>=30;
                    c.build_serial=request->serial;if(fresh)c.build_tick=host_.tick();
                    const auto before=host_.arena().sandbox_count();
                    const bool accepted=fresh&&free_play_layout()&&guest_build_allowed(c.id)&&(dedicated_build_admin_||build_operator_)&&c.id!=build_operator_&&
                        request->revision==build_revision_&&host_.sandbox_command(c.id,"lan_sandbox_spawn",request->placement,build_operator_,dedicated_build_admin_)=="Temporary object placed";
                    publish_layout_change(before);
                    if(c.socket.open()&&!c.socket.queue(encode_build_receipt({epoch_,request->serial,accepted})))c.socket.close();
                    // Requests never refresh drive input or the idle deadline.
                }else if(packet->size()>4&&(*packet)[4]==static_cast<std::uint8_t>(Kind::equipment)){
                    auto receipt=host_.receive_equipment(c.id,*packet,
                        cargo_?std::optional<BodyId>(cargo_->pickup_target(c.id)):std::nullopt,cargo_stage_tick_);
                    if(!receipt){++protocol_closes_;c.socket.close();}
                    else if(!c.socket.queue(encode_receipt(*receipt)))c.socket.close();
                    else c.last=host_.tick();
                }else if(host_.receive(c.id,*packet))c.last=host_.tick();
                else{++protocol_closes_;c.socket.close();}
            }
            if(c.socket.open()&&host_.tick()-c.last>(c.id?600u:240u)){++idle_closes_;c.socket.close();}
        }
        const auto prune=[&](){
            for(auto& c:connections_)if(!c.socket.open()&&c.id){
                if(grace_ticks_){
                    if(!host_.stop_peer(c.id))return false;
                    detached_.emplace(c.token,Reservation{c.id,c.slot,host_.tick()+grace_ticks_});
                }else{if(!host_.leave(c.id))return false;guest_build_overrides_.erase(c.id);designs_.erase(c.id);}
                c.id=0;
            }
            for(const auto& c:connections_){peak_pending_=std::max(peak_pending_,c.socket.peak());if(!c.socket.open()){retired_replaced_+=c.socket.replaced();wire_tx_retired_+=c.socket.sent();wire_rx_retired_+=c.socket.received();}}
            std::erase_if(connections_,[](const auto& c){return !c.socket.open();});return true;
        };
        if(!prune())return false;
        for(auto it=detached_.begin();it!=detached_.end();){
            if(host_.tick()<it->second.expires){++it;continue;}
            if(!host_.leave(it->second.id))return false;
            guest_build_overrides_.erase(it->second.id);designs_.erase(it->second.id);it=detached_.erase(it);++expired_;
        }
        const bool all_ready=std::all_of(connections_.begin(),connections_.end(),[](const auto& c){return !c.id||c.ready;});
        const bool lobby_ready=phase_==MatchPhase::waiting&&host_.arena().vehicles().size()==capacity_&&detached_.empty()&&all_ready;
        bool start=lobby_ready;
        if(is_race(competition_)){
            if(!lobby_ready)countdown_=0;
            else if(!countdown_){countdown_=race_countdown_ticks;start=false;}
            else {--countdown_;start=countdown_==0;}
        }
        if(phase_>=MatchPhase::first_wins&&detached_.empty()&&all_ready){if(!new_round())return false;}
        else if(start){
            members_.resize(capacity_);
            for(const auto& c:connections_)if(c.id){
                auto member=host_.member(c.id);if(!member||c.slot>=members_.size())return false;
                members_[c.slot]=*member;if(!host_.stop_peer(c.id))return false;
            }
            if(std::all_of(members_.begin(),members_.end(),[](const auto& m){return m.id!=0;})){
                phase_=MatchPhase::running;host_.active(true);for(auto& c:connections_)c.ready=false;
            }else members_.clear();
        }
        if(!host_.step())return false;
        if(phase_==MatchPhase::running){
            ++match_elapsed_;unsigned first=0,second=0,capture_mask=0;
            for(auto& m:members_){
                const bool attached=std::any_of(connections_.begin(),connections_.end(),[&](const auto& c){return c.id==m.id&&c.socket.open();});
                if(auto actual=host_.member(m.id)){
                    actual->checkpoints=m.checkpoints;actual->finish_tick=m.finish_tick;m=*actual;
                    if(is_race(competition_)&&attached)if(const auto* v=host_.arena().vehicle(m.id))race_observe(m,v->body().previous_pose().center,v->body().pose().center,match_elapsed_,competition_);
                }else m.alive=false;
                if(m.alive){
                    if(m.team==1)++first;else ++second;
                    if(is_capture(competition_)&&attached)
                        if(const auto* v=host_.arena().vehicle(m.id))for(unsigned zone=0;zone<capture_x.size();++zone)
                            if(play::inside_offline_zone(host_.arena().ground(),v->body().pose().center,zone,competition_==Competition::highland_capture))capture_mask|=1u<<(2*zone+m.team-1);
                }
            }
            if(is_capture(competition_))capture_.step(capture_mask);
            const auto outcome=is_capture(competition_)?capture_outcome(capture_,first,second,match_elapsed_):is_race(competition_)?race_outcome(members_[0],members_[1],match_elapsed_):
                (!first||!second||match_elapsed_>=21600?first==second?MatchPhase::draw:first>second?MatchPhase::first_wins:MatchPhase::second_wins:MatchPhase::running);
            if(outcome!=MatchPhase::running){
                phase_=outcome;host_.active(false);if(!record_result())return false;
            }
        }
        if(cargo_){
            const auto before=cargo_->completed();
            cargo_->step(host_.arena());
            if(cargo_->completed()!=before)cargo_stage_tick_=host_.tick();
        }
        if(discovery_&&!admission_locked_)discovery_->pump(host_.tick(),DiscoveryInfo{0,epoch_,port().value_or(0),static_cast<unsigned>(host_.arena().vehicles().size()),capacity_,cargo_.has_value(),competition_,code_required()});
        if(host_.tick()%6==0&&!host_.arena().vehicles().empty()&&std::none_of(connections_.begin(),connections_.end(),[](const auto& c){return c.id!=0&&c.socket.open();}))++skipped_state_ticks_;
        if(host_.tick()%6==0){
            for(auto& c:connections_)if(c.id&&c.socket.open()){
                const auto replaced=c.socket.replaced();c.pacing.observe(c.socket.pending(),replaced!=c.last_replaced);c.last_replaced=replaced;
            }
        }
        if(host_.tick()%6==0&&std::any_of(connections_.begin(),connections_.end(),[](const auto& c){return c.id!=0&&c.socket.open();})){
            auto snapshot=host_.snapshot(true);if(!snapshot)return false;
            auto progress=cargo_?encode(CargoProgress{epoch_,host_.tick(),cargo_->elapsed(),cargo_->hold(),cargo_->completed(),cargo_->total(),cargo_->result()}):std::nullopt;
            if(cargo_&&!progress)return false;
            Roster roster{epoch_,host_.tick(),capacity_,cargo_.has_value(),{}};
            for(const auto& [id,vehicle]:host_.arena().vehicles()){(void)vehicle;roster.players.push_back(id);}
            for(const auto& [token,reservation]:detached_){(void)token;roster.detached.push_back(reservation.id);}
            std::sort(roster.detached.begin(),roster.detached.end());
            roster.competition=competition_;roster.phase=phase_;roster.elapsed=match_elapsed_;roster.members=members_;roster.round=round_;roster.capture=capture_;roster.countdown=countdown_;
            for(const auto& c:connections_)if(c.id&&c.ready)roster.ready.push_back(c.id);
            std::sort(roster.ready.begin(),roster.ready.end());
            roster.sounds=host_.sounds();
            auto roster_packet=encode(roster);if(!roster_packet)return false;
            std::shared_ptr<const Baseline> new_base;
            PublicationDeltas delta_cache(*snapshot);
            const auto digest=delta_cache.digest();
            for(auto& c:connections_)if(c.id&&c.socket.open()){
                // Stop adding replaceable state while a forced keyframe
                // waits for the bounded transmit queue to drain.
                if((!c.baseline||c.force_full)&&c.socket.pending())continue;
                const bool key=!c.baseline||c.force_full||
                    (periodic_keyframe_due(host_.tick(),c.baseline->tick)&&!c.socket.pending());
                if(!key&&(!c.pacing.due(host_.tick())||c.socket.pending()>max_frame/2)){++adaptive_skips_;continue;}
                const Bytes* delta=key?nullptr:delta_cache.get(*c.baseline);
                auto modules=host_.modules(c.id);
                if(!modules){c.socket.close();continue;}
                const auto encoding=key?StateEncoding::keyframe:delta?StateEncoding::delta:StateEncoding::full;
                auto bundle=encode_bundle({epoch_,host_.tick(),encoding,delta?std::span<const std::uint8_t>(*delta):std::span<const std::uint8_t>(*snapshot),
                    *modules,*roster_packet,progress?std::span<const std::uint8_t>(*progress):std::span<const std::uint8_t>{}});
                if(!bundle){c.socket.close();continue;}
                if(!c.socket.queue(*bundle,key?QueueClass::reliable:QueueClass::snapshot)){
                    if(key){c.socket.close();}else{++deferred_frames_;}
                    continue;
                }
                c.pacing.published(host_.tick());
                state_bytes_+=bundle->size();full_equivalent_bytes_+=bundle->size()+(delta?snapshot->size()-delta->size():0);
                if(key){
                    if(!new_base)new_base=std::make_shared<Baseline>(Baseline{host_.tick(),digest,*snapshot});
                    c.baseline=new_base;c.force_full=false;++keyframes_;
                }else if(delta)++deltas_;else ++full_frames_;
            }
            delta_builds_+=delta_cache.builds();delta_reuses_+=delta_cache.reuses();
        }
        return prune();
    }
};
class LanClient {
    FramedSocket socket_;
    std::optional<Welcome> welcome_;
    std::optional<bool> official_highland_;
    bool layout_matches(Competition mode){
        if(mode!=Competition::highland_capture)return true;
        if(!official_highland_){
            const auto official=maps::encode(play::highland_battlefield());
            const auto actual=maps::encode(welcome_->map);
            official_highland_=official&&actual&&*official==*actual;
        }
        return *official_highland_;
    }
    std::optional<std::pair<std::uint64_t,ResumeToken>> expected_resume_;
    std::optional<Replica> replica_;
    std::optional<Receipt> receipt_,build_receipt_;
    std::optional<BuildPolicy> build_policy_;
    std::uint64_t build_serial_{},layout_revision_{};
    std::optional<std::string> layout_json_;
    bool layout_pending_=false;
    std::optional<LinkTelemetry::Time> layout_requested_;
    std::uint64_t layout_request_tick_{};
    std::optional<Modules> modules_;
    std::optional<CargoProgress> cargo_;
    std::optional<Roster> roster_;
    std::vector<Roster> history_;
    std::uint64_t sequence_{},echo_serial_{},vote_serial_{};
    LinkTelemetry telemetry_;
    std::optional<LinkTelemetry::Time> echo_sent_,last_probe_,resync_sent_;
    std::optional<Baseline> baseline_;
    std::uint64_t resync_serial_{},keyframes_{},deltas_{},full_frames_{},state_bytes_{},recoveries_{};
    bool receive_bundle(std::span<const std::uint8_t> packet){
        auto bundle=decode_bundle(packet);
        if(!bundle||bundle->epoch!=welcome_->epoch||bundle->tick<welcome_->tick||
           (replica_->current()&&bundle->tick<=replica_->current()->tick))return false;
        // Parse and validate all companion data before publishing anything.
        auto modules=decode_modules(bundle->modules);
        auto roster=decode_roster(bundle->roster);
        auto cargo=bundle->cargo.empty()?std::nullopt:decode_cargo_progress(bundle->cargo);
        if(!modules||modules->epoch!=bundle->epoch||modules->tick!=bundle->tick||
           !roster||roster->epoch!=bundle->epoch||roster->tick!=bundle->tick||!layout_matches(roster->competition)||
           !std::binary_search(roster->players.begin(),roster->players.end(),welcome_->player)||roster->sounds.size()!=roster->players.size()||
           (roster_&&!advances(*roster_,*roster))||(!history_.empty()&&history_.back().competition!=roster->competition)||
           roster->cooperative!=cargo.has_value()||(!bundle->cargo.empty()&&!cargo))return false;
        if(cargo&&(cargo->epoch!=bundle->epoch||cargo->tick!=bundle->tick||cargo->total!=welcome_->map.goals.size()||
           (cargo_&&(cargo->completed<cargo_->completed||cargo->elapsed_ticks<cargo_->elapsed_ticks||
             (cargo_->result!=maps::Result::running&&(cargo->result!=cargo_->result||cargo->completed!=cargo_->completed||cargo->elapsed_ticks!=cargo_->elapsed_ticks))))))return false;
        if(resync_sent_&&bundle->encoding!=StateEncoding::keyframe)return true;
        Bytes reconstructed;std::span<const std::uint8_t> world=bundle->world;
        if(bundle->encoding==StateEncoding::delta){
            auto result=apply_delta(baseline_?&*baseline_:nullptr,world);
            if(result.status==DeltaStatus::missing_base)return request_full_state();
            if(result.status!=DeltaStatus::applied)return false;
            reconstructed=std::move(result.bytes);world=reconstructed;
        }
        const bool new_round=roster_&&roster->round!=roster_->round;
        if(new_round&&bundle->encoding!=StateEncoding::keyframe)return false;
        if(!replica_->receive(world,new_round||resync_sent_.has_value(),bundle->tick))return false;
        modules_=std::move(*modules);roster_=std::move(*roster);cargo_=std::move(cargo);
        if(bundle->encoding==StateEncoding::keyframe){
            baseline_=Baseline{bundle->tick,snapshot_digest(world),Bytes(world.begin(),world.end())};
            if(resync_sent_){++recoveries_;resync_sent_.reset();}
            ++keyframes_;
        }else if(bundle->encoding==StateEncoding::delta)++deltas_;else ++full_frames_;
        state_bytes_+=packet.size();
        telemetry_.snapshot(bundle->tick,LinkTelemetry::Clock::now());return true;
    }
    explicit LanClient(TcpSocket socket,std::shared_ptr<TlsContext> context,std::optional<Fingerprint> expected):socket_(std::move(socket),std::move(context),false,expected){}
public:
    static std::optional<LanClient> from_socket(TcpSocket socket,const frame::Design& design,std::string_view code={},std::optional<Fingerprint> expected={}){
        auto packet=hello(design);auto tls=TlsContext::create(false,code);if(!packet||!tls||!socket.open())return std::nullopt;
        LanClient c(std::move(socket),std::move(tls),expected);if(!c.socket_.queue(*packet))return std::nullopt;return c;
    }
    static std::optional<LanClient> resume_socket(TcpSocket socket,std::uint64_t epoch,ResumeToken token,std::string_view code={},std::optional<Fingerprint> expected={}){
        auto packet=resume_packet(epoch,token);auto tls=TlsContext::create(false,code);if(!packet||!tls||!socket.open()||(code.empty()&&!expected))return std::nullopt;
        LanClient c(std::move(socket),std::move(tls),expected);c.expected_resume_=std::pair{epoch,token};
        if(!c.socket_.queue(*packet))return std::nullopt;
        return c;
    }
    static std::optional<LanClient> connect(std::string_view ip,std::uint16_t port,const frame::Design& design,std::string_view code={},std::optional<Fingerprint> expected={}){
        auto socket=TcpSocket::connect(ip,port);if(!socket)return std::nullopt;
        return from_socket(std::move(*socket),design,code,expected);
    }
    bool open()const{return socket_.open();}
    bool secure()const{return socket_.secure();}
    bool authenticated()const{return socket_.authenticated();}
    std::optional<Fingerprint> peer_fingerprint()const{return socket_.peer_fingerprint();}
    std::uint64_t wire_tx()const{return socket_.sent();}
    std::uint64_t wire_rx()const{return socket_.received();}
    void close(){socket_.close();}
    const std::optional<Welcome>& greeting()const{return welcome_;}
    const std::optional<Replica>& replica()const{return replica_;}
    const std::optional<Receipt>& receipt()const{return receipt_;}
    bool guest_build_allowed()const{return build_policy_&&build_policy_->allowed;}
    std::uint64_t layout_revision()const{return layout_revision_;}
    const std::optional<std::string>& constructed_layout()const{return layout_json_;}
    bool layout_pending()const{return layout_pending_;}
    bool request_layout(){
        const auto now=LinkTelemetry::Clock::now();
        // Server rate limit uses simulated ticks, so the client also waits
        // for its latest authoritative snapshot to advance 120 ticks.
        if(!open()||!welcome_||resyncing()||!layout_revision_||layout_pending_||layout_json_||!replica_||!replica_->current())return false;
        const auto tick=replica_->current()->tick;
        if(layout_requested_&&(now-*layout_requested_<std::chrono::seconds(2)||tick-layout_request_tick_<240))return false;
        if(!socket_.queue(layout_marker(Kind::layout_request,{welcome_->epoch,layout_revision_})))return false;
        layout_pending_=true;layout_requested_=now;layout_request_tick_=tick;return true;
    }
    unsigned build_status()const{return !build_serial_?0u:!build_receipt_||build_receipt_->sequence!=build_serial_?1u:build_receipt_->accepted?2u:3u;}
    bool request_build(std::string_view placement){
        if(!open()||!welcome_||resyncing()||!guest_build_allowed()||build_status()==1||build_serial_==UINT64_MAX)return false;
        auto packet=encode_build_request({welcome_->epoch,build_policy_->revision,build_serial_+1,std::string(placement)});
        if(!packet||!socket_.queue(*packet))return false;
        ++build_serial_;return true;
    }
    const std::optional<Modules>& modules()const{return modules_;}
    const std::optional<CargoProgress>& cargo()const{return cargo_;}
    const std::optional<Roster>& roster()const{return roster_;}
    const std::vector<Roster>& history()const{return history_;}
    const LinkTelemetry& telemetry()const{return telemetry_;}
    std::size_t pending_bytes()const{return socket_.pending();}
    std::uint64_t replaced_inputs()const{return socket_.replaced();}
    bool resyncing()const{return resync_sent_.has_value();}
    std::uint64_t keyframes()const{return keyframes_;}
    std::uint64_t deltas()const{return deltas_;}
    std::uint64_t full_frames()const{return full_frames_;}
    std::uint64_t state_bytes()const{return state_bytes_;}
    std::uint64_t recoveries()const{return recoveries_;}
    bool request_full_state(){
        if(!open()||!welcome_||resync_serial_==UINT64_MAX)return false;
        if(resync_sent_)return true;
        auto request=encode_resync(welcome_->epoch,resync_serial_+1);
        if(!request||!socket_.queue(*request))return false;
        ++resync_serial_;resync_sent_=LinkTelemetry::Clock::now();return true;
    }
    bool poll(){
        if(!socket_.pump())return false;
        for(unsigned i=0;i<64;++i){
            auto p=socket_.pop();if(!p)break;
            if(!welcome_){
                auto w=decode_welcome(*p);
                if(!w||(expected_resume_&&(w->epoch!=expected_resume_->first||w->token!=expected_resume_->second))){close();return false;}
                expected_resume_.reset();
                replica_.emplace(w->epoch);welcome_=std::move(*w);
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::match_history)){
                auto records=decode_history(welcome_->epoch,*p);
                if(!records||!history_advances(history_,*records)||std::any_of(records->begin(),records->end(),[&](const auto& record){return !layout_matches(record.competition)||(roster_&&record.competition!=roster_->competition); })){close();return false;}
                history_=std::move(*records);
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::pong)){
                auto echo=decode_echo(Kind::pong,*p);
                if(!echo||echo->epoch!=welcome_->epoch||echo->serial>echo_serial_){close();return false;}
                if(echo_sent_&&echo->serial==echo_serial_){
                    telemetry_.echo(*echo_sent_,LinkTelemetry::Clock::now());echo_sent_.reset();
                }
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::layout_revision)){
                auto revision=decode_layout_marker(Kind::layout_revision,*p);
                if(!revision||revision->epoch!=welcome_->epoch||revision->revision<=layout_revision_){close();return false;}
                layout_revision_=revision->revision;layout_json_.reset();
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::layout_state)){
                if(!layout_pending_||p->size()<21||p->size()>21+max_snapshot-16){close();return false;}
                auto revision=decode_layout_marker(Kind::layout_state,std::span<const std::uint8_t>(*p).first(21));
                if(!revision||revision->epoch!=welcome_->epoch||revision->revision!=layout_revision_){close();return false;}
                layout_pending_=false;layout_json_.reset();
                if(p->size()>21){
                    std::string json(reinterpret_cast<const char*>(p->data()+21),p->size()-21);
                    maps::Definition map;
                    if(!maps::decode(json,map)||!map.goals.empty()||!map.targets.empty()||map.time_limit!=0||map.rules.enabled()){
                        close();return false;
                    }
                    layout_json_=std::move(json);
                }
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::build_policy)){
                auto policy=decode_build_policy(*p);
                if(!policy||policy->epoch!=welcome_->epoch||(build_policy_&&policy->revision<=build_policy_->revision)){close();return false;}
                build_policy_=*policy;
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::build_receipt)){
                auto receipt=decode_build_receipt(*p);
                if(!receipt||receipt->epoch!=welcome_->epoch||receipt->sequence!=build_serial_||build_status()!=1){close();return false;}
                build_receipt_=*receipt;
            }else if(p->size()>4&&(*p)[4]==static_cast<std::uint8_t>(Kind::receipt)){
                auto receipt=decode_receipt(*p);
                if(!receipt||receipt->epoch!=welcome_->epoch||receipt->sequence>sequence_||
                   (receipt_&&receipt->sequence<=receipt_->sequence)){close();return false;}
                receipt_=*receipt;
            }else if(!receive_bundle(*p)){close();return false;}
        }
        const auto now=LinkTelemetry::Clock::now();
        if(resync_sent_&&now-*resync_sent_>=std::chrono::seconds(3)){close();return false;}
        if(echo_sent_&&now-*echo_sent_>=std::chrono::seconds(3)){
            echo_sent_.reset();telemetry_.timeout();
        }
        if(open()&&welcome_&&!echo_sent_&&(!last_probe_||now-*last_probe_>=std::chrono::seconds(1))){
            if(echo_serial_==UINT64_MAX){close();return false;}
            auto echo=encode_echo(Kind::ping,Echo{welcome_->epoch,echo_serial_+1});
            if(!echo||!socket_.queue(*echo)){close();return false;}
            ++echo_serial_;last_probe_=now;echo_sent_=now;
        }
        return open();
    }
    bool vote(bool ready){
        if(!open()||!welcome_||resyncing()||!roster_||!roster_->round||roster_->phase==MatchPhase::running||vote_serial_==UINT64_MAX)return false;
        auto packet=encode_vote({welcome_->epoch,vote_serial_+1,roster_->round,roster_->phase>=MatchPhase::first_wins,ready});
        if(!packet||!socket_.queue(*packet))return false;
        ++vote_serial_;return true;
    }
    bool equipment(EquipmentAction action,PartId part){
        if(!open()||!welcome_||resyncing()||sequence_==UINT64_MAX)return false;
        const auto tick=replica_->current()?replica_->current()->tick:welcome_->tick;
        auto packet=encode(EquipmentCommand{welcome_->epoch,sequence_+1,tick,action,part});
        if(!packet||!socket_.queue(*packet))return false;
        ++sequence_;return true;
    }
    bool input(DriverInput drive){
        if(!open()||!welcome_||resyncing()||sequence_==UINT64_MAX)return false;
        const auto tick=replica_->current()?replica_->current()->tick:welcome_->tick;
        auto packet=encode(Input{welcome_->epoch,sequence_+1,tick,drive});
        if(!packet||!socket_.queue(*packet,QueueClass::input))return false;
        ++sequence_;return true;
    }
};
}
