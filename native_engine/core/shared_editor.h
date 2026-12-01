#pragma once
#include "lan_session.h"
namespace cv::net {
// A separate, non-physics room. Complete draft proposals are transactional:
// one revision wins, stale proposals never overwrite the authoritative draft.
inline constexpr std::size_t draft_header=38;
inline constexpr std::size_t draft_limit=max_frame-draft_header;
enum class DraftResult:std::uint8_t {state,accepted,conflict,rate_limited,invalid};
struct DraftMessage {
    std::uint64_t epoch{},revision{},serial{};
    DraftResult result=DraftResult::state;
    std::string json;
};
inline std::optional<Bytes> draft_message(Kind kind,const DraftMessage& m){
    if(!m.epoch||!m.revision||m.json.empty()||m.json.size()>draft_limit||
       static_cast<unsigned>(m.result)>4)return std::nullopt;
    Writer w;w.header(kind,m.epoch);w.u64(m.revision);w.u64(m.serial);w.u8(static_cast<std::uint8_t>(m.result));
    auto bytes=w.finish();bytes.insert(bytes.end(),m.json.begin(),m.json.end());return bytes;
}
inline std::optional<DraftMessage> decode_draft(Kind kind,std::span<const std::uint8_t> bytes){
    constexpr std::size_t header=30;
    if(bytes.size()<=header||bytes.size()-header>draft_limit)return std::nullopt;
    Reader r(bytes.first(header));auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    DraftMessage m;m.epoch=*epoch;m.revision=r.u64();m.serial=r.u64();const auto result=r.u8();
    if(!r.done()||!m.revision||result>4)return std::nullopt;
    m.result=static_cast<DraftResult>(result);
    m.json.assign(reinterpret_cast<const char*>(bytes.data()+header),bytes.size()-header);return m;
}
inline std::optional<std::string> canonical_draft(std::string_view bytes){
    frame::Design design;if(bytes.empty()||bytes.size()>draft_limit||!frame::decode_json(bytes,design))return std::nullopt;
    auto canonical=frame::encode_json(std::move(design));if(!canonical||canonical->size()>draft_limit)return std::nullopt;
    return canonical;
}
class SharedEditorRoom {
    using Time=std::chrono::steady_clock::time_point;
    std::unique_ptr<SocketRuntime> runtime_;
    std::optional<TcpSocket> listener_;
    std::shared_ptr<TlsContext> tls_;
    struct Peer {FramedSocket socket;Time opened;std::optional<Time> proposal;std::uint64_t serial{};bool joined{};};
    std::vector<Peer> peers_;
    std::optional<FramedSocket> guest_;
    std::string draft_;
    std::uint64_t epoch_{},revision_{},base_{},serial_{},pending_{};
    bool hosting_{};
    DraftResult result_=DraftResult::state;
    SharedEditorRoom():runtime_(std::make_unique<SocketRuntime>()){}
    bool send(Peer& peer,std::uint64_t serial=0,DraftResult result=DraftResult::state){
        auto bytes=draft_message(Kind::draft_state,{epoch_,revision_,serial,result,draft_});
        return bytes&&peer.socket.queue(*bytes,serial?QueueClass::reliable:QueueClass::snapshot);
    }
    void broadcast(const Peer* skip=nullptr){
        for(auto& peer:peers_)if(&peer!=skip&&peer.joined&&peer.socket.open()&&!send(peer))peer.socket.close();
    }
    DraftResult replace(std::uint64_t expected,std::string_view json){
        if(expected!=revision_)return DraftResult::conflict;
        auto canonical=canonical_draft(json);
        if(!canonical||revision_==UINT64_MAX)return DraftResult::invalid;
        if(*canonical!=draft_){draft_=std::move(*canonical);++revision_;}
        return DraftResult::accepted;
    }
public:
    static std::optional<SharedEditorRoom> host(const frame::Design& d,std::uint16_t port,std::string_view code,std::string_view bind="0.0.0.0"){
        SharedEditorRoom room;if(!room.runtime_->ready())return std::nullopt;
        auto json=frame::encode_json(d);auto token=new_resume_token();
        room.tls_=TlsContext::create(true,code);room.listener_=TcpSocket::listen(bind,port);
        if(!json||json->size()>draft_limit||!token.valid()||!room.tls_||!room.listener_)return std::nullopt;
        room.epoch_=token.first?token.first:token.second;room.revision_=room.base_=1;room.draft_=std::move(*json);room.hosting_=true;return room;
    }
    static std::optional<SharedEditorRoom> join(std::string_view ip,std::uint16_t port,std::string_view code){
        SharedEditorRoom room;if(!room.runtime_->ready())return std::nullopt;
        auto tls=TlsContext::create(false,code);auto socket=TcpSocket::connect(ip,port);
        if(!tls||!socket)return std::nullopt;
        room.guest_.emplace(std::move(*socket),std::move(tls),false);
        Writer w;w.header(Kind::draft_hello,handshake_version);
        if(!room.guest_->queue(w.finish()))return std::nullopt;
        return room;
    }
    bool open()const{return hosting_?listener_&&listener_->open():guest_&&guest_->open();}
    bool ready()const{return open()&&revision_!=0;}
    bool pending()const{return pending_!=0;}
    bool hosting()const{return hosting_;}
    std::uint16_t port()const{return listener_?listener_->port().value_or(0):0;}
    std::uint64_t revision()const{return revision_;}
    std::uint64_t base()const{return base_;}
    DraftResult result()const{return result_;}
    std::size_t participants()const{return hosting_?1+static_cast<std::size_t>(std::count_if(peers_.begin(),peers_.end(),[](const auto& peer){return peer.joined&&peer.socket.open();})):0;}
    void close(){if(listener_)listener_->close();if(guest_)guest_->close();peers_.clear();tls_.reset();pending_=0;}
    const std::string& latest()const{return draft_;}
    bool pulled(){if(!ready()||pending())return false;base_=revision_;result_=DraftResult::state;return true;}
    bool publish(const frame::Design& d){
        if(!ready()||pending()||!base_)return false;
        auto json=frame::encode_json(d);if(!json||json->size()>draft_limit)return false;
        if(hosting_){
            result_=replace(base_,*json);
            if(result_==DraftResult::accepted){base_=revision_;broadcast();}
            return result_==DraftResult::accepted;
        }
        if(serial_==UINT64_MAX)return false;
        auto bytes=draft_message(Kind::draft_proposal,{epoch_,base_,serial_+1,DraftResult::state,std::move(*json)});
        if(!bytes||!guest_->queue(*bytes))return false;
        pending_=++serial_;return true;
    }
    bool pump(){
        if(!open())return false;
        const auto now=std::chrono::steady_clock::now();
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
                auto proposal=decode_draft(Kind::draft_proposal,*packet);
                if(!proposal||proposal->epoch!=epoch_||proposal->serial<=peer.serial||proposal->result!=DraftResult::state){peer.socket.close();continue;}
                peer.serial=proposal->serial;
                DraftResult answer=DraftResult::rate_limited;
                if(!peer.proposal||now-*peer.proposal>=std::chrono::milliseconds(100)){
                    peer.proposal=now;answer=replace(proposal->revision,proposal->json);
                }
                if(!send(peer,peer.serial,answer))peer.socket.close();
                if(answer==DraftResult::accepted)broadcast(&peer);
            }
            std::erase_if(peers_,[](const auto& peer){return !peer.socket.open();});
            return true;
        }
        if(!guest_->pump())return false;
        for(unsigned i=0;i<8;++i){
            auto packet=guest_->pop();if(!packet)break;
            auto msg=decode_draft(Kind::draft_state,*packet);
            if(!msg||(epoch_&&msg->epoch!=epoch_)||msg->revision<revision_||
                (msg->serial&&(msg->serial!=pending_||msg->result==DraftResult::state))||
                (!msg->serial&&msg->result!=DraftResult::state)){close();return false;}
            auto canonical=canonical_draft(msg->json);
            if(!canonical||(msg->revision==revision_&&*canonical!=draft_)){close();return false;}
            epoch_=msg->epoch;revision_=msg->revision;draft_=std::move(*canonical);
            if(msg->serial){pending_=0;result_=msg->result;if(result_==DraftResult::accepted)base_=revision_;}
        }
        return open();
    }
    std::string status()const{
        if(!open())return "Disconnected; local workspace retained";
        if(!ready())return "Connecting to shared editor";
        const char* result=result_==DraftResult::accepted?"accepted":result_==DraftResult::conflict?"conflict; local changes retained":result_==DraftResult::rate_limited?"rate limited; retry":result_==DraftResult::invalid?"invalid draft":"ready";
        return std::string(hosting_?"Host":"Guest")+" | room revision "+std::to_string(revision_)+" | local base "+std::to_string(base_)+
            (hosting_?" | participants "+std::to_string(participants()):"")+(pending()?" | awaiting response":" | "+std::string(result));
    }
};
}
