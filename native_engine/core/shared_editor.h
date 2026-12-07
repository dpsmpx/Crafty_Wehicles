#pragma once
#include "lan_session.h"
#include "draft_merge.h"
#include "draft_patch.h"
#include <deque>
namespace cv::net {
// A separate, non-physics room. Complete draft proposals are transactional:
// one revision wins, stale proposals never overwrite the authoritative draft.
inline constexpr std::size_t draft_header=30;
inline constexpr std::size_t draft_limit=max_frame-draft_header;
enum class DraftResult:std::uint8_t {state,accepted,conflict,rate_limited,invalid,merged,base_expired};
struct DraftMessage {
    std::uint64_t epoch{},revision{},serial{};
    DraftResult result=DraftResult::state;
    std::string json;
};
inline std::optional<Bytes> draft_message(Kind kind,const DraftMessage& m){
    if(!m.epoch||!m.revision||m.json.empty()||m.json.size()>draft_limit||
       static_cast<unsigned>(m.result)>6)return std::nullopt;
    Writer w;w.header(kind,m.epoch);w.u64(m.revision);w.u64(m.serial);w.u8(static_cast<std::uint8_t>(m.result));
    auto bytes=w.finish();bytes.insert(bytes.end(),m.json.begin(),m.json.end());return bytes;
}
inline std::optional<DraftMessage> decode_draft(Kind kind,std::span<const std::uint8_t> bytes){
    constexpr auto header=draft_header;
    if(bytes.size()<=header||bytes.size()-header>draft_limit)return std::nullopt;
    Reader r(bytes.first(header));auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    DraftMessage m;m.epoch=*epoch;m.revision=r.u64();m.serial=r.u64();const auto result=r.u8();
    if(!r.done()||!m.revision||result>6)return std::nullopt;
    m.result=static_cast<DraftResult>(result);
    m.json.assign(reinterpret_cast<const char*>(bytes.data()+header),bytes.size()-header);return m;
}
inline std::optional<std::string> canonical_draft(std::string_view bytes){
    frame::Design design;if(bytes.empty()||bytes.size()>draft_limit||!frame::decode_json(bytes,design))return std::nullopt;
    auto canonical=frame::encode_json(std::move(design));if(!canonical||canonical->size()>draft_limit)return std::nullopt;
    return canonical;
}
inline constexpr std::size_t draft_history_limit=16;
inline constexpr std::size_t room_checkpoint_limit=6+(1+2*draft_history_limit)*(4+draft_limit);
struct RoomCheckpoint {
    std::string draft;
    std::deque<std::string> undo,redo;
};
// Private binary format, independent of the wire protocol. All entries use
// the canonical blueprint codec; old plain JSON checkpoints remain readable.
inline std::optional<RoomCheckpoint> decode_room_checkpoint(std::string_view bytes){
    if(bytes.empty()||bytes.size()>room_checkpoint_limit)return std::nullopt;
    RoomCheckpoint out;
    if(!bytes.starts_with("CVR1")){
        auto draft=canonical_draft(bytes);if(!draft)return std::nullopt;
        out.draft=std::move(*draft);return out;
    }
    if(bytes.size()<6)return std::nullopt;
    const auto undo_count=static_cast<unsigned char>(bytes[4]),redo_count=static_cast<unsigned char>(bytes[5]);
    if(undo_count>draft_history_limit||redo_count>draft_history_limit)return std::nullopt;
    std::size_t pos=6;
    auto read=[&]()->std::optional<std::string>{
        if(bytes.size()-pos<4)return std::nullopt;
        std::uint32_t size=0;
        for(unsigned i=0;i<4;++i)size|=std::uint32_t(static_cast<unsigned char>(bytes[pos++]))<<(8*i);
        if(!size||size>draft_limit||size>bytes.size()-pos)return std::nullopt;
        auto draft=canonical_draft(bytes.substr(pos,size));pos+=size;return draft;
    };
    auto draft=read();if(!draft)return std::nullopt;out.draft=std::move(*draft);
    for(unsigned i=0;i<undo_count;++i){auto item=read();if(!item)return std::nullopt;out.undo.push_back(std::move(*item));}
    for(unsigned i=0;i<redo_count;++i){auto item=read();if(!item)return std::nullopt;out.redo.push_back(std::move(*item));}
    if(pos!=bytes.size())return std::nullopt;
    return out;
}
inline std::optional<std::string> encode_room_checkpoint(const RoomCheckpoint& room){
    if(room.undo.size()>draft_history_limit||room.redo.size()>draft_history_limit)return std::nullopt;
    std::string out="CVR1";
    out+=static_cast<char>(room.undo.size());out+=static_cast<char>(room.redo.size());
    const auto append=[&](const std::string& value){
        if(value.empty()||value.size()>draft_limit)return false;
        const auto size=static_cast<std::uint32_t>(value.size());
        for(unsigned i=0;i<4;++i)out+=static_cast<char>((size>>(8*i))&255u);
        out+=value;return true;
    };
    if(!append(room.draft))return std::nullopt;
    for(const auto& item:room.undo)if(!append(item))return std::nullopt;
    for(const auto& item:room.redo)if(!append(item))return std::nullopt;
    return out;
}
class SharedEditorRoom {
    using Time=std::chrono::steady_clock::time_point;
    std::unique_ptr<SocketRuntime> runtime_;
    std::optional<TcpSocket> listener_;
    std::shared_ptr<TlsContext> tls_;
    std::optional<DiscoveryResponder> discovery_;
    Time discovery_start_{};
    struct Peer {FramedSocket socket;Time opened;std::optional<Time> proposal;std::uint64_t serial{};bool joined{};};
    std::vector<Peer> peers_;
    std::optional<FramedSocket> guest_;
    std::optional<TcpSocket> dialing_;
    std::optional<Fingerprint> server_pin_;
    std::string address_;
    std::uint16_t guest_port_{};
    Time retry_at_{},dial_deadline_{},handshake_deadline_{};
    unsigned retries_{},reconnects_{};
    bool dial_pending_{},reconnecting_{},guest_ready_{},uncertain_{};
    static constexpr unsigned max_retries=5;
    std::string draft_,base_json_;
    std::size_t last_proposal_bytes_{};
    bool last_patch_{};
    static constexpr std::size_t history_limit=draft_history_limit;
    struct Revision {std::uint64_t number;std::string json;};
    std::deque<Revision> revisions_;
    std::deque<std::string> undo_,redo_;
    bool needs_pull_{};
    std::uint64_t epoch_{},revision_{},base_{},serial_{},pending_{};
    bool hosting_{},lan_invitation_allowed_{};
    DraftResult result_=DraftResult::state;
    SharedEditorRoom():runtime_(std::make_unique<SocketRuntime>()){}
    bool send(Peer& peer,std::uint64_t serial=0,DraftResult result=DraftResult::state){
        auto bytes=draft_message(Kind::draft_state,{epoch_,revision_,serial,result,draft_});
        return bytes&&peer.socket.queue(*bytes,serial?QueueClass::reliable:QueueClass::snapshot);
    }
    void broadcast(const Peer* skip=nullptr){
        for(auto& peer:peers_)if(&peer!=skip&&peer.joined&&peer.socket.open()&&!send(peer))peer.socket.close();
    }
    static void push(std::deque<std::string>& stack,const std::string& value){
        if(stack.size()>=history_limit)stack.pop_front();
        stack.push_back(value);
    }
    void remember(){
        if(revisions_.size()>=history_limit)revisions_.pop_front();
        revisions_.push_back({revision_,draft_});
    }
    void commit(std::string value){
        draft_=std::move(value);++revision_;remember();
    }
    DraftResult replace(std::uint64_t expected,std::string_view json,bool allow_merge){
        if(expected!=revision_&&!allow_merge)return DraftResult::conflict;
        if(expected>revision_||revision_==UINT64_MAX)return DraftResult::invalid;
        auto canonical=canonical_draft(json);if(!canonical)return DraftResult::invalid;
        const bool stale=expected!=revision_;
        if(stale){
            auto base=std::find_if(revisions_.begin(),revisions_.end(),[&](const auto& item){return item.number==expected;});
            if(base==revisions_.end())return DraftResult::base_expired;
            frame::Design b,l,r;
            if(!frame::decode_json(base->json,b)||!frame::decode_json(*canonical,l)||!frame::decode_json(draft_,r))return DraftResult::invalid;
            auto merged=merge_with_new_ids(b,std::move(l),r);
            if(!merged)return DraftResult::conflict;
            canonical=frame::encode_json(std::move(*merged));
            if(!canonical||canonical->size()>draft_limit)return DraftResult::invalid;
        }
        if(*canonical!=draft_){push(undo_,draft_);redo_.clear();commit(std::move(*canonical));}
        return stale?DraftResult::merged:DraftResult::accepted;
    }
    bool attach(TcpSocket socket){
        guest_.emplace(std::move(socket),tls_,false,server_pin_);
        Writer w;w.header(Kind::draft_hello,handshake_version);
        handshake_deadline_=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        return guest_->queue(w.finish());
    }
    void lost(){
        if(guest_)guest_->close();
        dialing_.reset();guest_ready_=false;
        // A lost acknowledgment is ambiguous: do not resend the operation
        // or silently rebase a workspace that may already have been merged.
        if(pending_){uncertain_=true;needs_pull_=true;pending_=0;}
        if(!epoch_||!tls_||(!tls_->protected_room()&&!server_pin_)||retries_>=max_retries){
            reconnecting_=false;tls_.reset();return;
        }
        reconnecting_=true;
        retry_at_=std::chrono::steady_clock::now()+std::chrono::milliseconds(250*(1u<<std::min(retries_,3u)));
    }
    bool retry(Time now){
        if(!reconnecting_)return false;
        if(!dialing_){
            if(now<retry_at_)return true;
            if(retries_>=max_retries){close();return false;}
            ++retries_;dialing_=TcpSocket::begin_connect(address_,guest_port_,dial_pending_);
            dial_deadline_=now+std::chrono::seconds(2);
            if(!dialing_){lost();return reconnecting_;}
        }
        const auto status=dial_pending_?dialing_->connect_status():IoStatus::progress;
        if(status==IoStatus::again&&now<dial_deadline_)return true;
        if(status!=IoStatus::progress){lost();return reconnecting_;}
        auto socket=std::move(*dialing_);dialing_.reset();
        if(!attach(std::move(socket))){lost();return reconnecting_;}
        return true;
    }
public:
    static std::optional<SharedEditorRoom> host(const frame::Design& d,std::uint16_t port,std::string_view code,std::string_view bind="0.0.0.0"){
        SharedEditorRoom room;if(!room.runtime_->ready())return std::nullopt;
        auto json=frame::encode_json(d);auto token=new_resume_token();
        room.tls_=TlsContext::create(true,code);room.listener_=TcpSocket::listen(bind,port);
        if(!json||json->size()>draft_limit||!token.valid()||!room.tls_||!room.listener_)return std::nullopt;
        room.epoch_=token.first?token.first:token.second;room.revision_=room.base_=1;room.draft_=std::move(*json);room.hosting_=true;room.lan_invitation_allowed_=bind=="0.0.0.0";room.base_json_=room.draft_;room.remember();return room;
    }
    static std::optional<SharedEditorRoom> restore(std::string_view bytes,std::uint16_t port,std::string_view code,std::string_view bind="0.0.0.0"){
        auto snapshot=decode_room_checkpoint(bytes);if(!snapshot)return std::nullopt;
        frame::Design design;if(!frame::decode_json(snapshot->draft,design))return std::nullopt;
        auto room=host(design,port,code,bind);if(!room)return std::nullopt;
        room->undo_=std::move(snapshot->undo);room->redo_=std::move(snapshot->redo);
        return room;
    }
    std::optional<std::string> checkpoint()const{
        if(!hosting_||!ready())return std::nullopt;
        return encode_room_checkpoint({draft_,undo_,redo_});
    }
    static std::optional<SharedEditorRoom> join(std::string_view ip,std::uint16_t port,std::string_view code,std::string* failure=nullptr){
        if(failure)failure->clear();
        const auto fail=[&](const char* reason)->std::optional<SharedEditorRoom>{
            if(failure)*failure=reason;
            return std::nullopt;
        };
        SharedEditorRoom room;
        if(!room.runtime_->ready())return fail("Shared editor socket initialization failed");
        // Validate the invitation and construct TLS before opening a socket.
        room.tls_=TlsContext::create(false,code);
        if(!room.tls_)return fail("Shared editor TLS initialization failed");
        auto socket=TcpSocket::connect(ip,port);
        if(!socket)return fail("Shared editor TCP connection failed");
        room.address_=ip;room.guest_port_=port;
        if(!room.attach(std::move(*socket)))return fail("Shared editor handshake setup failed");
        return room;
    }
    static std::optional<SharedEditorRoom> join_socket(std::string_view ip,std::uint16_t port,std::string_view code,std::unique_ptr<SocketRuntime> runtime,TcpSocket socket){
        SharedEditorRoom room;room.runtime_=std::move(runtime);
        if(!room.runtime_||!room.runtime_->ready())return std::nullopt;
        room.tls_=TlsContext::create(false,code);
        if(!room.tls_)return std::nullopt;
        room.address_=ip;room.guest_port_=port;
        if(!room.attach(std::move(socket)))return std::nullopt;
        return room;
    }
    bool secure()const{return guest_&&guest_->secure();}
    bool open()const{return hosting_?listener_&&listener_->open():guest_&&guest_->open();}
    bool ready()const{return open()&&revision_!=0&&(hosting_||guest_ready_);}
    bool reconnecting()const{return reconnecting_;}
    unsigned reconnects()const{return reconnects_;}
    bool reconnect(){if(hosting_||!ready())return false;lost();return reconnecting_;}
    bool pending()const{return pending_!=0;}
    bool hosting()const{return hosting_;}
    std::uint16_t port()const{return listener_?listener_->port().value_or(0):0;}
    // Local owner only; never included in status, checkpoint or wire frames.
    std::optional<std::string> invitation()const{
        if(!hosting_||!ready()||!lan_invitation_allowed_||!tls_||!port())return std::nullopt;
        return std::to_string(port())+"\n"+tls_->invitation_code()+"\n"+std::to_string(epoch_);
    }
    // Advertisement is optional, host-only and never enables a new TCP listener.
    bool enable_discovery(std::uint16_t udp_port=discovery_port){
        if(!hosting_||!ready()||!lan_invitation_allowed_)return false;
        if(discovery_)return true;
        discovery_=DiscoveryResponder::create("0.0.0.0",udp_port);
        if(!discovery_&&udp_port==discovery_port)
            discovery_=DiscoveryResponder::create("0.0.0.0",editor_discovery_fallback_port);
        if(discovery_)discovery_start_=std::chrono::steady_clock::now();
        return discovery_.has_value();
    }
    std::optional<std::uint16_t> discovery_endpoint()const{return discovery_?discovery_->port():std::nullopt;}
    std::uint64_t revision()const{return revision_;}
    std::uint64_t base()const{return base_;}
    DraftResult result()const{return result_;}
    std::size_t participants()const{return hosting_?1+static_cast<std::size_t>(std::count_if(peers_.begin(),peers_.end(),[](const auto& peer){return peer.joined&&peer.socket.open();})):0;}
    void close(){discovery_.reset();if(listener_)listener_->close();if(guest_)guest_->close();peers_.clear();dialing_.reset();tls_.reset();pending_=0;guest_ready_=false;reconnecting_=false;}
    const std::string& latest()const{return draft_;}
    bool pulled(){if(!ready()||pending())return false;base_=revision_;base_json_=draft_;needs_pull_=false;uncertain_=false;result_=DraftResult::state;return true;}
    bool needs_pull()const{return needs_pull_;}
    const std::string& base_json()const{return base_json_;}
    std::size_t last_proposal_bytes()const{return last_proposal_bytes_;}
    bool last_patch()const{return last_patch_;}
    bool history_step(bool redo){
        if(!hosting_||!ready()||revision_==UINT64_MAX)return false;
        auto& from=redo?redo_:undo_;auto& to=redo?undo_:redo_;
        if(from.empty())return false;
        push(to,draft_);auto value=std::move(from.back());from.pop_back();commit(std::move(value));
        needs_pull_=true;broadcast();return true;
    }
    bool publish(const frame::Design& d,bool allow_merge=false){
        if(!ready()||pending()||!base_||needs_pull_)return false;
        auto json=frame::encode_json(d);if(!json||json->size()>draft_limit)return false;
        if(hosting_){
            result_=replace(base_,*json,allow_merge);
            if(result_==DraftResult::accepted){base_=revision_;base_json_=draft_;broadcast();}
            else if(result_==DraftResult::merged){needs_pull_=true;broadcast();}
            return result_==DraftResult::accepted||result_==DraftResult::merged;
        }
        if(serial_==UINT64_MAX)return false;
        auto kind=allow_merge?Kind::draft_merge:Kind::draft_proposal;
        auto patch=encode_draft_patch(base_json_,*json);
        const bool compact=patch&&patch->size()<json->size();
        if(compact){kind=allow_merge?Kind::draft_patch_merge:Kind::draft_patch;json=std::move(patch);}
        auto bytes=draft_message(kind,{epoch_,base_,serial_+1,DraftResult::state,std::move(*json)});
        if(!bytes||!guest_->queue(*bytes))return false;
        last_patch_=compact;last_proposal_bytes_=bytes->size();pending_=++serial_;return true;
    }
    bool pump(){
        const auto now=std::chrono::steady_clock::now();
        if(!open()){
            if(hosting_)return false;
            if(!reconnecting_&&tls_)lost();
            return retry(now);
        }
        if(hosting_){
            for(unsigned i=0;i<4;++i){
                auto socket=listener_->accept();if(!socket)break;
                if(peers_.size()<4)peers_.push_back({FramedSocket(std::move(*socket),tls_,true),now,{},0,false});
            }
            for(auto& peer:peers_){
                if(!peer.socket.pump()||(!peer.joined&&now-peer.opened>std::chrono::seconds(5))){peer.socket.close();continue;}
                auto packet=peer.socket.pop();if(!packet)continue;
                if(!peer.joined){
                    Reader r(*packet);auto version=r.header(Kind::draft_hello);
                    if(!version||*version!=handshake_version||!r.done()){peer.socket.close();continue;}
                    peer.joined=true;if(!send(peer))peer.socket.close();continue;
                }
                const auto kind=packet->size()>4?static_cast<Kind>((*packet)[4]):Kind::hello;
                const bool compact=kind==Kind::draft_patch||kind==Kind::draft_patch_merge;
                const bool merge=kind==Kind::draft_merge||kind==Kind::draft_patch_merge;
                if(!compact&&!merge&&kind!=Kind::draft_proposal){peer.socket.close();continue;}
                auto proposal=decode_draft(kind,*packet);
                if(!proposal||proposal->epoch!=epoch_||proposal->serial<=peer.serial||proposal->result!=DraftResult::state){peer.socket.close();continue;}
                peer.serial=proposal->serial;
                DraftResult answer=DraftResult::rate_limited;
                if(!peer.proposal||now-*peer.proposal>=std::chrono::milliseconds(100)){
                    peer.proposal=now;
                    if(compact){
                        auto base=std::find_if(revisions_.begin(),revisions_.end(),[&](const auto& item){return item.number==proposal->revision;});
                        if(base==revisions_.end())answer=DraftResult::base_expired;
                        else if(auto candidate=apply_draft_patch(base->json,proposal->json))answer=replace(proposal->revision,*candidate,merge);
                        else answer=DraftResult::invalid;
                    }else answer=replace(proposal->revision,proposal->json,merge);
                }
                if(!send(peer,peer.serial,answer))peer.socket.close();
                if(answer==DraftResult::accepted||answer==DraftResult::merged)broadcast(&peer);
            }
            std::erase_if(peers_,[](const auto& peer){return !peer.socket.open();});
            if(discovery_){
                const auto seconds=std::chrono::duration_cast<std::chrono::seconds>(now-discovery_start_).count();
                discovery_->pump(static_cast<std::uint64_t>(std::max<std::int64_t>(0,seconds))*120,
                    DiscoveryInfo{0,epoch_,port(),static_cast<unsigned>(participants()),5,false,Competition::none,tls_->protected_room(),true});
            }
            return true;
        }
        if(!guest_->pump()||(!guest_ready_&&now>handshake_deadline_)){lost();return reconnecting_;}
        for(unsigned i=0;i<8;++i){
            auto packet=guest_->pop();if(!packet)break;
            auto msg=decode_draft(Kind::draft_state,*packet);
            if(!msg||(epoch_&&msg->epoch!=epoch_)||msg->revision<revision_||
                (msg->serial&&(msg->serial!=pending_||msg->result==DraftResult::state))||
                (!msg->serial&&msg->result!=DraftResult::state)){close();return false;}
            auto canonical=canonical_draft(msg->json);
            if(!canonical||(msg->revision==revision_&&*canonical!=draft_)){close();return false;}
            if(!guest_ready_){
                if(msg->serial){close();return false;}
                server_pin_=guest_->peer_fingerprint();
                if(!tls_->protected_room()&&!server_pin_){close();return false;}
                guest_ready_=true;
                if(reconnecting_){++reconnects_;reconnecting_=false;retries_=0;}
            }
            epoch_=msg->epoch;revision_=msg->revision;draft_=std::move(*canonical);
            if(msg->serial){pending_=0;result_=msg->result;if(result_==DraftResult::accepted){base_=revision_;base_json_=draft_;}else if(result_==DraftResult::merged)needs_pull_=true;}
        }
        return open();
    }
    std::string status()const{
        if(reconnecting_)return "Reconnecting to same editor room; local workspace retained"+(uncertain_?std::string(" | acknowledgment lost; do not replay"):std::string{});
        if(!open())return "Disconnected; local workspace retained";
        if(!ready())return "Connecting to shared editor";
        const char* result=result_==DraftResult::accepted?"accepted":result_==DraftResult::conflict?"conflict; local changes retained":result_==DraftResult::rate_limited?"rate limited; retry":result_==DraftResult::invalid?"invalid draft":result_==DraftResult::merged?"merged; pull latest":result_==DraftResult::base_expired?"base expired; preserve local work before pulling":"ready";
        return std::string(hosting_?"Host":"Guest")+" | room revision "+std::to_string(revision_)+" | local base "+std::to_string(base_)+
            (hosting_?" | participants "+std::to_string(participants())+" | undo "+std::to_string(undo_.size())+" | redo "+std::to_string(redo_.size()):"")+(pending()?" | awaiting response":" | "+std::string(result))+(needs_pull_?" | pull required":"")+(uncertain_?" | acknowledgment lost; preserve local draft before pull":"")+(reconnects_?" | reconnects "+std::to_string(reconnects_):"");
    }
};
}
