#pragma once
#include "net_roster.h"
#include "net_service.h"
#include "net_equipment.h"
#include "net_visual.h"
#include "arena_scene.h"
#include "coop_cargo.h"
namespace cv::net {
class Host {
    Arena arena_;
    std::uint64_t epoch_,tick_{};
    struct Peer {
        std::uint64_t sequence{},last_tick{},source_tick{},drive_tick{},equipment_window{},equipment_tick{};
        DriverInput input;bool has_drive=false;
        unsigned equipment_count{},equipment_this_tick{},team{};
        ServiceAccount service{};
        std::uint32_t activations{},hits{},damage_events{};
        SoundEvents sound{};
        struct Equipment {BodyId cargo{};double position{};bool movable{},moving{};};
        std::map<PartId,Equipment> sound_equipment;
    };
    std::map<PlayerId,Peer> peers_;
    static void add_sound(std::uint32_t& dst,std::size_t amount){dst+=static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX-dst,amount));}
    static void sample_equipment(Peer& peer,const Vehicle& v){
        std::map<PartId,Peer::Equipment> current;
        for(auto id:v.winch_ids())if(auto w=v.winch_state(id))current.emplace(id,Peer::Equipment{w->cargo,w->length,w->attached,false});
        for(auto id:v.gripper_ids())if(auto g=v.grip_state(id))current.emplace(id,Peer::Equipment{g->cargo,0,false,false});
        for(const auto& a:v.mechanism_states())current.emplace(a.part,Peer::Equipment{0,a.position,true,false});
        if(current.size()>128){peer.sound_equipment.clear();return;}
        for(auto& [id,e]:current){
            auto old=peer.sound_equipment.find(id);if(old==peer.sound_equipment.end())continue;
            if(e.cargo!=old->second.cargo)add_sound(peer.sound.coupling,1);
            e.moving=e.movable&&old->second.movable&&std::abs(e.position-old->second.position)>(old->second.moving?0.001:0.004);
            if(e.moving&&!old->second.moving)add_sound(peer.sound.mechanism,1);
        }
        peer.sound_equipment=std::move(current);
    }
    Competition competition_=Competition::none;
    bool active_=true;
    std::uint64_t round_tick_{};
public:
    explicit Host(Arena arena,std::uint64_t epoch):arena_(std::move(arena)),epoch_(epoch){}
    const Arena& arena()const{return arena_;}
    std::string sandbox_command(PlayerId player,std::string_view action,std::string_view payload,PlayerId operator_id=0,bool dedicated=false){
        if(action=="lan_sandbox_spawn"){
            const auto scene=render::capture(arena_);
            const auto kind=payload.substr(0,payload.find(':'));
            const bool bridge=kind=="bridge_short"||kind=="bridge_long";
            if(scene.instances.size()>=2036||(bridge&&scene.ropes.size()>242))return "Sandbox object limit reached";
        }
        return arena_.sandbox_command(player,action,payload,operator_id,dedicated);
    }
    std::string sandbox_cleanup(std::string_view action){return arena_.sandbox_cleanup(action);}
#ifdef CV_NETWORK_TEST_HOOKS
    bool test_place(PlayerId id,Vec3 center,Vec3 velocity={}){return arena_.test_place(id,center,velocity);}
#endif
    std::uint64_t tick()const{return tick_;}
    bool join(PlayerId peer,const frame::Design& d,Vec3 spawn,bool reverse_heading=false){
        if(!epoch_||peers_.contains(peer)||!arena_.spawn(peer,d,spawn,reverse_heading))return false;
        Peer state{};if(competition_==Competition::service_duel)state.service.credits=100;
        sample_equipment(state,*arena_.vehicle(peer));peers_.emplace(peer,std::move(state));return true;
    }
    void set_competition(Competition mode){competition_=mode;active_=mode==Competition::none;}
    void active(bool enabled){active_=enabled;if(enabled)round_tick_=tick_+1;}
    bool reset_world(Arena fresh){
        if(fresh.vehicles().size()!=peers_.size())return false;
        for(const auto& [id,p]:peers_)if(!fresh.vehicle(id)||!fresh.set_team(id,p.team))return false;
        arena_=std::move(fresh);active_=false;round_tick_=tick_+1;
        for(auto& [id,p]:peers_){(void)id;const auto sequence=p.sequence;const auto team=p.team;p=Peer{};p.sequence=sequence;p.team=team;
            if(competition_==Competition::service_duel)p.service.credits=100;
            sample_equipment(p,*arena_.vehicle(id));
        }
        return true;
    }
    static constexpr std::uint64_t drive_view_limit=36;
    bool stop_peer(PlayerId peer,bool reset_sequence=false){
        auto it=peers_.find(peer);if(it==peers_.end())return false;
        it->second.has_drive=false;it->second.input={0,0,true};if(reset_sequence){it->second.sequence=0;it->second.source_tick=0;it->second.drive_tick=0;}return true;
    }
    bool team(PlayerId peer,unsigned team){if(!arena_.set_team(peer,team))return false;peers_.at(peer).team=team;return true;}
    std::vector<SoundEvents> sounds()const{
        std::vector<SoundEvents> out;out.reserve(peers_.size());
        for(const auto& [id,p]:peers_){auto s=p.sound;s.id=id;out.push_back(s);}return out;
    }
    std::optional<MatchMember> member(PlayerId peer)const{
        auto it=peers_.find(peer);const auto* v=arena_.vehicle(peer);if(it==peers_.end()||!v)return std::nullopt;
        const auto& p=it->second;return MatchMember{peer,p.team,p.service.credits,p.service.repairs,v->cab_operational(),p.activations,p.hits,p.damage_events};
    }
    bool leave(PlayerId peer){if(!peers_.contains(peer)||!arena_.remove(peer))return false;peers_.erase(peer);return true;}
    bool receive(PlayerId peer,std::span<const std::uint8_t> data){
        auto it=peers_.find(peer);if(it==peers_.end())return false;
        auto i=decode_input(data);if(!i||i->epoch!=epoch_||i->sequence<=it->second.sequence||i->tick>tick_||tick_-i->tick>120)return false;
        // Sequence belongs to the currently bound connection; resume resets it on the server.
        auto& p=it->second;
        if(i->tick<p.source_tick)return false;
        p.sequence=i->sequence;p.source_tick=i->tick;p.drive_tick=i->tick;p.last_tick=tick_;p.input=i->drive;
        p.has_drive=active_&&i->tick>=round_tick_&&tick_-i->tick<=drive_view_limit;
        return true;
    }
    // An engaged optional restricts new manual attachments to the current
    // contract body. Zero means attachment forbidden; nullopt is free play.
    std::optional<Receipt> receive_equipment(PlayerId peer,std::span<const std::uint8_t> data,
        std::optional<BodyId> pickup_target={},std::uint64_t pickup_since=0){
        auto it=peers_.find(peer);auto c=decode_equipment(data);
        if(it==peers_.end()||!c||c->epoch!=epoch_||c->sequence<=it->second.sequence||c->tick>tick_||tick_-c->tick>120)return std::nullopt;
        // A command that is well-formed but impossible consumes its
        // sequence and receives a negative receipt without disconnect.
        auto& p=it->second;
        if(c->tick<p.source_tick)return std::nullopt;
        p.sequence=c->sequence;p.source_tick=c->tick;
        if(tick_-p.equipment_window>=120){p.equipment_window=tick_;p.equipment_count=0;}
        if(p.equipment_tick!=tick_){p.equipment_tick=tick_;p.equipment_this_tick=0;}
        if(p.equipment_count>=30||p.equipment_this_tick>=4)return Receipt{epoch_,c->sequence,false};
        ++p.equipment_count;++p.equipment_this_tick;
        bool ok=false;
        if(!active_||c->tick<round_tick_||tick_-c->tick>drive_view_limit)return Receipt{epoch_,c->sequence,false};
        using A=EquipmentAction;
        const bool pickup=c->action==A::attach||c->action==A::grip_close;
        if(pickup&&pickup_target&&(!*pickup_target||c->tick<pickup_since))return Receipt{epoch_,c->sequence,false};
        switch(c->action){
            case A::attach:ok=arena_.winch_attach(peer,c->part,pickup_target.value_or(0));break;
            case A::release:ok=arena_.winch_release(peer,c->part);break;
            case A::reel_in:case A::reel_out:case A::reel_stop:{
                auto state=arena_.vehicle(peer)->winch_state(c->part);
                if(state&&state->attached){
                    const double target=c->action==A::reel_stop?state->length:state->target+(c->action==A::reel_in?-1:1);
                    ok=arena_.winch_target(peer,c->part,std::clamp(target,0.6,8.0));
                }break;
            }
            case A::grip_close:ok=arena_.grip_close(peer,c->part,pickup_target.value_or(0));break;
            case A::grip_open:ok=arena_.grip_open(peer,c->part);break;
            case A::mechanism_min:case A::mechanism_mid:case A::mechanism_max:
                ok=arena_.mechanism_fraction(peer,c->part,c->action==A::mechanism_min?0:c->action==A::mechanism_mid?0.5:1);break;
            case A::mechanism_hold:ok=arena_.mechanism_hold(peer,c->part);break;
            case A::shift_up:case A::shift_down:ok=arena_.shift(peer,c->action==A::shift_up?1:-1);break;
            case A::pulse_fire:ok=competition_!=Competition::none&&!is_race(competition_)&&arena_.fire_group(peer,c->part);break;
            case A::pulse_reload:ok=competition_!=Competition::none&&!is_race(competition_)&&arena_.reload_group(peer,c->part);break;
            case A::service:ok=competition_==Competition::service_duel&&p.service.repair(arena_,peer,p.team);break;
        }
        return Receipt{epoch_,c->sequence,ok};
    }
    std::optional<Bytes> modules(PlayerId peer)const{
        const auto* v=arena_.vehicle(peer);if(!v||!peers_.contains(peer))return std::nullopt;
        Modules m{epoch_,tick_,{}};
        for(auto id:v->winch_ids())if(auto w=v->winch_state(id))
            m.entries.push_back({id,ModuleKind::winch,static_cast<std::uint8_t>(w->attached),w->cargo,w->length,w->target});
        for(auto id:v->gripper_ids())if(auto g=v->grip_state(id))
            m.entries.push_back({id,ModuleKind::gripper,static_cast<std::uint8_t>((g->attached?1:0)|(g->queued?2:0)),g->cargo,0,0});
        for(const auto& a:v->mechanism_states())
            m.entries.push_back({a.part,a.kind==JointKind::hinge?ModuleKind::servo:ModuleKind::piston,static_cast<std::uint8_t>(a.automatic?2:0),0,a.position,a.target});
        return encode(m);
    }
    std::optional<DriverInput> effective_drive(PlayerId peer)const{
        auto it=peers_.find(peer);if(it==peers_.end())return std::nullopt;
        const auto& p=it->second;
        return active_&&p.has_drive&&tick_-p.last_tick<=30&&tick_-p.drive_tick<=drive_view_limit?p.input:DriverInput{0,0,true};
    }
    std::optional<ArenaReport> step(){
        std::map<PlayerId,DriverInput> inputs;
        for(const auto& [id,p]:peers_)inputs[id]=active_&&p.has_drive&&tick_-p.last_tick<=30&&tick_-p.drive_tick<=drive_view_limit?p.input:DriverInput{0,0,true};
        auto r=arena_.step(inputs);if(!r)return std::nullopt;
        r->tick=++tick_;
        for(const auto& [id,report]:r->vehicles){
            auto& p=peers_.at(id);
            if(active_){add_sound(p.sound.pulse,report.pulse_activations);add_sound(p.sound.impact,report.damage_events);}
            if(tick_%6==0&&active_)if(const auto* v=arena_.vehicle(id))sample_equipment(p,*v);
        }
        if(active_&&competition_!=Competition::none){
            const auto add=[](std::uint32_t& dst,std::size_t amount){dst+=static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX-dst,amount));};
            for(const auto& [id,report]:r->vehicles){auto& p=peers_.at(id);add(p.activations,report.pulse_activations);add(p.hits,report.pulse_hits);add(p.damage_events,report.damage_events);}
        }
        return r;
    }
    std::optional<Bytes> snapshot(bool detailed=false)const{
        Snapshot s{epoch_,tick_,render::capture(arena_)};
        return detailed?encode_visual_snapshot(std::move(s)):encode(s);
    }
};

} // namespace cv::net
