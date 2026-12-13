#include "net_protocol.h"
#include "snapshot_delta.h"
#include "match_history.h"
#include "play_session.h"
#include "engineering_presets.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
namespace n=cv::net;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design d;d.blocks=demo->vehicle().design();
    auto arena=Arena::create();check(bool(arena),"arena");n::Host h(std::move(*arena),55);
    check(h.join(1,d,{-5,1,0})&&h.join(2,d,{5,1,0}),"two peers");
    auto s=h.snapshot();n::Replica replica(55);check(s&&replica.receive(*s),"initial snapshot");
    check(replica.current()->scene.instances.size()==34,"two vehicles without duplicate shapes");
    // Authoritative LAN metadata shares the replay codec but not its envelope.
    auto visual_wire=h.snapshot(true);
    check(visual_wire&&((*visual_wire)[4]==static_cast<unsigned>(n::Kind::snapshot_visual)||(*visual_wire)[4]==static_cast<unsigned>(n::Kind::snapshot_visual_state)),"versioned visual snapshot");
    auto visual=n::decode_visual_snapshot(*visual_wire);
    check(visual&&visual->scene.instances.size()==34,"visual snapshot decode");
    for(const auto& i:visual->scene.instances)if(i.key.kind==cv::render::Kind::part||i.key.kind==cv::render::Kind::wheel)
        check(!i.visual_id.empty()&&cv::domain::find_spec(i.visual_id)&&i.visual_health==1,"authoritative model metadata");
    auto visual_next=*visual;visual_next.tick+=6;
    auto& changed_visual=visual_next.scene.instances.front();
    const auto previous_axes=changed_visual.visual_axes;
    const auto rotation=rotation_delta({0,1,0},0.6);
    for(auto& axis:changed_visual.visual_axes)axis=rotate(rotation,axis);
    changed_visual.visual_health=0.5;
    auto visual_next_wire=n::encode_visual_snapshot(visual_next);
    check(visual_next_wire.has_value(),"visual next snapshot");
    n::Replica visual_replica(55);
    check(visual_replica.receive(*visual_wire)&&visual_replica.receive(*visual_next_wire),"replica visual frames");
    auto visual_middle=visual_replica.scene(0.5);
    {
        cv::render::Scene scratch;
        scratch.instances.reserve(256);
        const auto capacity=scratch.instances.capacity();
        scratch.actuator_rods.push_back({{0,0,0},{1,0,0}});
        visual_replica.scene_into(scratch,0.5);
        check(scratch.instances.capacity()==capacity&&scratch.instances.size()==visual_middle.instances.size()&&scratch.actuator_rods.size()==visual_middle.actuator_rods.size(),"replica reusable snapshot");
        check(cv::net::encode(cv::net::Snapshot{1,1,scratch})==cv::net::encode(cv::net::Snapshot{1,1,visual_middle}),"replica reuse wire parity");
        cv::net::Replica empty(1);empty.scene_into(scratch);
        check(scratch.instances.empty()&&scratch.ropes.empty()&&scratch.springs.empty()&&scratch.actuator_rods.empty()&&scratch.instances.capacity()==capacity,"empty replica clears stale snapshot");
    }
    check(norm(visual_middle.instances.front().visual_axes[0]-rotate(rotation_delta({0,1,0},0.3),previous_axes[0]))<1e-5&&
          visual_middle.instances.front().visual_health==0.5,"visual orientation interpolates, health newest");
    // Visual mounts follow exactly the same owner/shape/position decision
    // as their rigid hub, including newest topology and legacy frames.
    {
        check(!visual->scene.wheel_mounts.empty(),"LAN mount fixture");
        auto changed=*visual;changed.tick+=6;
        const auto key=changed.scene.wheel_mounts.front().key;
        const Vec3 delta{0.25,0.1,0.4};
        for(auto& i:changed.scene.instances)if(i.key==key){i.shape.center=i.shape.center+delta;i.owner+=1000;}
        auto& m=changed.scene.wheel_mounts.front();m.hub=m.hub+delta;m.mount=m.mount+delta;m.attachment=m.attachment+delta;
        const auto bytes=n::encode_visual_snapshot(changed);
        n::Replica split_replica(55);
        check(bytes&&split_replica.receive(*visual_wire)&&split_replica.receive(*bytes),"LAN changed owner frames");
        const auto mid=split_replica.scene(0.5);
        check(n::valid_wheel_mounts(mid)&&norm(mid.wheel_mounts.front().hub-m.hub)<1e-5,"LAN owner change snaps newest hub and bracket");
        auto legacy=*visual;legacy.scene.wheel_mounts.clear();
        const auto base_wire=n::encode_visual_snapshot(legacy);
        for(auto& i:changed.scene.instances)if(i.key==key)i.owner-=1000;
        const auto detail_wire=n::encode_visual_snapshot(changed);
        n::Replica gap(55);
        check(base_wire&&detail_wire&&gap.receive(*base_wire)&&gap.receive(*detail_wire),"LAN legacy then detailed");
        const auto gap_mid=gap.scene(0.5);
        check(n::valid_wheel_mounts(gap_mid)&&norm(gap_mid.wheel_mounts.front().hub-m.hub+delta*0.5)<1e-5,"LAN metadata gap preserves attachment");
        check(n::valid_wheel_mounts(gap.scene(0))&&n::valid_wheel_mounts(gap.scene(1)),"LAN endpoints valid");
    }
    n::Baseline visual_base{visual->tick,n::snapshot_digest(*visual_wire),*visual_wire};
    auto visual_delta=n::make_delta(visual_base,*visual_next_wire);
    check(visual_delta&&n::apply_delta(&visual_base,*visual_delta).bytes==*visual_next_wire,"visual delta exact reconstruction");
    auto malformed_visual=*visual_wire;malformed_visual.pop_back();
    check(!n::decode_visual_snapshot(malformed_visual),"truncated visual snapshot");
    auto bad_visual=visual_next;bad_visual.scene.instances.front().visual_id="invalid_model";
    check(!n::encode_visual_snapshot(bad_visual),"reject unknown visual model");
    // Explicit electrical state fixture, two packets with equal size
    // and different charge/contact/light state for delta and replica.
    n::Snapshot electrical{55,10,{}};
    for(const auto* id:{"battery","switch","lamp"}){
        auto& i=electrical.scene.instances.emplace_back();
        i.key={cv::render::Kind::part,static_cast<unsigned>(electrical.scene.instances.size()),0,1};
        i.owner=1;i.shape.half={0.5,0.5,0.5};i.visual_id=id;i.electrical_level=1;
    }
    electrical.scene.instances.front().electrical_level=0.37;
    const auto state_wire=n::encode_visual_snapshot(electrical);
    check(state_wire&&(*state_wire)[4]==static_cast<unsigned>(n::Kind::snapshot_visual_state),"electrical envelope");
    auto state_decoded=n::decode_visual_snapshot(*state_wire);
    check(state_decoded&&std::abs(state_decoded->scene.instances[0].electrical_level-0.37)<=0.5/254&&state_decoded->scene.instances[1].electrical_level==1,"quantized charge and exact switch");
    auto state_next=electrical;state_next.tick+=6;
    state_next.scene.instances[1].electrical_level=0;state_next.scene.instances[2].electrical_level=0;
    auto state_next_wire=n::encode_visual_snapshot(state_next);check(state_next_wire.has_value(),"next electrical state");
    n::Replica electrical_replica(55);
    check(electrical_replica.receive(*state_wire)&&electrical_replica.receive(*state_next_wire)&&electrical_replica.scene(0.5).instances[1].electrical_level==0,"latest switch state, no blended contact");
    n::Baseline state_base{electrical.tick,n::snapshot_digest(*state_wire),*state_wire};
    auto state_delta=n::make_delta(state_base,*state_next_wire);
    check(state_delta&&n::apply_delta(&state_base,*state_delta).bytes==*state_next_wire,"electrical delta");
    auto unknown=electrical;for(auto& i:unknown.scene.instances)i.electrical_level=-1;
    auto old_wire=n::encode_visual_snapshot(unknown);
    check(old_wire&&(*old_wire)[4]==static_cast<unsigned>(n::Kind::snapshot_visual),"old visual format unchanged");
    auto old_state=n::decode_visual_snapshot(*old_wire);
    check(old_state&&old_state->scene.instances.front().electrical_level==-1,"unknown old state");
    auto bad_state=electrical;bad_state.scene.instances[1].electrical_level=0.5;
    check(!n::encode_visual_snapshot(bad_state),"reject fractional switch");
    bad_state=electrical;bad_state.scene.instances.front().visual_id="block";
    check(!n::encode_visual_snapshot(bad_state),"reject electrical state on unrelated part");
    auto bytes=n::encode_visual(electrical.scene,true);
    check(bytes.has_value(),"electrical extension");
    auto truncated_state=*state_wire;truncated_state.pop_back();
    check(!n::decode_visual_snapshot(truncated_state),"reject truncated state");
    auto rotating=electrical;
    rotating.scene.instances.resize(1);
    auto& rotary=rotating.scene.instances.front();
    rotary.visual_id="turret";rotary.electrical_level=-1;rotary.motion_level=0.98;
    auto first_rotation=n::encode_visual_snapshot(rotating);
    rotating.tick+=6;rotary.motion_level=0.02;
    auto second_rotation=n::encode_visual_snapshot(rotating);
    n::Replica rotating_replica(55);
    check(first_rotation&&second_rotation&&rotating_replica.receive(*first_rotation)&&rotating_replica.receive(*second_rotation),"replica rotation state");
    const auto halfway=rotating_replica.scene(0.5).instances.front();
    check(halfway.electrical_level==-1&&std::abs(cv::render::model_angle(halfway.motion_level))>3.0,"angle interpolates across wrap");
    n::Snapshot large_visual{55,1,{}};
    for(unsigned id=1;id<=2048;++id)large_visual.scene.instances.push_back({
        {cv::render::Kind::part,id,0,1},1,{{double(id%32),2,double(id/32)},{0.5,0.5,0.5}},{0.5,0.5,0.5},"block"});
    const auto fallback=n::encode_visual_snapshot(large_visual);
    check(fallback&&(*fallback)[4]==static_cast<unsigned>(n::Kind::snapshot)&&n::decode_visual_snapshot(*fallback).has_value(),"large visual publication bounded fallback");
    auto packet=n::encode(n::Input{55,1,0,{0.8,0.2,false}});
    check(packet&&h.receive(1,*packet)&&!h.receive(1,*packet)&&!h.receive(3,*packet),"command and replay");
    auto bad=*packet;bad.push_back(0);check(!h.receive(2,bad),"oversized input");
    bad=*packet;bad.back()=2;check(!h.receive(2,bad),"bad boolean");
    check(!n::encode(n::Input{55,1,0,{2,0,false}}),"range");
    auto future=n::encode(n::Input{55,2,1,{1,0,false}});check(future&&!h.receive(1,*future),"future rejected");
    for(int i=0;i<240;++i){
        if(i%20==0){auto cmd=n::encode(n::Input{55,std::uint64_t(i+2),h.tick(),{0.6,0,false}});check(cmd&&h.receive(1,*cmd),"fresh input");}
        check(h.step().has_value(),"host tick");
    }
    check(!h.receive(2,*packet),"stale input");
    // Sequence-valid retransmissions of stale views must never keep throttle
    // applied; a fresh snapshot is required to regain authoritative control.
    const auto now=h.tick();
    auto old_drive=n::encode(n::Input{55,1,now-37,{1,0,false}});
    check(old_drive&&h.receive(2,*old_drive)&&h.effective_drive(2)->brake,"stale view accepted only as neutral brake");
    auto fresh_drive=n::encode(n::Input{55,2,now,{0.8,0.2,false}});
    check(fresh_drive&&h.receive(2,*fresh_drive)&&!h.effective_drive(2)->brake,"fresh view rearms");
    auto backwards=n::encode(n::Input{55,3,now-1,{1,0,false}});
    check(backwards&&!h.receive(2,*backwards),"new sequence cannot rewind source tick");
    for(unsigned i=0;i<37;++i){check(h.step().has_value(),"drive watchdog tick");}
    check(h.effective_drive(2)->brake,"watchdog expires received command");
    auto stale_again=n::encode(n::Input{55,3,now,{1,0,false}});
    check(stale_again&&h.receive(2,*stale_again)&&h.effective_drive(2)->brake,"repeated stale view cannot extend drive");
    auto stale_equipment=n::encode(n::EquipmentCommand{55,4,now,n::EquipmentAction::shift_up,0});
    check(stale_equipment&&!h.receive_equipment(2,*stale_equipment)->accepted,"stale equipment refused without disconnect");
    auto next=h.snapshot();check(next&&!replica.receive(*next,false,h.tick()+1)&&replica.receive(*next,false,h.tick())&&!replica.receive(*s),"ordered snapshots and bundle tick");
    check(replica.scene(0.5).instances.size()==34,"interpolation");
    auto truncated=*next;truncated.pop_back();check(!n::decode_snapshot(truncated),"truncated snapshot");
    auto wrong=*next;wrong[5]=56;check(!replica.receive(wrong),"wrong epoch");
    check(h.leave(2)&&h.step().has_value(),"disconnect");
    auto removed=h.snapshot();check(removed&&replica.receive(*removed)&&replica.scene().instances.size()==17,"removed replica");
    auto tow=cv::engineering::preset("tow");check(bool(tow),"tow blueprint");
    cv::maps::Definition cargo;
    cargo.objects={{{1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}},false}};
    auto shared=Arena::create(cargo);check(bool(shared),"cargo world");
    n::Host authority(std::move(*shared),91);
    check(authority.join(1,*tow,{0,1,0})&&authority.join(2,*tow,{15,1,0}),"two tow peers");
    const auto part=*authority.arena().vehicle(1)->first_winch();
    auto request=n::encode(n::EquipmentCommand{91,1,0,n::EquipmentAction::attach,part});
    check(request&&n::decode_equipment(*request).has_value(),"equipment codec");
    auto denied=authority.receive_equipment(2,*request);
    check(denied&&!denied->accepted&&!authority.arena().vehicle(1)->cargo_attached(1000),"remote peer cannot use other winch");
    auto accepted=authority.receive_equipment(1,*request);
    check(accepted&&accepted->accepted&&authority.arena().vehicle(1)->cargo_attached(1000)&&!authority.receive_equipment(1,*request),"bound command and replay");
    check(authority.sounds().size()==2&&authority.sounds()[0].id==1&&authority.sounds()[0].coupling==0,"sound baseline is not a command receipt");
    auto state=authority.modules(1);auto decoded=state?n::decode_modules(*state):std::nullopt;
    check(decoded&&decoded->entries.size()==1&&decoded->entries.front().cargo==1000,"own module state");
    auto release=n::encode(n::EquipmentCommand{91,2,0,n::EquipmentAction::release,part});
    check(release&&authority.receive_equipment(1,*release)->accepted&&authority.arena().vehicle(1)->cargo_free(1000),"release");
    check(!n::encode(n::EquipmentCommand{91,3,0,n::EquipmentAction::shift_up,part}),"shift part guard");
    // Requests share sequence validation and rate limits with the same
    // connection. An ordinary drive update must not reset the budget.
    auto c3=n::encode(n::EquipmentCommand{91,3,0,n::EquipmentAction::attach,part});
    auto c4=n::encode(n::EquipmentCommand{91,4,0,n::EquipmentAction::release,part});
    check(c3&&c4&&authority.receive_equipment(1,*c3)->accepted&&authority.receive_equipment(1,*c4)->accepted,"four requests");
    auto drive=n::encode(n::Input{91,5,0,{0,0,true}});check(drive&&authority.receive(1,*drive),"drive shares sequence");
    auto limited=n::encode(n::EquipmentCommand{91,6,0,n::EquipmentAction::attach,part});
    check(limited&&!authority.receive_equipment(1,*limited)->accepted&&!authority.arena().vehicle(1)->cargo_attached(1000),"per-tick rate limit");
    check(authority.step().has_value(),"next tick");
    auto next_attach=n::encode(n::EquipmentCommand{91,7,1,n::EquipmentAction::attach,part});
    check(next_attach&&authority.receive_equipment(1,*next_attach)->accepted,"next tick allowance");
    // Independent physical fixture: one attachment and one release sampled
    // by the authoritative host; the other player's counter stays silent.
    auto audio_world=Arena::create(cargo);check(bool(audio_world),"audio cargo world");
    n::Host audio_host(std::move(*audio_world),92);
    check(audio_host.join(1,*tow,{0,1,0})&&audio_host.join(2,*tow,{15,1,0}),"audio peers");
    auto sound_attach=n::encode(n::EquipmentCommand{92,1,0,n::EquipmentAction::attach,part});
    check(sound_attach&&audio_host.receive_equipment(1,*sound_attach)->accepted,"audio attach");
    for(int i=0;i<6;++i)check(audio_host.step().has_value(),"audio sample tick");
    check(audio_host.sounds()[0].coupling==1&&audio_host.sounds()[1].coupling==0,"authoritative coupling sampled");
    auto sound_release=n::encode(n::EquipmentCommand{92,2,audio_host.tick(),n::EquipmentAction::release,part});
    check(sound_release&&audio_host.receive_equipment(1,*sound_release)->accepted,"audio release");
    for(int i=0;i<6;++i)check(audio_host.step().has_value(),"audio release tick");
    check(audio_host.sounds()[0].coupling==2&&audio_host.sounds()[1].coupling==0,"authoritative release sampled once");
    // Restriction is enforced after normal sequence/rate checks; a denied
    // request cannot be replayed as a new attachment.
    auto guarded_world=Arena::create(cargo);check(bool(guarded_world),"restricted cargo world");
    n::Host guarded(std::move(*guarded_world),93);
    check(guarded.join(1,*tow,{0,1,0}),"restricted tow");
    auto g1=n::encode(n::EquipmentCommand{93,1,0,n::EquipmentAction::attach,part});
    auto g2=n::encode(n::EquipmentCommand{93,2,0,n::EquipmentAction::attach,part});
    auto g3=n::encode(n::EquipmentCommand{93,3,0,n::EquipmentAction::attach,part});
    auto g4=n::encode(n::EquipmentCommand{93,4,0,n::EquipmentAction::attach,part});
    check(g1&&g2&&g3&&g4,"restricted requests");
    check(!guarded.receive_equipment(1,*g1,BodyId{0})->accepted&&!guarded.receive_equipment(1,*g1),"release/terminal denies new pickup and replay");
    check(!guarded.receive_equipment(1,*g2,BodyId{9999})->accepted,"missing target never falls back to nearby crate");
    check(!guarded.receive_equipment(1,*g3,BodyId{1000},1)->accepted,"previous-stage tick refused");
    check(guarded.receive_equipment(1,*g4,BodyId{1000})->accepted&&guarded.arena().vehicle(1)->cargo_attached(1000),"explicit objective target attached");
    // The role rule is tied only to the canonical relay route.
    const auto relay_map=n::cooperative_relay_map();
    auto relay=n::CoopCargo::create(relay_map);
    check(relay&&relay->relay()&&relay->total()==6&&relay->pickup_target(1)==1000,"relay admission");
    auto altered_relay=relay_map;altered_relay.time_limit=601;
    const auto altered_contract=n::CoopCargo::create(altered_relay);
    check(altered_contract&&!altered_contract->relay(),"edited relay remains ordinary cargo contract");
    n::RelayRoles roles;
    check(roles.allows(0,1)&&!roles.allows(0,0)&&!roles.allows(3,2),"relay initial role");
    roles.complete(0,1);
    check(roles.first==1&&roles.allows(1,1)&&!roles.allows(1,2)&&!roles.allows(2,1),"first carrier locked and release only");
    check(!roles.allows(3,1)&&roles.allows(3,2),"different player at exchange");
    roles.complete(3,1);check(!roles.second,"same carrier cannot claim second leg");
    roles.complete(3,2);
    check(roles.second==2&&roles.allows(4,2)&&!roles.allows(4,1)&&!roles.allows(4,3)&&!roles.allows(5,2),"second carrier locked and final release");
    // Real attachment in the existing authoritative guarded fixture.
    for(unsigned i=0;i<12;++i)relay->step(guarded.arena());
    check(relay->completed()==1&&relay->pickup_target(1)==1000&&!relay->pickup_target(2),"physical pickup commits first role");
    // A cooperative goal follows the actual shared cargo across peers.
    cargo.goals={{1000,{0,1.8,-5},3,3,100,0,cv::maps::CargoCondition::attached},
                 {1000,{0,1.8,-5},3,3,100,0,cv::maps::CargoCondition::released}};
    auto mission=n::CoopCargo::create(cargo);check(bool(mission),"cargo contract");
    auto empty=Arena::create(cargo);check(bool(empty),"empty arena");
    mission->step(*empty);check(mission->elapsed()==0,"empty room pauses mission");
    check(mission->pickup_target()==1000,"active cooperative pickup");
    mission->step(authority.arena());check(mission->completed()==1&&!mission->pickup_target(),"physical attachment advances to release-only objective");
    auto release_next=n::encode(n::EquipmentCommand{91,8,1,n::EquipmentAction::release,part});
    check(release_next&&authority.receive_equipment(1,*release_next)->accepted,"release for second objective");
    mission->step(authority.arena());check(mission->completed()==2&&mission->result()==cv::maps::Result::success&&!mission->pickup_target(),"physical release completes co-op");
    mission->step(authority.arena());check(mission->elapsed()==2,"terminal mission frozen");
    auto progress=n::encode(n::CargoProgress{91,8,2,0,2,2,cv::maps::Result::success});
    check(progress&&n::decode_cargo_progress(*progress)->completed==2,"progress codec");
    progress->push_back(0);check(!n::decode_cargo_progress(*progress),"progress size guard");
    check(!n::encode(n::CargoProgress{91,8,2,0,2,2,cv::maps::Result::running}),"terminal guard");
    cargo.goals.front().body=0;check(!n::CoopCargo::create(cargo),"no ambiguous individual vehicle goals");
    auto roster=n::encode(n::Roster{91,8,4,true,{1,3}});
    check(roster&&n::decode_roster(*roster)->players==std::vector<PlayerId>{1,3},"roster roundtrip");
    check(!n::encode(n::Roster{91,8,1,false,{1,3}}),"room limit guard");
    check(!n::encode(n::Roster{91,8,4,false,{3,1}})&&!n::encode(n::Roster{91,8,4,false,{1,1}}),"ordered unique identities");
    roster->push_back(0);check(!n::decode_roster(*roster),"roster trailing bytes");
    n::Roster audio{91,8,4,true,{1,3}};audio.sounds={{1,2,3,4,5},{3,0,0,0,0}};
    auto audio_wire=n::encode(audio);
    check(audio_wire&&audio_wire->size()==41+8+1+40&&n::decode_roster(*audio_wire)->sounds==audio.sounds,"bounded live sound counters");
    auto next_audio=audio;++next_audio.tick;++next_audio.sounds[1].coupling;
    check(n::advances(audio,next_audio)&&!n::advances(next_audio,audio),"sound counter monotonicity");
    next_audio.sounds[1].id=2;check(!n::encode(next_audio),"sound identity mismatch");
    audio_wire->pop_back();check(!n::decode_roster(*audio_wire),"truncated sound extension");
    auto ping=n::encode_echo(n::Kind::ping,{91,1});
    check(ping&&n::decode_echo(n::Kind::ping,*ping)&&!n::decode_echo(n::Kind::pong,*ping),"echo kind guard");
    check(!n::encode_echo(n::Kind::ping,{91,0})&&!n::encode_echo(n::Kind::snapshot,{91,1}),"echo bounds");
    auto rotation_before=n::decode_snapshot(*s);
    check(rotation_before&&!rotation_before->scene.instances.empty(),"rotation fixture");
    auto rotation_after=*rotation_before;rotation_after.tick+=6;
    auto& changed=rotation_after.scene.instances.front();
    auto& original=rotation_before->scene.instances.front();
    original.shape.axes=cv::render::axes(Quat{});
    changed.shape.axes=cv::render::axes(Quat{0,0,1,0});
    auto rb=n::encode(*rotation_before),ra=n::encode(rotation_after);n::Replica rotation_replica(55);
    check(rb&&ra&&rotation_replica.receive(*rb)&&rotation_replica.receive(*ra)&&rotation_replica.interval_ticks()==6,"rotation snapshots");
    const auto middle=rotation_replica.scene(0.5).instances.front().shape.axes;
    check(std::abs(middle[0].x)<0.001&&std::abs(std::abs(middle[0].z)-1)<0.001&&
          norm(cross(middle[0],middle[1])-middle[2])<0.001,"orthonormal half turn");
    rotation_after.tick+=18;changed.shape.center.x+=1;
    auto discontinuous=n::encode(rotation_after);check(discontinuous&&rotation_replica.receive(*discontinuous),"snapshot gap");
    check(norm(rotation_replica.scene(0).instances.front().shape.center-changed.shape.center)<0.001,"no blending across gap");
    const auto adaptive_mid=rotation_replica.scene(0.5,24).instances.front().shape.center;
    check(std::abs(adaptive_mid.x-(changed.shape.center.x-0.5))<0.001,"adaptive interpolation across 18 ticks");
    auto later=rotation_after;later.tick+=30;later.scene.instances.front().shape.center.x+=1;
    auto later_wire=n::encode(later);check(later_wire&&rotation_replica.receive(*later_wire),"long adaptive gap fixture");
    check(norm(rotation_replica.scene(0,24).instances.front().shape.center-later.scene.instances.front().shape.center)<0.001,"adaptive long gap snaps");
    n::Baseline base{rotation_before->tick,n::snapshot_digest(*rb),*rb};
    auto delta=n::make_delta(base,*ra);
    check(delta&&delta->size()<ra->size(),"sparse delta saves bytes");
    auto shared_digest_delta=n::make_delta(base,*ra,n::snapshot_digest(*ra));
    check(shared_digest_delta==delta,"shared target digest preserves encoding");
    n::PublicationDeltas cache(*ra);
    auto cached=cache.get(base);
    check(cached&&*cached==*delta&&cache.builds()==1&&cache.reuses()==0,"first shared delta");
    auto same_baseline=base;
    check(cache.get(same_baseline)==cached&&cache.builds()==1&&cache.reuses()==1,"identical baseline reuses encoded bytes");
    auto different_baseline=base;different_baseline.tick+=1;
    auto distinct=cache.get(different_baseline);
    check(distinct&&distinct!=cached&&cache.builds()==2&&n::apply_delta(&different_baseline,*distinct).bytes==*ra,"different baseline gets own encoding");
    check(!n::periodic_keyframe_due(119,6)&&n::periodic_keyframe_due(120,6)&&n::periodic_keyframe_due(120,114)&&n::periodic_keyframe_due(126,114)&&!n::periodic_keyframe_due(126,120),"shared periodic keyframe clock");
    auto all_changed=base.bytes;for(auto& byte:all_changed){byte=static_cast<std::uint8_t>(byte^255u);}
    check(!n::make_delta(base,all_changed),"early full fallback");
    n::PublicationDeltas fallback_cache(all_changed);
    check(!fallback_cache.get(base)&&!fallback_cache.get(base)&&fallback_cache.builds()==1&&fallback_cache.reuses()==1,"cache full fallback too");
    auto reconstructed=n::apply_delta(&base,*delta);
    check(reconstructed.status==n::DeltaStatus::applied&&reconstructed.bytes==*ra,"exact delta reconstruction");
    check(n::apply_delta(nullptr,*delta).status==n::DeltaStatus::missing_base,"missing baseline");
    auto broken=*delta;broken.pop_back();
    check(n::apply_delta(&base,broken).status==n::DeltaStatus::invalid,"truncated delta");
    auto another=n::make_delta(base,*discontinuous);
    check(another&&n::apply_delta(&base,*another).bytes==*discontinuous,"independent delta after skipped update");
    auto wrong_base=base;wrong_base.digest^=1;
    check(n::apply_delta(&wrong_base,*delta).status==n::DeltaStatus::missing_base,"wrong baseline");
    auto m=n::encode(n::Modules{55,rotation_after.tick,{}});
    auto rr=n::encode(n::Roster{55,rotation_after.tick,2,false,{1}});
    check(m&&rr,"bundle fixture");
    auto bundle=n::encode_bundle({55,rotation_after.tick,n::StateEncoding::delta,*another,*m,*rr,{}});
    check(bundle&&n::decode_bundle(*bundle)&&n::decode_bundle(*bundle)->world.size()==another->size(),"bundle codec");
    bundle->push_back(0);check(!n::decode_bundle(*bundle),"bundle trailing data");
    auto request_full=n::encode_resync(55,1);
    check(request_full&&n::decode_resync(*request_full)->serial==1&&!n::encode_resync(55,0),"resync codec");
    // Stable cab displacement is bounded and never changes the replica.
    auto motion_before=*rotation_before;
    auto motion_after=motion_before;motion_after.tick+=6;
    auto& moving=motion_after.scene.instances.front();
    moving.key.kind=cv::render::Kind::part;moving.key.player=1;
    motion_before.scene.instances.front().key=moving.key;
    // Isolate the fixture so a changed key cannot collide with another shape.
    motion_before.scene.instances={motion_before.scene.instances.front()};
    const auto moving_copy=moving;motion_after.scene.instances={moving_copy};
    motion_after.scene.instances.front().shape.center.x+=1;
    auto mb=n::encode(motion_before),ma=n::encode(motion_after);n::Replica motion(55);
    check(mb&&ma&&motion.receive(*mb)&&motion.receive(*ma),"motion fixture");
    const auto key=motion_after.scene.instances.front().key;
    check(std::abs(motion.motion_lead(1,key.id,0.01).x-0.2)<0.001,"visual velocity");
    check(std::abs(norm(motion.motion_lead(1,key.id,1))-0.75)<0.001,"bounded lead");
    check(norm(motion.motion_lead(2,key.id,0.05))==0,"other player not predicted");
    check(norm(motion.scene(1).instances.front().shape.center-motion_after.scene.instances.front().shape.center)<0.001,"authoritative replica unchanged");
    motion_after.tick+=24;auto mg=n::encode(motion_after);
    check(mg&&motion.receive(*mg)&&norm(motion.motion_lead(1,key.id,0.05))==0,"no prediction across gaps");
    n::Roster duel_roster{55,120,2,false,{1,2},{2},n::Competition::duel,n::MatchPhase::running,60,{{1,1,0,0,true},{2,2,0,0,true}},1};
    auto race_roster=duel_roster;race_roster.competition=n::Competition::race;race_roster.detached.clear();
    auto& racer=race_roster.members[0];
    n::race_observe(racer,{0,1,22},{0,1,24},1);check(racer.checkpoints==0,"cannot skip race gates");
    n::race_observe(racer,{0,1,-7},{0,1,-9},1);check(racer.checkpoints==0,"reverse crossing rejected");
    n::race_observe(racer,{0,1,-8},{0,1,-8},1);check(racer.checkpoints==0,"stationary gate rejected");
    n::race_observe(racer,{20,1,-9},{20,1,-7},1);check(racer.checkpoints==0,"outside gate rejected");
    n::race_observe(racer,{0,6,-9},{0,6,-7},1);check(racer.checkpoints==0,"above gate rejected");
    n::race_observe(racer,{0,1,-11},{0,1,-5},2);
    n::race_observe(racer,{0,1,-9},{0,1,-7},3);check(racer.checkpoints==1,"swept gate and ordered progress");
    n::race_observe(racer,{0,1,6},{0,1,8},4);n::race_observe(racer,{0,1,22},{0,1,24},5);
    race_roster.elapsed=5;race_roster.phase=n::MatchPhase::first_wins;
    auto race_wire=n::encode(race_roster);check(race_wire&&n::decode_roster(*race_wire)->members[0].finish_tick==5,"authoritative race result codec");
    auto forged=race_roster;forged.phase=n::MatchPhase::second_wins;check(!n::encode(forged),"reject inconsistent winner");
    forged=race_roster;forged.members[0].finish_tick=0;check(!n::encode(forged),"reject incomplete finish");
    forged=race_roster;forged.members[0].finish_tick=4;check(!n::encode(forged),"reject finish before terminal tick");
    forged=race_roster;forged.members[0].alive=false;check(!n::encode(forged),"reject eliminated finisher");
    auto countdown=race_roster;countdown.phase=n::MatchPhase::waiting;countdown.elapsed=0;countdown.members.clear();countdown.ready=countdown.players;countdown.countdown=n::race_countdown_ticks;
    auto countdown_wire=n::encode(countdown);check(countdown_wire&&n::decode_roster(*countdown_wire)->countdown==n::race_countdown_ticks,"race countdown codec");
    auto invalid_countdown=countdown;invalid_countdown.countdown++;check(!n::encode(invalid_countdown),"countdown bound");
    invalid_countdown=countdown;invalid_countdown.ready.pop_back();check(!n::encode(invalid_countdown),"countdown requires all ready");
    invalid_countdown=countdown;invalid_countdown.competition=n::Competition::duel;check(!n::encode(invalid_countdown),"nonrace countdown forbidden");
    invalid_countdown=race_roster;invalid_countdown.countdown=1;check(!n::encode(invalid_countdown),"terminal countdown forbidden");
    auto tied=race_roster;tied.members[1].checkpoints=n::race_checkpoints;tied.members[1].finish_tick=5;tied.phase=n::MatchPhase::draw;
    check(n::encode(tied).has_value(),"same tick finish draw");
    auto timed=duel_roster;timed.competition=n::Competition::race;timed.elapsed=timed.tick=21600;timed.members[1].checkpoints=2;timed.phase=n::MatchPhase::second_wins;
    check(n::encode(timed).has_value(),"race timeout compares progress");
    auto rewind=timed;rewind.members[1].checkpoints=1;
    check(!n::advances(timed,rewind),"race terminal progress cannot regress");
    n::CaptureState control;
    control.step(0);control.step(3);check(control.first==0&&control.second==0,"empty and contested zone do not score");
    control.step(1);control.step(1);control.step(2);
    check(control.first==2&&control.second==1&&control.occupancy==2,"exclusive team control");
    check(n::inside_capture({0,1,0})&&!n::inside_capture({7,1,0})&&!n::inside_capture({0,5,0}),"capture zone bounds");
    n::Roster capture{55,120,4,false,{1,2,3,4},{},n::Competition::capture,n::MatchPhase::running,60,{{1,1,0,0,true},{2,2,0,0,true},{3,1,0,0,true},{4,2,0,0,true}},1};
    capture.capture=control;
    auto capture_wire=n::encode(capture);check(capture_wire&&n::decode_roster(*capture_wire)->capture==control,"capture score roundtrip");
    auto highland=capture;highland.competition=n::Competition::highland_capture;
    auto highland_wire=n::encode(highland);
    check(highland_wire&&highland_wire->size()==capture_wire->size()&&n::decode_roster(*highland_wire)->competition==n::Competition::highland_capture&&n::decode_roster(*highland_wire)->capture==control,"explicit large capture identity and unchanged payload width");
    check(n::match_capacity(n::Competition::highland_capture)==4&&!n::advances(capture,highland),"no layout changes in existing session");
    auto highland_invalid=highland;highland_invalid.capacity=2;check(!n::encode(highland_invalid),"large capture requires four slots");
    highland_invalid=highland;highland_invalid.competition=static_cast<n::Competition>(8);check(!n::encode(highland_invalid),"unknown competition rejected");
    auto next_capture=capture;next_capture.tick++;next_capture.elapsed++;next_capture.capture.step(2);
    check(n::advances(capture,next_capture),"legal score increment");
    next_capture.capture.first+=3;check(!n::advances(capture,next_capture),"reject impossible score jump");
    n::CaptureState multi;multi.step(1u|(2u<<2)|(1u<<4));
    check(multi.first==2&&multi.second==1&&multi.zone(0)==1&&multi.zone(1)==2&&multi.zone(2)==1,"three independent zones");
    multi.step(3u|(2u<<2));check(multi.first==2&&multi.second==2,"contested zone does not stop others");
    check(n::inside_capture({-20,1,0},1)&&n::inside_capture({20,1,0},2)&&!n::inside_capture({-20,1,0},0),"side zone bounds");
    auto parallel=capture;parallel.tick++;parallel.elapsed++;parallel.capture.step(1u|(2u<<2)|(1u<<4));
    check(n::advances(capture,parallel)&&n::encode(parallel).has_value(),"parallel score increments accepted");
    parallel.capture.occupancy=64;check(!n::encode(parallel),"reject unknown occupancy bits");
    auto simultaneous=capture;simultaneous.tick=simultaneous.elapsed=n::capture_target;simultaneous.capture={n::capture_target-1,n::capture_target-1,0};
    simultaneous.capture.step(1u|(2u<<2));simultaneous.phase=n::MatchPhase::draw;
    check(n::encode(simultaneous).has_value(),"simultaneous capture target draw");
    auto capture_done=capture;capture_done.tick=capture_done.elapsed=n::capture_target+1;capture_done.capture={n::capture_target,1,1};capture_done.phase=n::MatchPhase::first_wins;
    check(n::encode(capture_done).has_value(),"capture goal wins");
    capture_done.phase=n::MatchPhase::second_wins;check(!n::encode(capture_done),"reject forged capture winner");
    auto slalom=race_roster;slalom.competition=n::Competition::slalom;slalom.members[0].checkpoints=0;slalom.members[0].finish_tick=0;slalom.phase=n::MatchPhase::running;
    n::race_observe(slalom.members[0],{10,1,-14},{10,1,-12},1,n::Competition::slalom);
    check(slalom.members[0].checkpoints==0,"wrong slalom lane rejected");
    for(unsigned i=0;i<n::slalom_checkpoints;++i){
        auto gate=n::race_gate(n::Competition::slalom,i);
        n::race_observe(slalom.members[0],{gate.x,1,gate.z-1},{gate.x,1,gate.z+1},i+1,n::Competition::slalom);
    }
    slalom.phase=n::MatchPhase::first_wins;
    auto slalom_wire=n::encode(slalom);
    check(slalom_wire&&n::decode_roster(*slalom_wire)->members[0].checkpoints==5,"slalom result codec");
    slalom.competition=n::Competition::race;check(!n::encode(slalom),"reject slalom progress in sprint");
    auto duel_packet=n::encode(duel_roster);
    check(duel_packet&&n::decode_roster(*duel_packet)->detached==std::vector<PlayerId>{2},"duel and reserved roster");
    duel_roster.capacity=3;check(!n::encode(duel_roster),"invalid duel capacity");
    check(n::encode(n::EquipmentCommand{55,1,0,n::EquipmentAction::pulse_fire,1})&&
          !n::encode(n::EquipmentCommand{55,1,0,n::EquipmentAction::pulse_fire,5}),"pulse group bounds");
    n::Roster service_roster{55,120,2,false,{1,2},{},n::Competition::service_duel,n::MatchPhase::running,60,{{1,1,100,0,true},{2,2,100,0,true}},1};
    auto service_wire=n::encode(service_roster);check(service_wire&&n::decode_roster(*service_wire)->members[0].credits==100,"service ledger codec");
    auto spent=service_roster;spent.tick++;spent.elapsed++;spent.members[0].credits=75;spent.members[0].repairs=1;
    check(n::valid(spent)&&n::advances(service_roster,spent)&&!n::advances(spent,service_roster),"monotonic credit ledger");
    check(n::encode(n::EquipmentCommand{55,1,0,n::EquipmentAction::service,0})&&!n::encode(n::EquipmentCommand{55,1,0,n::EquipmentAction::service,1}),"service command has no client price");
    auto shop=Arena::create();check(shop&&shop->spawn(1,d,n::service_station(1)),"service fixture");
    n::ServiceAccount account{100,0};
    check(!account.repair(*shop,1,1)&&account.credits==100&&!account.repair(*shop,1,2),"no charge for healthy or wrong pad");
    const auto* vehicle=shop->vehicle(1);const auto body=vehicle->part_owner(d.blocks.parts.front().id);
    check(body&&shop->hit(*body,vehicle->body().pose().center,10),"physical damage fixture");
    check(account.repair(*shop,1,1)&&account.credits<100&&account.repairs==1,"actual repair spends credits");
    auto vote=n::encode_vote({55,1,1,false,true});
    check(vote&&n::decode_vote(*vote)->ready&&!n::encode_vote({55,1,0,false,true}),"vote codec");
    auto malformed_vote=*vote;malformed_vote.back()=2;check(!n::decode_vote(malformed_vote),"vote flag validation");
    auto statistical=service_roster;statistical.tick++;statistical.elapsed++;statistical.members[0].activations=3;statistical.members[0].hits=1;
    auto statistical_wire=n::encode(statistical);
    check(statistical_wire&&n::decode_roster(*statistical_wire)->members[0].hits==1&&n::advances(service_roster,statistical)&&!n::advances(statistical,service_roster),"statistics monotonic codec");
    statistical.phase=n::MatchPhase::first_wins;statistical.members[1].alive=false;
    auto lobby=statistical;lobby.tick++;lobby.round++;lobby.phase=n::MatchPhase::waiting;lobby.elapsed=0;lobby.members.clear();lobby.ready={1};
    check(n::valid(lobby)&&n::advances(statistical,lobby)&&!n::advances(service_roster,lobby),"round reset transition");
    lobby.detached={1};check(!n::valid(lobby),"detached cannot vote");
    auto result_record=statistical;result_record.players.clear();result_record.detached.clear();result_record.ready.clear();
    auto history_packet=n::encode_history(55,{result_record});
    check(history_packet&&n::decode_history(55,*history_packet)->size()==1&&!n::decode_history(56,*history_packet),"history codec and epoch");
    auto changed_record=result_record;changed_record.members[0].hits++;
    check(!n::history_advances({result_record},{changed_record})&&!n::encode_history(55,{result_record,result_record}),"immutable unique rounds");
    auto successor=result_record;++successor.round;++successor.tick;
    check(n::history_advances({result_record},{result_record,successor})&&!n::history_advances({result_record},{successor}),"short history cannot drop results");
    auto skipped=successor;++skipped.round;++skipped.tick;
    check(!n::encode_history(55,{result_record,skipped}),"history cannot skip rounds");
    std::vector<n::Roster> rolling;
    for(unsigned i=0;i<n::history_limit;++i){auto item=result_record;item.round+=i;item.tick+=i;rolling.push_back(item);}
    auto shifted=rolling;shifted.erase(shifted.begin());auto last=shifted.back();++last.round;++last.tick;shifted.push_back(last);
    check(n::encode_history(55,rolling)&&n::encode_history(55,shifted)&&n::history_advances(rolling,shifted),"full rolling history may evict oldest");
    auto shifted_too_far=shifted;for(auto& item:shifted_too_far){item.round+=32;item.tick+=32;}
    check(!n::history_advances(rolling,shifted_too_far),"history cannot jump past unseen results");
    for(std::size_t len=0;len<history_packet->size();++len){
        check(!n::decode_history(55,std::span<const std::uint8_t>(*history_packet).first(len)),"truncated history rejected");
    }
    auto truncated_history=*history_packet;truncated_history.pop_back();
    check(!n::decode_history(55,truncated_history)&&n::history_json(result_record).find("\"result\":\"team_1\"")!=std::string::npos,"history validation and journal");
    std::cout<<"network protocol, authority and equipment checks passed\n";
}
