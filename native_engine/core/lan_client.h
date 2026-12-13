#pragma once
#include "lan_host.h"
namespace cv::net {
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
} // namespace cv::net
