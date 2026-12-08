#pragma once
#include "lan_session.h"
#include "convoy_session.h"
#include "presentation_clock.h"
#include "audio_presentation.h"
#include <random>
namespace cv::play {
class LanPlay {
    // Winsock lifetime extends beyond the listener and client sockets.
    std::unique_ptr<net::SocketRuntime> runtime_;
    std::optional<net::LanHost> server_;
    net::LanClient client_;
    Ground ground_;
    core::FixedStep clock_;
    render::Scene scene_storage_;
    net::PresentationClock presentation_;
    PartId cab_{};
    bool hosting_{},terrain_ready_{};
    std::uint16_t port_{};
    double since_input_{1},snapshot_age_{},connecting_time_{};
    std::optional<std::uint64_t> snapshot_tick_;
    std::optional<net::ResumeToken> resume_token_;
    PlayerId resume_player_{};
    unsigned pulse_group_=1;
    std::uint32_t observed_round_{};
    net::MatchPhase observed_phase_=net::MatchPhase::none;
    std::string reconnect_ip_,reconnect_code_;
    std::optional<net::Fingerprint> server_fingerprint_;
    std::optional<net::TcpSocket> dialing_;
    std::optional<std::uint64_t> expected_epoch_;
    unsigned retry_attempts_{},reconnects_{};
    bool retrying_{},dial_pending_{},neutral_required_{},stopped_{},camera_initialized_{},stalled_{};
    std::uint64_t control_stalls_{};
    double retry_delay_{},dial_age_{},visual_lead_ms_{};
    std::uint64_t terrain_generation_{};
    static constexpr unsigned max_retries=5;
    LanPlay(std::unique_ptr<net::SocketRuntime> runtime,std::optional<net::LanHost> server,net::LanClient client,PartId cab,std::uint16_t port)
        :runtime_(std::move(runtime)),server_(std::move(server)),client_(std::move(client)),cab_(cab),hosting_(server_.has_value()),port_(port){}
    static PartId cab(const frame::Design& d){
        for(const auto& p:d.blocks.parts)if(p.kind=="cab")return p.id;
        return 0;
    }
    void disconnect(){
        client_.close();server_.reset();dialing_.reset();presentation_.reset();retrying_=false;stopped_=true;
        if(!reconnect_code_.empty())OPENSSL_cleanse(reconnect_code_.data(),reconnect_code_.size());
        reconnect_code_.clear();resume_token_.reset();expected_epoch_.reset();server_fingerprint_.reset();
    }
    void lost(){
        client_.close();dialing_.reset();presentation_.reset();visual_lead_ms_=0;
        if(hosting_||stopped_||!expected_epoch_||!resume_token_||retry_attempts_>=max_retries){disconnect();return;}
        retrying_=true;neutral_required_=true;stalled_=false;
        retry_delay_=0.5*double(1u<<std::min(retry_attempts_,3u));dial_age_=0;
    }
    void retry(double seconds){
        if(!retrying_||client_.open()||stopped_)return;
        if(!dialing_){
            retry_delay_-=seconds;if(retry_delay_>0)return;
            if(retry_attempts_>=max_retries){disconnect();return;}
            ++retry_attempts_;dial_age_=0;
            dialing_=net::TcpSocket::begin_connect(reconnect_ip_,port_,dial_pending_);
            if(!dialing_){lost();return;}
        }
        dial_age_+=seconds;
        const auto result=dial_pending_?dialing_->connect_status():net::IoStatus::progress;
        if(result==net::IoStatus::again&&dial_age_<2)return;
        if(result!=net::IoStatus::progress){lost();return;}
        auto next=net::LanClient::resume_socket(std::move(*dialing_),*expected_epoch_,*resume_token_,reconnect_code_,server_fingerprint_);dialing_.reset();
        if(!next){lost();return;}
        client_=std::move(*next);snapshot_tick_.reset();snapshot_age_=0;connecting_time_=0;since_input_=1;
        terrain_ready_=false;camera_initialized_=false;
    }
    void receive(){
        if(!client_.poll()){lost();return;}
        if(client_.greeting()&&expected_epoch_&&(client_.greeting()->epoch!=*expected_epoch_||client_.greeting()->player!=resume_player_||client_.greeting()->token!=*resume_token_)){disconnect();return;}
        if(!terrain_ready_&&client_.greeting()){
            auto g=maps::ground(client_.greeting()->map);
            if(!g){disconnect();return;}
            ground_=std::move(*g);terrain_ready_=true;++terrain_generation_;
        }
        if(client_.roster()){
            const auto& roster=*client_.roster();
            if(roster.round!=observed_round_){camera_initialized_=false;neutral_required_=true;}
            if(roster.phase==net::MatchPhase::running&&observed_phase_!=roster.phase)neutral_required_=true;
            observed_round_=roster.round;observed_phase_=roster.phase;
        }
        if(client_.replica()&&client_.replica()->current()){
            const auto tick=client_.replica()->current()->tick;
            if(snapshot_tick_!=tick){
                snapshot_tick_=tick;snapshot_age_=0;stalled_=false;
                presentation_.observe(tick,client_.replica()->interval_ticks());
                expected_epoch_=client_.greeting()->epoch;resume_token_=client_.greeting()->token;resume_player_=client_.greeting()->player;
                server_fingerprint_=client_.peer_fingerprint();
                if(retrying_){retrying_=false;retry_attempts_=0;++reconnects_;}
            }
        }
    }
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    bool detailed_models=false;
    static std::optional<LanPlay> host(const frame::Design& design,std::uint16_t port,std::string_view bind="127.0.0.1",bool cooperative=false,unsigned capacity=8,const maps::Definition* selected_map=nullptr,bool discover=false,net::Competition competition=net::Competition::none,std::string_view code={}){
        const auto map=selected_map?*selected_map:cooperative?convoy_yard():match_yard();
        if(!cab(design)||!Vehicle::create_hybrid(design)||!maps::admission(map,design).empty())return std::nullopt;
        auto runtime=std::make_unique<net::SocketRuntime>();if(!runtime->ready())return std::nullopt;
        std::random_device random;
        const auto epoch=(std::uint64_t(random())<<32)^std::uint64_t(random())^
            static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        auto server=net::LanHost::create(map,epoch?epoch:1,bind,port,cooperative,capacity,selected_map!=nullptr,competition,3600,code);
        if(!server||!server->port())return std::nullopt;
        const auto actual=*server->port();
        if(discover)server->enable_discovery(bind);
        auto client=net::LanClient::connect("127.0.0.1",actual,design,code,server->fingerprint());
        if(!client)return std::nullopt;
        LanPlay p(std::move(runtime),std::move(server),std::move(*client),cab(design),actual);
        p.camera.distance=14;p.camera.pitch=0.48;p.camera.yaw=std::acos(-1.0);return p;
    }
    static bool valid_join_design(const frame::Design& design){return cab(design)&&Vehicle::create_hybrid(design).has_value();}
    // The caller owns the socket runtime until the connected nonblocking socket is handed over.
    static std::optional<LanPlay> join_socket(const frame::Design& design,std::string_view ip,std::uint16_t port,std::string_view code,
            std::unique_ptr<net::SocketRuntime> runtime,net::TcpSocket socket){
        if(!runtime||!runtime->ready()||!cab(design))return std::nullopt;
        auto client=net::LanClient::from_socket(std::move(socket),design,code);if(!client)return std::nullopt;
        LanPlay p(std::move(runtime),{},std::move(*client),cab(design),port);
        p.reconnect_ip_=ip;p.reconnect_code_=code;p.neutral_required_=true;
        p.camera.distance=14;p.camera.pitch=0.48;p.camera.yaw=std::acos(-1.0);return p;
    }
    static std::optional<LanPlay> join(const frame::Design& design,std::string_view ip,std::uint16_t port,std::string_view code={}){
        if(!valid_join_design(design))return std::nullopt;
        auto runtime=std::make_unique<net::SocketRuntime>();if(!runtime->ready())return std::nullopt;
        auto socket=net::TcpSocket::connect(ip,port);if(!socket)return std::nullopt;
        return join_socket(design,ip,port,code,std::move(runtime),std::move(*socket));
    }
    // Initial admission is pumped without advancing gameplay or sending drive input.
    const char* initial_join_stage()const{
        return connected()?"LAN JOIN READY":client_.greeting()?"LAN JOIN SNAPSHOT":client_.secure()?"LAN JOIN GAME":"LAN JOIN TLS";
    }
    bool poll_initial_join(){if(!client_.open()||hosting_)return false;receive();return client_.open()&&!stopped_&&!retrying_;}
    const Ground& ground()const{return ground_;}
    bool terrain_ready()const{return terrain_ready_;}
    bool connected()const{return !retrying_&&client_.open()&&client_.greeting().has_value()&&snapshot_tick_.has_value();}
    std::uint64_t terrain_generation()const{return terrain_generation_;}
    unsigned reconnects()const{return reconnects_;}
    unsigned retry_attempts()const{return retry_attempts_;}
    double visual_lead_ms()const{return visual_lead_ms_;}
    double presentation_delay_ms()const{return presentation_.delay_ms();}
    std::uint64_t presentation_discontinuities()const{return presentation_.discontinuities();}
    bool controls_armed()const{return connected()&&!stalled_&&!neutral_required_&&!client_.resyncing();}
    bool stalled()const{return stalled_;}
    bool audio_ready()const{return connected()&&!stalled_&&!client_.resyncing();}
    bool replay_ready()const{return terrain_ready_&&audio_ready();}
    // Independent consumer: recording must not drain the live audio baseline.
    void replay_audio(AudioPresentation& presentation,std::optional<std::uint64_t>& module_tick,AudioFrame& audio)const{
        if(!replay_ready()){presentation.reset();module_tick.reset();return;}
        if(roster())presentation.roster(*roster(),player(),[&](PlayerId source_id){
            const auto source=audio_source(source_id);
            return source?audio_location(*source,camera.target,camera.yaw):AudioLocation{};
        },audio);
        if(cargo())presentation.cargo(*cargo(),audio);
        if(roster()&&roster()->sounds.empty()&&modules()&&module_tick!=modules()->tick){
            module_tick=modules()->tick;
            std::vector<AudioEquipment> equipment;
            equipment.reserve(std::min<std::size_t>(128,modules()->entries.size()));
            for(const auto& module:modules()->entries){
                if(equipment.size()>=128)break;
                const bool winch=module.kind==net::ModuleKind::winch;
                const bool actuator=module.kind==net::ModuleKind::servo||module.kind==net::ModuleKind::piston;
                equipment.push_back({module.part,module.cargo,module.position,actuator||(winch&&module.cargo!=0),false});
            }
            presentation.equipment(std::move(equipment),audio);
        }
        if(audio.cues&(AudioFrame::success|AudioFrame::failure)){audio.engine=0;audio.rolling=0;}
    }
    void audio_rolling(AudioFrame& audio)const{
        if(!audio_ready()||!roster()||!client_.replica()||!client_.replica()->current()||!client_.replica()->previous())return;
        const auto& r=*roster();
        if(r.competition!=net::Competition::none&&r.phase!=net::MatchPhase::running)return;
        for(const auto id:r.players){
            if(std::binary_search(r.detached.begin(),r.detached.end(),id))continue;
            if(auto speed=wheel_motion(*client_.replica()->previous(),*client_.replica()->current(),id)){
                if(id==player())audio.engine=rolling_level(*speed);
                else if(const auto source=audio_source(id))rolling_source(audio,*speed,audio_location(*source,camera.target,camera.yaw));
            }
        }
    }
    std::optional<Vec3> audio_source(PlayerId id)const{
        if(!audio_ready()||!client_.replica()||!client_.replica()->current())return std::nullopt;
        for(const auto& i:client_.replica()->current()->scene.instances)
            if(i.key.player==id&&i.key.kind==render::Kind::part)return i.shape.center;
        return std::nullopt;
    }
    std::uint64_t control_stalls()const{return control_stalls_;}
    std::uint64_t delta_reuses()const{return server_?server_->delta_reuses():0;}
    std::uint64_t delta_builds()const{return server_?server_->delta_builds():0;}
    std::size_t throttled_peers()const{return server_?server_->throttled_peers():0;}
    std::uint64_t adaptive_skips()const{return server_?server_->adaptive_skips():0;}
    std::uint64_t deferred_frames()const{return server_?server_->deferred_frames():0;}
    std::string host_diagnostics()const{return server_?server_->diagnostic_text():std::string{};}
    bool reconnect(){
        if(hosting_||stopped_||!connected()||!expected_epoch_)return false;
        lost();return retrying_;
    }
    bool hosting()const{return hosting_;}
    bool authenticated()const{return client_.authenticated();}
    std::uint64_t wire_tx()const{return server_?server_->wire_tx():client_.wire_tx();}
    std::uint64_t wire_rx()const{return server_?server_->wire_rx():client_.wire_rx();}
    bool discoverable()const{return server_&&server_->discovery_endpoint().has_value();}
    std::uint16_t port()const{return port_;}
    PlayerId player()const{return client_.greeting()?client_.greeting()->player:0;}
    std::uint64_t snapshot_tick()const{return snapshot_tick_.value_or(0);}
    std::size_t shapes()const{return client_.replica()&&client_.replica()->current()?client_.replica()->current()->scene.instances.size():0;}
    const char* status()const{return retrying_?"reconnecting":!client_.open()?"disconnected":client_.resyncing()?"resynchronizing":connected()?"connected":"connecting";}
    const std::optional<net::Modules>& modules()const{return client_.modules();}
    const std::optional<net::CargoProgress>& cargo()const{return client_.cargo();}
    const std::optional<net::Roster>& roster()const{return client_.roster();}
    const net::LinkTelemetry& telemetry()const{return client_.telemetry();}
    std::uint64_t keyframes()const{return client_.keyframes();}
    std::uint64_t deltas()const{return client_.deltas();}
    std::uint64_t state_bytes()const{return client_.state_bytes();}
    std::uint64_t recoveries()const{return client_.recoveries();}
    std::size_t history_count()const{return client_.history().size();}
    std::uint64_t host_state_bytes()const{return server_?server_->state_bytes():0;}
    std::uint64_t host_full_equivalent()const{return server_?server_->full_equivalent_bytes():0;}
    std::size_t pending_bytes()const{return client_.pending_bytes();}
    std::uint64_t replaced_inputs()const{return client_.replaced_inputs();}
    std::uint64_t replaced_snapshots()const{return server_?server_->replaced_snapshots():0;}
    std::size_t host_peak_pending()const{return server_?server_->peak_pending():0;}
    std::uint64_t slow_disconnects()const{return server_?server_->slow_disconnects():0;}
    const std::optional<net::Receipt>& receipt()const{return client_.receipt();}
    std::string command(std::string_view action,std::string_view payload={}){
        if(action=="lan_room_ui"){
            // Local presentation only. No secret or transport address is serialized.
            const auto& r=roster();
            const bool connected_now=connected();
            int lock=-1;if(server_&&hosting_&&connected_now)lock=server_->admission_locked()?1:0;
            std::string out="LAN_ROOM1\n"+std::to_string(hosting_)+"\t"+std::to_string(connected_now)+"\t"+std::to_string(player())+
                "\t"+std::to_string(lock)+"\t"+status()+"\t"+std::to_string(r?r->capacity:0)+"\t"+
                std::to_string(r?static_cast<unsigned>(r->competition):0)+"\t"+std::to_string(r?static_cast<unsigned>(r->phase):0)+"\t"+
                std::to_string(r?r->round:0)+"\t"+std::to_string(r?r->countdown:0)+"\t"+std::to_string(r&&r->cooperative)+"\t"+
                std::to_string(connected_now&&(server_?server_->guest_build_allowed():client_.guest_build_allowed()))+"\t"+
                std::to_string(connected_now?client_.build_status():0u)+"\n";
            if(r)for(auto id:r->players){
                const bool detached=std::find(r->detached.begin(),r->detached.end(),id)!=r->detached.end();
                const bool ready=std::find(r->ready.begin(),r->ready.end(),id)!=r->ready.end();
                unsigned team=0;for(const auto& m:r->members)if(m.id==id){team=m.team;break;}
                const bool can_build=server_&&hosting_&&connected_now&&id!=player()&&server_->guest_build_allowed(id);
                out+=std::to_string(id)+"\t"+std::to_string(detached)+"\t"+std::to_string(ready)+"\t"+std::to_string(team)+"\t"+std::to_string(can_build)+"\n";
            }
            return out;
        }
        // The greeting already contains the validated original map. Export only
        // that immutable layout, never current poses, player designs or TLS data.
        if(action=="lan_map_export"){
            if(!connected()||!roster()||!client_.greeting()||client_.resyncing())return "Connect to a sandbox room first";
            const auto& r=*roster();
            const auto& map=client_.greeting()->map;
            if(r.cooperative||r.competition!=net::Competition::none||!map.goals.empty()||
               !map.targets.empty()||map.time_limit!=0||map.rules.enabled())return "Only free-play room layouts can be saved";
            auto json=maps::encode(map);
            return json?"SANDBOX MAP JSON\n"+*json:"Sandbox map export failed";
        }
        if(action=="lan_layout_sync"||(!hosting_&&action=="lan_live_map_export")){
            if(!payload.empty()||!connected()||client_.resyncing()||!client_.layout_revision())return "Connect to a sandbox room first";
            if(client_.constructed_layout())return action=="lan_layout_sync"?"Constructed room layout synchronized":"SANDBOX MAP JSON\n"+*client_.constructed_layout();
            if(client_.layout_pending())return "Room layout request pending";
            return client_.request_layout()?"Room layout requested; retry after synchronization":"Room layout unavailable; retry shortly";
        }
        if(action=="lan_build_player_allow"||action=="lan_build_player_deny"){
            if(!server_||!hosting_||!connected()||client_.resyncing())return "Only the connected room host can build";
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,1000000,id)||static_cast<PlayerId>(id)==player())return "Invalid player ID";
            const bool allowed=action=="lan_build_player_allow";
            return server_->set_player_build(player(),static_cast<PlayerId>(id),allowed)?
                (allowed?"Player building allowed":"Player building disabled"):"Player build permission unavailable";
        }
        if(action=="lan_build_allow"||action=="lan_build_deny"){
            if(!server_||!hosting_||!connected()||client_.resyncing()||!payload.empty())return "Only the connected room host can build";
            return server_->set_guest_build(player(),action=="lan_build_allow")?
                (action=="lan_build_allow"?"Guest building allowed":"Guest building disabled"):"Sandbox tools unavailable in this mode";
        }
        if(action=="lan_sandbox_spawn"&&!hosting_){
            if(!connected()||!client_.guest_build_allowed())return "Only the connected room host can build";
            return client_.request_build(payload)?"Build request queued; refresh room status":"Build request unavailable";
        }
        if(action=="lan_sandbox_spawn"||action=="lan_sandbox_remove"||action=="lan_sandbox_clear"||action=="lan_live_map_export"){
            if(!server_||!hosting_||!connected()||client_.resyncing())return "Only the connected room host can build";
            return server_->sandbox_command(player(),action,payload);
        }
        if(action=="lan_reconnect")return reconnect()?"Reconnecting":"Reconnect unavailable";
        // Never send this response over the network or include it in diagnostics.
        if(action=="lan_invitation"){
            if(!server_||!hosting_||!connected())return "Only the connected room host can share an invitation";
            if(server_->admission_locked())return "Unlock room admission before sharing an invitation";
            return "LAN INVITATION\n"+std::to_string(port_)+"\n"+server_->local_invitation_code();
        }
        // Operator actions run locally on the owning game thread, never as
        // network messages. Guests have no administrative authority.
        if(action=="lan_admin"||action=="lan_lock"||action=="lan_unlock"||action=="lan_kick"){
            if(!server_||!hosting_||!connected())return "Only the connected room host can administer this room";
            if(action=="lan_lock"||action=="lan_unlock"){
                server_->lock_admission(action=="lan_lock");
                return server_->admission_locked()?"Admission locked; reconnects remain available":"Admission unlocked";
            }
            if(action=="lan_kick"){
                json::Value value;int id=0;
                if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,1000000,id))return "Invalid player ID";
                if(static_cast<PlayerId>(id)==player())return "Cannot remove local host";
                return server_->kick(static_cast<PlayerId>(id))?"Player removed without reservation":"Player not found";
            }
            std::string out="LAN ADMIN\nAdmission: ";
            out+=server_->admission_locked()?"locked":"open";
            out+=" | local player #"+std::to_string(player())+"\n";
            out+=server_->diagnostic_text();
            return out;
        }
        if(action=="lan_ready"||action=="lan_unready"){
            if(!connected()||!roster()||roster()->competition==net::Competition::none)return "No competitive lobby";
            return client_.vote(action=="lan_ready")?"Vote queued; check lobby":"Vote unavailable";
        }
        if(action=="lan_history"){
            if(!connected()||!roster()||roster()->competition==net::Competition::none)return "No competitive room";
            std::string out="LAN RESULTS\nCompleted rounds (latest 16)\n";
            if(client_.history().empty())out+="No completed rounds yet";
            for(auto it=client_.history().rbegin();it!=client_.history().rend();++it){
                out+="\nRound "+std::to_string(it->round)+" | "+net::competition_name(it->competition)+" | "+net::match_outcome(it->phase)+" | "+std::to_string(it->elapsed/120)+" s";
                if(it->competition==net::Competition::capture)out+="\n  Control ticks "+std::to_string(it->capture.first)+" : "+std::to_string(it->capture.second);
                if(net::is_race(it->competition)){for(const auto& m:it->members)out+="\n  #"+std::to_string(m.id)+" | checkpoints "+std::to_string(m.checkpoints)+"/"+std::to_string(net::gate_count(it->competition))+" | finish ticks "+std::to_string(m.finish_tick);continue;}
                for(const auto& m:it->members)out+="\n  Team "+std::to_string(m.team)+" #"+std::to_string(m.id)+" | hits "+std::to_string(m.hits)+" | activations "+std::to_string(m.activations)+" | damage "+std::to_string(m.damage_events)+" | repairs "+std::to_string(m.repairs)+" | credits "+std::to_string(m.credits);
            }
            return out;
        }
        if(action=="lan_results"){
            if(!connected()||!roster()||roster()->competition==net::Competition::none)return "No match";
            const auto& r=*roster();
            std::string out="LAN RESULTS\nRound "+std::to_string(r.round)+" | "+net::competition_name(r.competition)+"\n";
            out+=r.phase==net::MatchPhase::first_wins?"Team 1 wins":r.phase==net::MatchPhase::second_wins?"Team 2 wins":r.phase==net::MatchPhase::draw?"Draw":r.phase==net::MatchPhase::running?"Running":"Waiting";
            if(r.countdown)out+=" | Start in "+std::to_string((r.countdown+119)/120)+" s";
            out+=" | "+std::to_string(r.elapsed/120)+" s\n";
            if(r.competition==net::Competition::capture)out+="\nControl ticks "+std::to_string(r.capture.first)+" : "+std::to_string(r.capture.second)+" / "+std::to_string(net::capture_target);
            if(net::is_race(r.competition)){for(const auto& m:r.members)out+="\n#"+std::to_string(m.id)+" | checkpoints "+std::to_string(m.checkpoints)+"/"+std::to_string(net::gate_count(r.competition))+" | finish ticks "+std::to_string(m.finish_tick);return out;}
            auto sorted=r.members;
            std::sort(sorted.begin(),sorted.end(),[](const auto& x,const auto& y){
                if(x.team!=y.team)return x.team<y.team;
                if(x.alive!=y.alive)return x.alive>y.alive;
                if(x.hits!=y.hits)return x.hits>y.hits;
                return x.id<y.id;
            });
            for(const auto& m:sorted)out+="\nTeam "+std::to_string(m.team)+" #"+std::to_string(m.id)+(m.alive?" alive":" eliminated")+" | activations "+std::to_string(m.activations)+" | hits "+std::to_string(m.hits)+" | damage events "+std::to_string(m.damage_events)+" | repairs "+std::to_string(m.repairs)+" | credits "+std::to_string(m.credits);
            return out;
        }
        if(action=="equipment_list"){
            std::string out="EQUIPMENT\n";
            if(modules())for(const auto& m:modules()->entries){
                const char* type=m.kind==net::ModuleKind::winch?"winch":m.kind==net::ModuleKind::gripper?"gripper":m.kind==net::ModuleKind::servo?"servo":"piston";
                out+=std::to_string(m.part)+"\t"+type+"\n";
            }
            return out;
        }
        using A=net::EquipmentAction;
        if(!connected())return "LAN not connected";
        if(action=="match_result")return command("lan_results");
        if(!controls_armed())return "LAN controls awaiting synchronization or neutral input";
        if(action=="weapon_select"){
            json::Value value;int group=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,4,group))return "Invalid pulse group";
            pulse_group_=static_cast<unsigned>(group);return "Pulse group "+std::to_string(group);
        }
        if(action=="weapon_selected"||action=="weapon_reload_selected"){
            if(!roster()||roster()->phase!=net::MatchPhase::running)return "Match not running";
            return client_.equipment(action=="weapon_selected"?A::pulse_fire:A::pulse_reload,pulse_group_)?"Request queued":"Request failed";
        }
        if(action=="match_service"){
            if(!roster()||roster()->competition!=net::Competition::service_duel||roster()->phase!=net::MatchPhase::running)return "Service unavailable";
            return client_.equipment(A::service,0)?"Service requested":"Request failed";
        }
        if(action=="shift_up"||action=="shift_down")return client_.equipment(action=="shift_up"?A::shift_up:A::shift_down,0)?"Request queued":"Request failed";
        const std::map<std::string_view,A> actions{{"winch_attach",A::attach},{"winch_release",A::release},{"winch_in",A::reel_in},{"winch_out",A::reel_out},{"winch_stop",A::reel_stop},
            {"grip_close",A::grip_close},{"grip_open",A::grip_open},{"mechanism_min",A::mechanism_min},{"mechanism_mid",A::mechanism_mid},{"mechanism_max",A::mechanism_max},{"mechanism_hold",A::mechanism_hold}};
        const auto it=actions.find(action);
        if(it==actions.end())return "Command unavailable in LAN";
        if((it->second==A::attach||it->second==A::grip_close)&&roster()&&roster()->cooperative){
            if(!cargo()||!client_.greeting()||cargo()->result!=maps::Result::running||cargo()->completed>=cargo()->total)
                return "Cooperative cargo objective unavailable";
            const auto& goal=client_.greeting()->map.goals[cargo()->completed];
            if(goal.condition==maps::CargoCondition::released)return "Release cargo at cooperative checkpoint";
        }
        json::Value value;int part=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,part))return "Select equipment";
        return client_.equipment(it->second,static_cast<PartId>(part))?"Request queued; check host receipt":"Request failed";
    }
    void resume(){clock_.reset_phase();since_input_=1;}
    void suspend(){disconnect();}
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input,render::Batches* reuse=nullptr,bool record_scene=false){
        if(!std::isfinite(input.throttle)||!std::isfinite(input.steer)||std::abs(input.throttle)>1||std::abs(input.steer)>1)return std::nullopt;
        const double seconds=std::max(0.0,std::chrono::duration<double>(elapsed).count());
        since_input_+=seconds;snapshot_age_+=seconds;connecting_time_+=seconds;
        presentation_.advance(seconds);
        const auto before=clock_.dropped_ticks();
        unsigned ticks=0;
        retry(seconds);
        if(client_.open()){
            receive();
            // A stale authoritative view must not keep applying throttle.
            // Require a fresh snapshot and a neutral control sample before rearming.
            if(connected()&&snapshot_age_>=0.25&&!stalled_){stalled_=true;neutral_required_=true;++control_stalls_;}
            if(connected()&&!client_.resyncing()&&since_input_>=0.05){
                if(!stalled_&&neutral_required_&&std::abs(input.throttle)<0.001&&std::abs(input.steer)<0.001)neutral_required_=false;
                if(snapshot_age_<=0.9&&!client_.input(stalled_||neutral_required_?DriverInput{0,0,true}:input))lost();
                since_input_=0;
            }
            if(server_){
                const auto n=clock_.advance(elapsed);
                for(unsigned i=0;i<n;++i){
                    if(!server_->tick()){disconnect();break;}
                    ++ticks;
                }
            }
            if(client_.open())receive();
            if(client_.open()&&((!connected()&&connecting_time_>5)||(connected()&&snapshot_age_>5)))lost();
        }
        const auto gap=client_.replica()?client_.replica()->interval_ticks():0;
        const double interval=gap?double(gap)/120:0.05;
        const double alpha=presentation_.alpha();
        auto& scene=scene_storage_;
        visual_lead_ms_=0;
        if(client_.replica())client_.replica()->scene_into(scene,alpha,net::PresentationClock::max_gap);
        else render::clear_scene(scene);
        Vec3 lead{};
        if(connected()&&!hosting_&&!stalled_&&!client_.resyncing()&&snapshot_age_<0.15&&client_.replica()){
            // Half RTT is only an estimate. Limit the visual lookahead and
            // never move the authoritative replica or send predicted poses.
            const double horizon=std::clamp(snapshot_age_-interval+telemetry().rtt().value_or(0)/2000,0.0,0.05);
            lead=client_.replica()->motion_lead(player(),cab_,horizon);
            if(norm(lead)>0)visual_lead_ms_=horizon*1000;
        }
        for(const auto& i:scene.instances)if(i.key.player==player()&&i.key.kind==render::Kind::part&&i.key.id==cab_){
            const auto target=i.shape.center+Vec3{0,0.3,0}+lead;
            if(!camera_initialized_||norm(target-camera.target)>5){camera.target=target;camera_initialized_=true;}
            else if(connected())camera.target=camera.target+(target-camera.target)*(1-std::exp(-std::min(seconds,0.1)*25));
            break;
        }
        // Unowned rope/spring endpoints cannot be translated safely.
        // In that case compensate the chase camera only.
        if(scene.ropes.empty()&&scene.springs.empty()&&scene.actuator_rods.empty()&&norm(lead)>0)
            for(auto& i:scene.instances)if(i.key.player==player())i.shape.center=i.shape.center+lead;
        // Optional caller-owned storage is transferred into this owned frame.
        // Existing callers without a reuse buffer retain value semantics.
        auto batches=reuse?std::move(*reuse):render::Batches{};
        render::scene_batches_into(batches,scene,spring_style,detailed_models);
        if(roster()&&roster()->competition==net::Competition::capture){
            for(unsigned zone=0;zone<net::capture_x.size();++zone){
            const auto mask=roster()->capture.zone(zone);
            const Vec3 tint=mask==1?Vec3{0.25,0.55,1}:mask==2?Vec3{1,0.35,0.25}:mask==3?Vec3{1,0.8,0.2}:Vec3{0.5,0.8,0.5};
            constexpr unsigned segments=32;
            for(unsigned k=0;k<segments;++k){
                const double a=6.283185307179586*double(k)/segments,b=6.283185307179586*double(k+1)/segments;
                Vec3 from{net::capture_x[zone]+net::capture_radius*std::cos(a),0,net::capture_radius*std::sin(a)},to{net::capture_x[zone]+net::capture_radius*std::cos(b),0,net::capture_radius*std::sin(b)};
                from.y=ground_.sample(from).height+0.07;to.y=ground_.sample(to).height+0.07;
                render::append_link(batches,from,to,0.08,tint);
            }
            }
        }
        if(roster()&&net::is_race(roster()->competition)){
            const auto mode=roster()->competition;
            unsigned progress=0;
            for(const auto& member:roster()->members)if(member.id==player())progress=member.checkpoints;
            for(unsigned k=0;k<net::gate_count(mode);++k){
                const auto gate=net::race_gate(mode,k);
                const Vec3 point{gate.x,ground_.sample({gate.x,0,gate.z}).height+0.07,gate.z};
                const Vec3 tint=k<progress?Vec3{0.35,0.4,0.4}:k==progress?Vec3{0.25,0.85,0.35}:Vec3{0.8,0.65,0.25};
                render::append_link(batches,point+Vec3{-gate.half_width,0,0},point+Vec3{gate.half_width,0,0},0.08,tint);
            }
        }
        if(roster()&&roster()->competition==net::Competition::service_duel){
            for(unsigned team=1;team<=2;++team){
                const auto station=net::service_station(team);const Vec3 point{station.x,ground_.sample(station).height+0.07,station.z};
                const std::array<Vec3,4> corners{point+Vec3{-4,0,-4},point+Vec3{4,0,-4},point+Vec3{4,0,4},point+Vec3{-4,0,4}};
                for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.06,{0.25,0.85,0.35});
            }
        }
        if(client_.open()&&cargo()&&cargo()->result==maps::Result::running&&client_.greeting()&&cargo()->completed<cargo()->total){
            const auto& goal=client_.greeting()->map.goals[cargo()->completed];
            const Vec3 point{goal.center.x,ground_.sample(goal.center).height+0.07,goal.center.z};
            const double radius=goal.radius;
            const std::array<Vec3,4> corners{point+Vec3{-radius,0,-radius},point+Vec3{radius,0,-radius},point+Vec3{radius,0,radius},point+Vec3{-radius,0,radius}};
            for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.04,{0.25,0.85,0.35});
        }
        Frame frame{ticks,static_cast<unsigned>(std::min<std::uint64_t>(clock_.dropped_ticks()-before,UINT32_MAX)),alpha,std::move(batches)};
        // Capture the same presented scene, not a second simulation or stale replica.
        if(record_scene&&replay_ready()&&!scene.instances.empty()){
            frame.replay_scene=scene;
            audio_rolling(frame.audio);
        }
        return frame;
    }
};
}
