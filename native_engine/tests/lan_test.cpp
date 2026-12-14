#include "lan_session.h"
#include "engineering_presets.h"
#include "lan_play.h"
#include "server_admin.h"
#include "dedicated_room.h"
#include "shared_editor.h"
#include "workbench.h"
#include "replay_archive.h"
#include <thread>
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::net;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
#include "lan_competition_tests.h"
#include "lan_join_sandbox_tests.h"
#include "lan_world_tests.h"
static int regression_test(){
    std::cerr<<"LAN regression start\n";
    FrameWriter writer;FrameReader reader;Bytes a{1,2,3},b{4,5};
    check(writer.push(a)&&writer.push(b),"frame queue");
    while(writer.pending()){
        const auto part=writer.front().first(1);
        check(reader.feed(part)&&writer.consume(1),"partial stream");
    }
    check(reader.pop()==a&&reader.pop()==b&&!reader.pop(),"frame reassembly");
    Bytes malformed{0,0,0,0};check(!reader.feed(malformed)&&reader.failed(),"zero length rejected");
    // Unsent state groups are replaced atomically. Partial groups and
    // reliable messages survive even when newer state is queued.
    FrameWriter congested;FrameReader delivered;
    Bytes old_state{11},old_modules{12},new_state{21},new_modules{22},control{30},last_state{41},last_modules{42};
    const std::array<std::span<const std::uint8_t>,2> old_group{old_state,old_modules},new_group{new_state,new_modules},last_group{last_state,last_modules};
    check(congested.group(old_group,QueueClass::snapshot)&&congested.push(control)&&congested.group(new_group,QueueClass::snapshot)&&
          congested.replaced()==1,"supersede complete unsent group");
    // Consume control then part of the next group's first frame.
    check(delivered.feed(congested.front())&&congested.consume(congested.front().size()),"reliable control");
    check(delivered.feed(congested.front().first(2))&&congested.consume(2),"partial snapshot group");
    check(congested.group(last_group,QueueClass::snapshot)&&congested.replaced()==1,"partial group protected");
    while(congested.pending()){const auto part_bytes=congested.front();check(delivered.feed(part_bytes)&&congested.consume(part_bytes.size()),"drain groups");}
    check(delivered.pop()==control&&delivered.pop()==new_state&&delivered.pop()==new_modules&&delivered.pop()==last_state&&delivered.pop()==last_modules&&!delivered.pop(),"atomic ordered groups");
    FrameWriter commands;FrameReader command_reader;
    check(commands.push(old_state,QueueClass::input)&&commands.push(control)&&commands.push(new_state,QueueClass::input),"input coalescing");
    while(commands.pending()){const auto part_bytes=commands.front();check(command_reader.feed(part_bytes)&&commands.consume(part_bytes.size()),"drain commands");}
    check(command_reader.pop()==control&&command_reader.pop()==new_state&&!command_reader.pop(),"new sequence stays after older control");
    FrameWriter bounded;Bytes large(max_frame,7);
    check(bounded.push(large)&&bounded.push(large),"fill bounded queue");
    check(!bounded.push(control)&&bounded.pending()==max_pending&&bounded.peak()==max_pending,"bounded reliable overflow");
    FrameWriter tiny_entries;
    for(std::size_t i=0;i<max_queue_entries;++i){check(tiny_entries.push(control),"bounded small entries");}
    check(!tiny_entries.push(control)&&tiny_entries.pending()==5*max_queue_entries,"entry cap independent of byte cap");
    const auto retained_peak=tiny_entries.peak();
    tiny_entries.release();check(!tiny_entries.pending()&&tiny_entries.peak()==retained_peak,"release keeps queue metrics");
    std::array<std::span<const std::uint8_t>,max_group_frames+1> many_frames{};
    many_frames.fill(control);
    check(!tiny_entries.group(many_frames,QueueClass::reliable),"frame group count bound");
    FrameReader resettable;
    check(!resettable.feed(malformed),"invalid reader fixture");
    resettable.release();check(!resettable.failed()&&resettable.available()==max_pending,"reader release");
    FrameWriter transactional;
    check(transactional.push(old_state,QueueClass::snapshot)&&transactional.push(large),"transactional setup");
    const auto pending_before=transactional.pending();
    const std::array<std::span<const std::uint8_t>,2> oversized{large,large};
    check(!transactional.group(oversized,QueueClass::snapshot)&&transactional.pending()==pending_before&&transactional.replaced()==0,"failed replacement retains old group");
    LinkTelemetry metric;const auto start=LinkTelemetry::Time{};
    using Ms=std::chrono::milliseconds;
    check(!metric.rtt()&&!metric.snapshot_age(start),"unmeasured telemetry");
    metric.echo(start,start+Ms(20));metric.echo(start,start+Ms(36));
    check(metric.samples()==2&&metric.rtt()&&std::abs(*metric.rtt()-22)<0.001&&
          metric.jitter()&&std::abs(*metric.jitter()-2)<0.001,"deterministic RTT and jitter");
    metric.timeout();check(metric.timeouts()==1,"probe timeout");
    metric.snapshot(6,start);metric.snapshot(12,start+Ms(50));metric.snapshot(24,start+Ms(165));
    check(metric.snapshot_samples()==3&&metric.gap_events()==1&&metric.arrival_variation()&&
          std::abs(*metric.arrival_variation()-1.875)<0.001&&metric.snapshot_age(start+Ms(175))==10,"snapshot arrival metrics");
    check(metric.rtt_p95()==36&&metric.skipped_snapshots()==1&&metric.max_arrival_ms()==115,"link tail metrics");
    metric.snapshot(30,start+Ms(465));check(metric.stall_events()==1&&metric.max_arrival_ms()==300,"snapshot stall metrics");
    for(int i=0;i<64;++i){metric.echo(start,start+Ms(5));}
    check(metric.rtt_p95()==5,"bounded recent RTT samples");
    PresentationClock presentation;
    presentation.observe(100,0);
    check(presentation.alpha()==1&&presentation.delay_ms()==0,"presentation initial snap");
    presentation.observe(112,12);presentation.advance(0.05);
    check(std::abs(presentation.alpha()-0.5)<0.001&&std::abs(presentation.delay_ms()-50)<0.001,"10 Hz presentation interval");
    presentation.observe(118,6);
    check(presentation.alpha()==0&&std::abs(presentation.delay_ms()-50)<0.001,"clamp forward at cadence change");
    presentation.advance(0.025);check(std::abs(presentation.alpha()-0.5)<0.001,"20 Hz presentation resumes");
    presentation.observe(142,24);presentation.advance(0.1);
    check(std::abs(presentation.alpha()-0.5)<0.001&&std::abs(presentation.delay_ms()-100)<0.001,"5 Hz interpolation");
    presentation.observe(190,48);
    check(presentation.alpha()==1&&presentation.discontinuities()==1,"long gap snaps");
    presentation.observe(196,0);
    check(presentation.alpha()==1&&presentation.discontinuities()==2,"round or resync clears history");
    presentation.reset();presentation.observe(1,0);check(presentation.alpha()==1&&presentation.delay_ms()==0,"session reset");
    SnapshotPacing pacing;
    check(pacing.interval()==6&&!pacing.due(5)&&pacing.due(6),"normal 20Hz cadence");
    pacing.published(6);
    pacing.observe(1,false);check(pacing.interval()==6,"one busy sample not enough");
    pacing.observe(1,false);check(pacing.interval()==12&&!pacing.due(12)&&pacing.due(18),"10Hz pressure tier");
    pacing.observe(0,true);pacing.observe(1,false);
    check(pacing.interval()==24&&!pacing.due(24)&&pacing.due(30),"5Hz pressure tier");
    for(unsigned i=0;i<7;++i){pacing.observe(0,false);}
    check(pacing.interval()==24,"recovery hysteresis");
    pacing.observe(0,false);check(pacing.interval()==12,"recover 10Hz");
    for(unsigned i=0;i<8;++i){pacing.observe(0,false);}
    check(pacing.interval()==6&&!pacing.throttled(),"recover 20Hz");
    SocketRuntime sockets;check(sockets.ready(),"socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"draft");
    cv::maps::Definition map;
    auto server=LanHost::create(map,42,"127.0.0.1",0,false,8,false,Competition::none,60);check(server&&server->port(),"loopback listener");
    auto client=LanClient::connect("127.0.0.1",*server->port(),*draft);
    auto second=LanClient::connect("127.0.0.1",*server->port(),*draft);
    check(client&&second,"two clients");
    for(int i=0;i<200;++i){
        check(client->poll()&&second->poll()&&server->tick(),"handshake pump");
        if(client->replica()&&client->replica()->current()&&second->replica()&&second->replica()->current())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->greeting()&&second->greeting()&&client->greeting()->epoch==42&&
          client->greeting()->player!=second->greeting()->player&&server->host().arena().vehicles().size()==2,"connection-bound IDs");
    check(client->replica()&&client->replica()->current()&&client->replica()->current()->scene.instances.size()==34,"real snapshot");
    const auto real_visual=client->replica()->scene();
    check(std::all_of(real_visual.instances.begin(),real_visual.instances.end(),[](const auto& i){
        return (i.key.kind!=cv::render::Kind::part&&i.key.kind!=cv::render::Kind::wheel)||!i.visual_id.empty();
    }),"real LAN catalog metadata");
    const auto real_legacy=cv::render::scene_batches(real_visual);
    const auto real_detailed=cv::render::scene_batches(real_visual,cv::render::SpringStyle::simple,true);
    check(real_detailed.boxes.size()+real_detailed.cylinders.size()>real_legacy.boxes.size()+real_legacy.cylinders.size(),"real LAN model expansion");
    check(client->input({0,0,true})&&client->input({0.1,0,false})&&client->replaced_inputs()==1,"actual client coalesces unsent inputs");
    const double initial_z=server->host().arena().vehicle(client->greeting()->player)->body().pose().center.z;
    for(int i=0;i<120;++i){
        if(i%6==0)check(client->input({0.7,0,false})&&second->input({0,0,true}),"drive frames");
        check(client->poll()&&second->poll()&&server->tick(),"shared host tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->telemetry().samples()>0&&client->telemetry().rtt()&&client->telemetry().snapshot_samples()>1,"actual TCP echo and snapshot telemetry");
    check(client->keyframes()>0&&client->deltas()>0&&server->state_bytes()<server->full_equivalent_bytes(),"real delta transport");
    check(client->roster()&&client->modules()&&client->roster()->tick==client->replica()->current()->tick&&client->modules()->tick==client->roster()->tick,"atomic published state");
    check(client->roster()->sounds.size()==client->roster()->players.size()&&client->roster()->sounds.front().id==client->roster()->players.front(),"authoritative sound counters in live TLS bundle");
    check(client->request_full_state()&&client->resyncing()&&!client->input({1,0,false}),"request keyframe freezes controls");
    for(int i=0;i<100&&client->resyncing();++i){
        check(client->poll()&&second->poll()&&server->tick(),"resync pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!client->resyncing()&&client->recoveries()==1&&server->resyncs()==1&&client->open(),"actual TCP full state recovery");
    const auto id=client->greeting()->player;
    check(server->host().arena().vehicle(id)->body().pose().center.z>initial_z+0.01,"authoritative motion");
    check(client->equipment(EquipmentAction::attach,99999),"valid unavailable command");
    for(int i=0;i<100&&!client->receipt();++i){
        check(client->poll()&&second->poll()&&server->tick(),"receipt pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->receipt()&&!client->receipt()->accepted&&client->open()&&client->modules(),"refused command retains connection");
    const auto reserved_id=second->greeting()->player;
    second->close();
    for(int i=0;i<10&&!server->reserved();++i){check(client->poll()&&server->tick(),"detach wait");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(server->reserved()==1&&server->host().arena().vehicle(reserved_id),"retained vehicle during grace");
    for(int i=0;i<100&&server->host().arena().vehicles().size()!=1;++i){
        check(client->poll()&&server->tick(),"disconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(server->host().arena().vehicles().size()==1&&server->host().arena().vehicle(id),"disconnect cleanup");
    auto replacement=LanClient::connect("127.0.0.1",*server->port(),*draft);check(bool(replacement),"reconnect");
    for(int i=0;i<200&&!replacement->greeting();++i){
        check(replacement->poll()&&client->poll()&&server->tick(),"reconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(replacement->greeting()&&replacement->greeting()->player!=second->greeting()->player,"new connection ID");
    auto hosted=cv::play::LanPlay::host(*draft,0);check(bool(hosted),"play host");
    auto guest=cv::play::LanPlay::join(*draft,"127.0.0.1",hosted->port());check(bool(guest),"play guest");
    for(int i=0;i<200;++i){
        auto host_frame=hosted->advance(std::chrono::nanoseconds(8333334),{}),guest_frame=guest->advance(std::chrono::nanoseconds(8333334),{});
        check(host_frame&&guest_frame&&guest_frame->ticks==0,"host-only physics");
        if(hosted->connected()&&guest->connected()&&guest->shapes()==38)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(hosted->connected()&&guest->connected()&&guest->terrain_ready()&&hosted->player()!=guest->player(),"play handshake");
    check(hosted->command("lan_room_ui").starts_with("LAN_ROOM1\n1\t1\t"+std::to_string(hosted->player())+"\t0\tconnected\t"),"typed host room");
    check(guest->command("lan_room_ui").starts_with("LAN_ROOM1\n0\t1\t"+std::to_string(guest->player())+"\t-1\tconnected\t"),"typed guest room");
    check(hosted->command("lan_invitation")=="LAN INVITATION\n"+std::to_string(hosted->port())+"\n","open host invitation");
    check(guest->command("lan_invitation")=="Only the connected room host can share an invitation","guest cannot export invitation");
    check(guest->shapes()>=34,"shared render replica");
    {
        auto normal=guest->advance(std::chrono::nanoseconds(0),{});
        check(normal&&!normal->replay_scene,"LAN recording opt-in");
        auto hf=hosted->advance(std::chrono::nanoseconds(0),{},nullptr,true);
        auto gf=guest->advance(std::chrono::nanoseconds(0),{},nullptr,true);
        check(hf&&gf&&hf->replay_scene&&gf->replay_scene&&gf->ticks==0,"LAN host and guest capture without guest physics");
        for(const auto participant_id:{hosted->player(),guest->player()}){
            check(std::any_of(gf->replay_scene->instances.begin(),gf->replay_scene->instances.end(),[participant_id](const auto& i){return i.key.player==participant_id;}),"LAN replay includes both participants");
        }
    }
    check(guest->command("lan_sandbox_spawn","crate")=="Only the connected room host can build","guest cannot mutate world");
    check(guest->command("lan_live_map_export")=="Room layout requested; retry after synchronization","guest requests validated layout");
    check(guest->command("lan_build_allow")=="Only the connected room host can build","guest cannot grant permission");
    check(hosted->command("lan_build_allow")=="Guest building allowed"&&hosted->command("lan_build_deny")=="Guest building disabled","host grant and revoke");
    const auto room_layout=cv::maps::encode(cv::play::match_yard());
    check(room_layout&&hosted->command("lan_map_export")=="SANDBOX MAP JSON\n"+*room_layout&&
          guest->command("lan_map_export")==hosted->command("lan_map_export"),"host and guest export identical original room layout");
    check(hosted->command("lan_live_map_export")=="SANDBOX MAP JSON\n"+*room_layout,"empty construction export equals original map");
    const auto prior_player=guest->player();const auto prior_generation=guest->terrain_generation();
    check(guest->reconnect()&&!guest->connected()&&std::string_view(guest->status())=="reconnecting","explicit reconnect");
    {auto f=guest->advance(std::chrono::nanoseconds(0),{},nullptr,true);check(f&&!f->replay_scene&&!guest->replay_ready(),"no stale replay capture during reconnect");}
    check(guest->command("lan_map_export")=="Connect to a sandbox room first","reconnecting guest cannot export stale map");
    for(int i=0;i<600&&!guest->connected();++i){
        check(hosted->advance(std::chrono::nanoseconds(8333334),{}).has_value()&&
              guest->advance(std::chrono::nanoseconds(8333334),{1,0,false}).has_value(),"nonblocking reconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(guest->connected()&&guest->reconnects()==1&&guest->player()==prior_player&&
          guest->terrain_generation()>prior_generation&&!guest->controls_armed(),"rejoin retained identity with neutral gate");
    for(int i=0;i<12;++i){
        check(hosted->advance(std::chrono::nanoseconds(8333334),{}).has_value()&&guest->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"neutral pump");
    }
    check(guest->controls_armed(),"neutral input rearms");
    check(guest->command("lan_map_export")=="SANDBOX MAP JSON\n"+*room_layout,"rejoined guest exports same immutable layout");
    check(guest->command("lan_lock").find("Only the connected room host")!=std::string::npos,"guest admin denied");
    check(hosted->command("lan_admin").starts_with("LAN ADMIN")&&hosted->command("lan_lock").starts_with("Admission locked"),"listen host admin");
    check(hosted->command("lan_invitation")=="Unlock room admission before sharing an invitation","locked room cannot export invitation");
    check(hosted->command("lan_kick",std::to_string(hosted->player()))=="Cannot remove local host","self kick refused");
    auto denied_join=LanClient::connect("127.0.0.1",hosted->port(),*draft);check(bool(denied_join),"locked listen room dial");
    for(unsigned i=0;i<200&&denied_join->open();++i){
        denied_join->poll();
        check(hosted->advance(std::chrono::nanoseconds(8333334),{}).has_value()&&guest->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"locked listen room pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!denied_join->open()&&!denied_join->greeting()&&guest->connected(),"lock refuses only new players");
    check(hosted->command("lan_unlock")=="Admission unlocked","listen unlock");
    check(hosted->command("lan_kick","1000001")=="Invalid player ID","invalid kick rejected");
    check(hosted->command("lan_kick",std::to_string(guest->player()))=="Player removed without reservation","listen kick");
    check(hosted->host_diagnostics().find("kicks 1")!=std::string::npos,"listen kick accounting");
    guest->suspend();check(!guest->connected()&&std::string_view(guest->status())=="disconnected"&&!guest->reconnect(),"lifecycle close cancels reconnect");
    hosted->suspend();check(!hosted->connected(),"host close");
    check(hosted->command("lan_map_export")=="Connect to a sandbox room first","closed room cannot export");
    {
        auto layout=cv::maps::moving_yard();
        auto expected=cv::maps::encode(layout);
        auto map_host=cv::play::LanPlay::host(*draft,0,"127.0.0.1",false,2,&layout);
        check(expected&&map_host,"custom moving platform room");
        auto map_guest=cv::play::LanPlay::join(*draft,"127.0.0.1",map_host->port());
        check(bool(map_guest),"custom map guest");
        for(unsigned i=0;i<300;++i){
            check(map_host->advance(std::chrono::nanoseconds(8333334),{}).has_value()&&
                  map_guest->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"custom map export pump");
            if(map_host->connected()&&map_guest->connected()&&map_host->roster()&&map_guest->roster())break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(map_host->command("lan_map_export")=="SANDBOX MAP JSON\n"+*expected&&
              map_guest->command("lan_map_export")==map_host->command("lan_map_export"),"custom original objects and platform paths preserved");
        cv::maps::Definition decoded;
        check(cv::maps::decode(std::string_view(*expected),decoded)&&cv::maps::valid(decoded)&&decoded.objects.size()==layout.objects.size(),"exported custom layout playable");
    }
    {
        auto protected_map=cv::play::convoy_yard();
        auto coop_play=cv::play::LanPlay::host(*draft,0,"127.0.0.1",true,2,&protected_map);
        check(bool(coop_play),"cooperative export exclusion fixture");
        for(unsigned i=0;i<300;++i){
            check(coop_play->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"cooperative export pump");
            if(coop_play->connected()&&coop_play->roster())break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(coop_play->command("lan_map_export")=="Only free-play room layouts can be saved","cooperative objectives not exported as free play");
    }
    auto coop_map=cv::play::convoy_yard();
    auto coop=LanHost::create(coop_map,99,"127.0.0.1",0,true);check(coop&&coop->port(),"cooperative room");
    auto co1=LanClient::connect("127.0.0.1",*coop->port(),*draft);
    auto co2=LanClient::connect("127.0.0.1",*coop->port(),*draft);
    check(co1&&co2,"cooperative clients");
    for(int i=0;i<200;++i){
        check(co1->poll()&&co2->poll()&&coop->tick(),"cooperative pump");
        if(co1->cargo()&&co2->cargo())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(co1->cargo()&&co2->cargo()&&co1->cargo()->total==3&&co2->cargo()->total==3&&
        co1->cargo()->completed==0&&co2->cargo()->completed==0,"shared server progress");
    check(!LanHost::create(map,100,"127.0.0.1",0,true),"reject empty cooperative contract");
    check(co1->roster()&&co2->roster()&&co1->roster()->cooperative&&co1->roster()->players==co2->roster()->players,"co-op roster");
    auto custom=cv::play::match_yard();custom.spawn={5,1,5};
    auto limited=LanHost::create(custom,101,"127.0.0.1",0,false,1,true);
    check(limited&&limited->port()&&limited->capacity()==1,"configured room");
    check(!LanHost::create(custom,102,"127.0.0.1",0,false,0,true),"invalid capacity");
    auto first=LanClient::connect("127.0.0.1",*limited->port(),*draft);check(bool(first),"first room participant");
    for(int i=0;i<200;++i){
        check(first->poll()&&limited->tick(),"custom room pump");
        if(first->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(first->roster()&&first->roster()->capacity==1&&first->roster()->players.size()==1&&
        first->greeting()->map.spawn.x==5,"map and capacity replicated");
    check(std::abs(limited->host().arena().vehicle(first->greeting()->player)->body().pose().center.x-5)<3,"authored spawn used");
    auto excess=LanClient::connect("127.0.0.1",*limited->port(),*draft);check(bool(excess),"extra socket");
    for(int i=0;i<200&&excess->open();++i){
        excess->poll();check(first->poll()&&limited->tick(),"room refusal pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!excess->open()&&!excess->greeting()&&limited->host().arena().vehicles().size()==1,"server enforces capacity");
    const auto destinations=discovery_destinations("192.168.43.255\n10.0.0.255\n192.168.43.255\n8.8.8.8\n224.0.0.1\n169.254.255.255");
    check(destinations==std::vector<std::string>{"255.255.255.255","127.0.0.1","192.168.43.255","10.0.0.255","169.254.255.255"},"bounded private discovery destinations");
    check(discovery_destinations(std::string(129,'x')).size()==2,"oversized target list ignored");
    check(!private_discovery_address("172.32.0.255")&&private_discovery_address("172.16.0.255")&&!private_discovery_address("127.0.0.1"),"private range bounds");
    auto query=discovery_query(123);check(query.size()==32&&decode_discovery(query,false)&&!decode_discovery(query,true),"fixed discovery request");
    auto reply=discovery_reply(DiscoveryInfo{123,101,*limited->port(),1,1,false});
    check(reply&&reply->size()==query.size()&&decode_discovery(*reply,true)&&!decode_discovery(*reply,false),"equal-size discovery response");
    check(!discovery_reply(DiscoveryInfo{123,101,27851,2,1,false}),"invalid occupancy");
    query[4]=0;check(!decode_discovery(query,false),"wrong protocol");
    reply->push_back(0);check(!decode_discovery(*reply,true),"oversized response");
    check(!limited->discovery_endpoint()&&limited->enable_discovery("127.0.0.1",0)&&limited->discovery_endpoint(),"opt-in discovery socket");
    auto probe=DiscoveryProbe::create(456);check(bool(probe),"discovery probe");
    check(probe->query("127.0.0.1",*limited->discovery_endpoint()),"send actual UDP query");
    for(int i=0;i<60&&probe->rooms().empty();++i){
        check(first->poll()&&limited->tick(),"discovery pump");
        probe->poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(probe->rooms().size()==1&&probe->rooms()[0].ip=="127.0.0.1"&&probe->rooms()[0].info.tcp_port==*limited->port()&&
          probe->rooms()[0].info.players==1&&probe->rooms()[0].info.capacity==1,"actual discovery of full room");
    check(probe->query("127.0.0.1",*limited->discovery_endpoint()),"repeat query");
    for(int i=0;i<10;++i){check(first->poll()&&limited->tick(),"duplicate pump");probe->poll();}
    check(probe->rooms().size()==1,"endpoint deduplication");
    auto duel_room=LanHost::create(cv::play::match_yard(),104,"127.0.0.1",0,false,2,false,Competition::duel,12);
    check(duel_room&&duel_room->match_phase()==MatchPhase::waiting,"duel lobby");
    auto fighter=LanClient::connect("127.0.0.1",*duel_room->port(),*draft);
    auto opponent=LanClient::connect("127.0.0.1",*duel_room->port(),*draft);
    check(fighter&&opponent,"duel peers");
    bool fighter_ready=false,opponent_ready=false;
    for(int i=0;i<200;++i){
        check(fighter->poll()&&opponent->poll()&&duel_room->tick(),"duel pump");
        if(fighter->roster()&&!fighter_ready){check(fighter->vote(true),"fighter ready");fighter_ready=true;}
        if(opponent->roster()&&!opponent_ready){check(opponent->vote(true),"opponent ready");opponent_ready=true;}
        if(fighter->roster()&&opponent->roster()&&fighter->roster()->phase==MatchPhase::running)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(fighter->roster()&&fighter->roster()->phase==MatchPhase::running&&duel_room->match_elapsed()>0,"authoritative duel start");
    const auto losing=opponent->greeting()->player;const auto winning=fighter->greeting()->player;
    opponent->close();
    for(int i=0;i<100;++i){
        if(i%6==0)check(fighter->input({0,0,true}),"duel input");
        check(fighter->poll()&&duel_room->tick(),"duel forfeit pump");
        if(fighter->roster()&&fighter->roster()->phase>=MatchPhase::first_wins)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!duel_room->host().arena().vehicle(losing)&&fighter->roster()&&
          ((fighter->roster()->phase==MatchPhase::first_wins&&fighter->roster()->members[0].id==winning)||
           (fighter->roster()->phase==MatchPhase::second_wins&&fighter->roster()->members[1].id==winning)),"server forfeit result");
    check(duel_room->history().size()==1&&fighter->history().size()==1&&fighter->history().front().round==1,"reliable terminal history");
    // Unique private temporary directory; no existing data is overwritten.
    const auto temp=std::filesystem::temp_directory_path();
    std::filesystem::path journal_dir;
    std::random_device journal_random;
    for(unsigned attempt=0;attempt<32;++attempt){
        auto candidate=temp/("cv-journal-test-"+std::to_string(journal_random()));
        std::error_code ec;
        if(std::filesystem::create_directory(candidate,ec)){journal_dir=candidate;break;}
    }
    check(!journal_dir.empty(),"journal test directory");
    const auto journal_path=journal_dir/"matches.jsonl";
    const auto record=duel_room->history().front();
    const auto line=history_json(record)+'\n';
    {
        MatchJournal bounded_journal;
        check(bounded_journal.open(journal_path,line.size()),"open bounded journal");
        check(bounded_journal.append(record)&&bounded_journal.append(record),"first two segments");
        check(bounded_journal.segment_count()==2&&bounded_journal.bytes()==2*line.size(),"segment accounting");
    }
    {
        MatchJournal reopened;
        check(reopened.open(journal_path,line.size())&&reopened.bytes()==2*line.size(),"reopen append-only history");
        check(reopened.append(record)&&reopened.append(record)&&!reopened.append(record)&&reopened.failed(),"full journal refuses data without deleting records");
        check(reopened.bytes()==4*line.size()&&reopened.segment_count()==4,"four segment bound");
    }
    for(unsigned i=0;i<MatchJournal::segments;++i){
        std::ifstream in(MatchJournal::segment(journal_path,i),std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        check(bytes==line,"retained exact journal bytes");
    }
    const auto partial=journal_dir/"partial.jsonl";
    {std::ofstream out(partial,std::ios::binary);out<<"unfinished";}
    MatchJournal invalid_journal;
    check(!invalid_journal.open(partial),"partial journal preserved and refused");
    std::filesystem::remove_all(journal_dir);
    check(fighter->vote(true),"rematch request");
    for(int i=0;i<100&&(!fighter->roster()||fighter->roster()->round!=2);++i){
        check(fighter->poll()&&duel_room->tick(),"rematch pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(fighter->roster()&&fighter->roster()->round==2&&fighter->roster()->phase==MatchPhase::waiting&&fighter->roster()->members.empty()&&fighter->replica()->interval_ticks()==0,"new round keyframe and lobby");
    check(fighter->history().size()==1&&fighter->history().front().round==1,"history survives rematch");
    LocalAdmin admin;bool stop_requested=false;
    auto lock=parse_admin("104 1 lock");check(lock&&admin.apply(*duel_room,*lock,stop_requested)==true&&duel_room->admission_locked(),"local admission lock");
    check(!admin.apply(*duel_room,*lock,stop_requested)&&!parse_admin("104 2 kick 0"),"admin replay and invalid target");
    auto rejected=LanClient::connect("127.0.0.1",*duel_room->port(),*draft);check(bool(rejected),"locked connect attempt");
    for(int i=0;i<30&&rejected->open();++i){rejected->poll();check(fighter->poll()&&duel_room->tick(),"locked pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(!rejected->open()&&duel_room->host().arena().vehicles().size()==1,"locked room refuses new player");
    auto unlock=parse_admin("104 2 unlock");check(unlock&&admin.apply(*duel_room,*unlock,stop_requested)==true&&!duel_room->admission_locked(),"unlock");
    auto newcomer=LanClient::connect("127.0.0.1",*duel_room->port(),*draft);check(bool(newcomer),"new opponent");
    for(int i=0;i<100&&(!newcomer->greeting()||newcomer->history().empty());++i){check(newcomer->poll()&&fighter->poll()&&duel_room->tick(),"history join pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(newcomer->greeting()&&newcomer->history().size()==1,"new player receives history");
    auto kick=parse_admin("104 3 kick "+std::to_string(newcomer->greeting()->player));
    check(kick&&admin.apply(*duel_room,*kick,stop_requested)==true&&duel_room->reserved()==0&&duel_room->host().arena().vehicles().size()==1,"kick removes without grace");
    auto stop=parse_admin("104 4 stop");check(stop&&admin.apply(*duel_room,*stop,stop_requested)==true&&stop_requested,"local stop");
    std::cerr<<"LAN team fixture\n";
    auto team_room=LanHost::create(cv::play::match_yard(),105,"127.0.0.1",0,false,4,false,Competition::teams,0);
    check(team_room&&team_room->match_phase()==MatchPhase::waiting,"team lobby");
    std::vector<LanClient> team_clients;
    for(unsigned i=0;i<4;++i){
        auto peer=LanClient::connect("127.0.0.1",*team_room->port(),*draft);check(bool(peer),"team peer");team_clients.push_back(std::move(*peer));
    }
    std::set<PlayerId> team_ready;
    for(int i=0;i<200;++i){
        for(auto& peer:team_clients){check(peer.poll(),"team poll");if(peer.roster()&&team_ready.insert(peer.greeting()->player).second)check(peer.vote(true),"team ready");}
        check(team_room->tick(),"team tick");
        if(std::all_of(team_clients.begin(),team_clients.end(),[](const auto& peer){return peer.roster()&&peer.roster()->phase==MatchPhase::running;}))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto& teams=team_clients.front().roster();
    check(teams&&teams->phase==MatchPhase::running&&teams->members.size()==4&&
          team_room->host().arena().allies(teams->members[0].id,teams->members[2].id)&&
          !team_room->host().arena().allies(teams->members[0].id,teams->members[1].id),"four player team assignment");
    for(auto& peer:team_clients)if(peer.greeting()->player==teams->members[1].id||peer.greeting()->player==teams->members[3].id)peer.close();
    for(int i=0;i<100;++i){
        for(auto& peer:team_clients)if(peer.open())check(peer.poll(),"team result poll");
        check(team_room->tick(),"team result tick");
        if(team_room->match_phase()==MatchPhase::first_wins)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(team_room->match_phase()==MatchPhase::first_wins,"team elimination result");
    std::cerr<<"LAN race fixture\n";
    DedicatedConfig race_config;race_config.port=0;race_config.grace_seconds=0;race_config.competition=Competition::race;
    auto race_room=DedicatedRoom::create(race_config,107);
    check(race_room&&race_room->host().port()&&race_room->host().capacity()==2,"dedicated race lobby");
    auto invalid_race=race_config;invalid_race.cooperative=true;
    check(!DedicatedRoom::create(invalid_race,108),"reject mixed race and cargo modes");
    const auto race_port=*race_room->host().port();
    auto armed=cv::engineering::preset("pulse_rover");check(bool(armed),"armed race fixture");
    auto armed_peer=LanClient::connect("127.0.0.1",race_port,*armed);check(bool(armed_peer),"armed race handshake");
    for(unsigned i=0;i<200&&armed_peer->open();++i){
        armed_peer->poll();check(race_room->advance(std::chrono::nanoseconds(8333334)),"armed race refusal pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!armed_peer->open()&&race_room->host().host().arena().vehicles().empty(),"reject armed racer before spawn");
    auto racer1=LanClient::connect("127.0.0.1",race_port,*draft);
    auto racer2=LanClient::connect("127.0.0.1",race_port,*draft);
    check(racer1&&racer2,"race clients");
    bool race_ready1=false,race_ready2=false;
    for(unsigned i=0;i<800;++i){
        check(racer1->poll()&&racer2->poll()&&race_room->advance(std::chrono::nanoseconds(8333334)),"race TLS pump");
        if(racer1->roster()&&!race_ready1){check(racer1->vote(true),"race ready 1");race_ready1=true;}
        if(racer2->roster()&&!race_ready2){check(racer2->vote(true),"race ready 2");race_ready2=true;}
        if(racer1->roster()&&racer2->roster()&&racer1->roster()->phase==MatchPhase::running)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(racer1->roster()&&racer1->roster()->phase==MatchPhase::running&&racer1->roster()->members[0].checkpoints==0,"race starts at zero");
    const auto race_loser=racer2->greeting()->player;
    check(race_room->kick(race_loser),"race removal");
    for(unsigned i=0;i<100;++i){
        check(racer1->poll()&&race_room->advance(std::chrono::nanoseconds(8333334)),"race terminal pump");
        if(racer1->roster()->phase>=MatchPhase::first_wins&&!racer1->history().empty())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(racer1->roster()->phase>=MatchPhase::first_wins&&!racer1->history().empty(),"race forfeit replicated and recorded");
    check(race_room->history_text().find("\"checkpoints\":0")!=std::string::npos&&race_room->history_text().find("\"finish_tick\":0")!=std::string::npos,"dedicated race result export");
    race_room.reset();
    auto service_room=LanHost::create(cv::play::match_yard(),106,"127.0.0.1",0,false,2,false,Competition::service_duel,0);
    check(service_room&&service_room->port(),"service room");
    auto service1=LanClient::connect("127.0.0.1",*service_room->port(),*draft),service2=LanClient::connect("127.0.0.1",*service_room->port(),*draft);
    check(service1&&service2,"service peers");
    bool service_ready1=false,service_ready2=false;
    for(int i=0;i<200;++i){
        check(service1->poll()&&service2->poll()&&service_room->tick(),"service pump");
        if(service1->roster()&&!service_ready1){check(service1->vote(true),"service ready");service_ready1=true;}
        if(service2->roster()&&!service_ready2){check(service2->vote(true),"service ready");service_ready2=true;}
        if(service1->roster()&&service1->roster()->phase==MatchPhase::running)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(service1->roster()&&service1->roster()->members[0].credits==100&&service1->roster()->members[1].credits==100,"initial server credits");
    check(service1->equipment(EquipmentAction::service,0),"service request");
    for(int i=0;i<100&&!service1->receipt();++i){
        check(service1->poll()&&service2->poll()&&service_room->tick(),"service receipt pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(service1->receipt()&&!service1->receipt()->accepted&&service1->roster()->members[0].credits==100,"full health no charge");
    DedicatedConfig dedicated;dedicated.port=0;dedicated.capacity=1;dedicated.grace_seconds=0;
    dedicated.discover=true;check(!DedicatedRoom::create(dedicated,200),"discovery requires LAN opt-in");
    dedicated.discover=false;
    auto headless=DedicatedRoom::create(dedicated,200);check(headless&&headless->host().port(),"headless room");
    auto headless_peer=LanClient::connect("127.0.0.1",*headless->host().port(),*draft);check(bool(headless_peer),"headless client");
    for(int i=0;i<200;++i){
        check(headless_peer->poll()&&headless->advance(std::chrono::nanoseconds(8333334)),"headless fixed step");
        if(headless_peer->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(headless_peer->roster()&&headless->status().find("Players 1/1")!=std::string::npos,"headless status");
    headless->lock(true);check(headless->host().admission_locked(),"headless lock");
    check(headless->kick(headless_peer->greeting()->player)&&headless->host().host().arena().vehicles().empty(),"headless kick");
    check(headless->history_text().empty(),"headless initial history");
    check(headless->advance(std::chrono::seconds(2))&&headless->dropped_ticks()>=232&&headless->long_gaps()==1&&headless->actual_hz()>0,"headless pacing metrics");
    headless.reset();
    for(int i=0;i<30&&headless_peer->open();++i){headless_peer->poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(!headless_peer->open(),"headless destruction closes socket");
    auto authored=cv::play::match_yard();authored.spawn={5,1,5};
    auto authored_json=cv::maps::encode(authored);
    check(authored_json&&dedicated_map(*authored_json,false)&&!dedicated_map(*authored_json,true),"dedicated map validation");
    check(!dedicated_map("{}",false)&&!DedicatedRoom::create(dedicated,201,"","{}"),"reject malformed map");
    auto imported=DedicatedRoom::create(dedicated,202,"",*authored_json);
    check(imported&&imported->status().find("Map imported")!=std::string::npos,"custom headless room");
    auto imported_peer=LanClient::connect("127.0.0.1",*imported->host().port(),*draft);check(bool(imported_peer),"imported peer");
    for(int i=0;i<200;++i){
        check(imported_peer->poll()&&imported->advance(std::chrono::nanoseconds(8333334)),"imported room pump");
        if(imported_peer->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(imported_peer->roster()&&imported_peer->greeting()->map.spawn.x==5,"imported map transmitted");
    dedicated.competition=Competition::duel;
    check(!DedicatedRoom::create(dedicated,203,"",*authored_json),"custom competitive map rejected");
    const std::string invite="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const std::string wrong(64,'f');
    check(valid_room_code("")&&valid_room_code(invite)&&!valid_room_code("short")&&!valid_room_code(std::string(64,'z')),"key bounds");
    auto coded=hello(*draft);check(coded&&decode_hello(*coded),"hello without secret");
    auto protected_room=LanHost::create(cv::play::match_yard(),204,"127.0.0.1",0,false,8,false,Competition::none,0,invite);
    check(protected_room&&protected_room->code_required(),"protected room");
    auto bad_peer=LanClient::connect("127.0.0.1",*protected_room->port(),*draft,wrong);
    check(bool(bad_peer),"wrong code connection");
    for(int i=0;i<80&&bad_peer->open();++i){bad_peer->poll();check(protected_room->tick(),"reject pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(!bad_peer->open()&&protected_room->refused_joins()>=1&&protected_room->host().arena().vehicles().empty(),"wrong code refused before spawn");
    auto private_reply=discovery_reply(DiscoveryInfo{321,204,*protected_room->port(),0,8,false,Competition::none,true});
    check(private_reply&&decode_discovery(*private_reply,true)->code_required,"discovery code flag");
    std::vector<LanClient> load_clients;
    for(unsigned i=0;i<8;++i){
        auto peer=LanClient::connect("127.0.0.1",*protected_room->port(),*draft,invite);check(bool(peer),"load client");
        load_clients.push_back(std::move(*peer));
        for(unsigned wait=0;wait<200&&!load_clients.back().roster();++wait){
            for(auto& c:load_clients){check(c.poll(),"load join poll");if(c.roster()&&wait%6==0)check(c.input({0,0,true}),"load keepalive");}
            check(protected_room->tick(),"load join tick");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(load_clients.back().roster().has_value(),"load client admitted");
    }
    check(protected_room->host().arena().vehicles().size()==8,"eight simultaneous vehicles");
    auto extra=LanClient::connect("127.0.0.1",*protected_room->port(),*draft,invite);check(bool(extra),"extra client");
    for(unsigned step=0;step<1200;++step){
        for(auto& c:load_clients){
            check(c.poll(),"load poll");
            if(step%6==0&&!c.resyncing())check(c.input({0,0,true}),"load input");
        }
        if(extra->open())extra->poll();
        check(protected_room->tick(),"load fixed step");
        if(step==120||step==720)check(load_clients.front().request_full_state(),"load resync");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!extra->open()&&protected_room->refused_joins()>=2,"ninth client refused");
    for(const auto& c:load_clients)check(c.open()&&c.roster()&&c.roster()->players.size()==8&&c.keyframes()>0&&c.authenticated()&&c.wire_rx()>0,"all load clients synchronized");
    if(!protected_room->delta_reuses()||!protected_room->delta_builds()){
        std::cerr<<"delta cache builds="<<protected_room->delta_builds()<<" reuses="<<protected_room->delta_reuses()<<'\n';
    }
    check(protected_room->delta_reuses()>0&&protected_room->delta_builds()>0,"shared delta computations under load");
    check(protected_room->peak_pending()<=max_pending&&protected_room->resyncs()>0&&load_clients.front().recoveries()>=2&&protected_room->wire_tx()>0&&protected_room->wire_rx()>0,"bounded load and resync");
    auto false_pin=Fingerprint{};auto impersonated=LanClient::connect("127.0.0.1",*limited->port(),*draft,"",false_pin);
    check(bool(impersonated),"pin test connect");
    for(int i=0;i<100&&impersonated->open();++i){impersonated->poll();check(limited->tick(),"pin mismatch pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(!impersonated->open()&&!impersonated->greeting(),"wrong certificate pin refused");
    auto raw=TcpSocket::connect("127.0.0.1",*protected_room->port());check(bool(raw),"raw peer");
    const std::array<std::uint8_t,12> plain{1,2,3,4,5,6,7,8,9,10,11,12};
    check(raw->write(plain).status==IoStatus::progress,"raw send");
    for(unsigned i=0;i<20;++i){for(auto& c:load_clients){check(c.poll(),"raw isolation poll");if(i%6==0)check(c.input({0,0,true}),"raw isolation input");}check(protected_room->tick(),"raw isolation tick");}
    check(protected_room->host().arena().vehicles().size()==8,"raw traffic never admitted");
    std::cerr<<"LAN impairment fixture\n";
    // Real TLS sockets with deterministic server-side send backpressure.
    auto impaired=LanHost::create(cv::play::match_yard(),205,"127.0.0.1",0,false,2,false,Competition::none,3600,invite);
    check(bool(impaired),"impairment room");
    auto slow=LanClient::connect("127.0.0.1",*impaired->port(),*draft,invite);
    auto healthy=LanClient::connect("127.0.0.1",*impaired->port(),*draft,invite);
    check(slow&&healthy,"impairment peers");
    for(unsigned i=0;i<200;++i){
        check(slow->poll()&&healthy->poll()&&impaired->tick(),"impairment handshake");
        if(slow->roster()&&healthy->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(slow->roster()&&healthy->roster(),"impairment initial state");
    const auto slow_id=slow->greeting()->player;
    const auto healthy_id=healthy->greeting()->player;
    const auto token=slow->greeting()->token;
    const auto before_healthy=healthy->roster()->tick;
    check(impaired->test_send_budget(slow_id,0),"block one peer TX");
    for(unsigned i=0;i<72;++i){
        check(slow->poll()&&healthy->poll(),"short outage peers");
        if(i%6==0){check(slow->input({0,0,true})&&healthy->input({0,0,true}),"short outage input");}
        check(impaired->tick(),"short outage tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(impaired->peer_snapshot_interval(slow_id)==24&&impaired->peer_snapshot_interval(healthy_id)==6&&impaired->adaptive_skips()>0,"per-peer throttle isolation");
    const auto slow_status=impaired->diagnostic_text();
    check(slow_status.find("#"+std::to_string(slow_id)+" | 5 Hz")!=std::string::npos&&slow_status.find("#"+std::to_string(healthy_id)+" | 20 Hz")!=std::string::npos&&slow_status.find(invite)==std::string::npos,"per-peer diagnostic without invite");
    check(healthy->roster()->tick>=before_healthy+48&&slow->open(),"healthy peer progresses during outage");
    check(impaired->test_send_budget(slow_id,65536),"restore peer TX");
    for(unsigned i=0;i<180;++i){
        check(slow->poll()&&healthy->poll(),"drain outage");
        if(i%6==0){if(!slow->resyncing())check(slow->input({0,0,true}),"recover slow input");check(healthy->input({0,0,true}),"healthy input");}
        check(impaired->tick(),"drain outage tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(impaired->peer_snapshot_interval(slow_id)==6&&slow->roster()->tick+24>=impaired->host().tick(),"short outage recovery");
    check(impaired->test_send_budget(slow_id,0),"long outage TX");
    for(unsigned i=0;i<280;++i){
        check(healthy->poll(),"healthy peer during prolonged outage");
        if(i%6==0)check(healthy->input({0,0,true}),"healthy keepalive");
        if(slow->open())slow->poll();
        check(impaired->tick(),"prolonged outage tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(impaired->slow_disconnects()>0&&impaired->reserved()==1&&impaired->host().arena().vehicle(slow_id),"slow disconnect reserves vehicle");
    slow->close();
    auto resume_wire=TcpSocket::connect("127.0.0.1",*impaired->port());check(bool(resume_wire),"resume dial");
    auto resumed=LanClient::resume_socket(std::move(*resume_wire),205,token,invite);check(bool(resumed),"PSK resume");
    for(unsigned i=0;i<200;++i){
        check(resumed->poll()&&healthy->poll(),"resume pump");
        if(i%6==0)check(healthy->input({0,0,true}),"resume healthy keepalive");
        check(impaired->tick(),"resume room tick");
        if(resumed->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(resumed->roster()&&resumed->greeting()->player==slow_id&&resumed->authenticated()&&impaired->reserved()==0,"secure session identity restored");
    check(healthy->greeting()->player==healthy_id&&healthy->open()&&impaired->peak_pending()<=max_pending,"bounded isolated recovery");
    check(impaired->admitted()==2&&impaired->resumed()==1&&impaired->expired()==0,"session counters after resume");
    check(impaired->kick(slow_id)&&impaired->kicked()==1&&!impaired->host().arena().vehicle(slow_id),"kick releases resumed vehicle");
    // Churn on one persistent room: fresh joins, reservation expiry, stale
    // token rejection and cleanup while a second player remains connected.
    auto churn=LanHost::create(cv::play::match_yard(),206,"127.0.0.1",0,false,2,false,Competition::none,24,invite);
    check(bool(churn),"churn server");
    auto anchor=LanClient::connect("127.0.0.1",*churn->port(),*draft,invite);check(bool(anchor),"churn anchor");
    for(unsigned i=0;i<200;++i){
        check(anchor->poll()&&churn->tick(),"anchor join");
        if(anchor->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(anchor->roster().has_value(),"anchor state");
    const auto anchor_id=anchor->greeting()->player;
    PlayerId previous_id=anchor_id;
    for(unsigned cycle=0;cycle<16;++cycle){
        auto visiting=LanClient::connect("127.0.0.1",*churn->port(),*draft,invite);check(bool(visiting),"churn join");
        for(unsigned i=0;i<200;++i){
            check(anchor->poll()&&visiting->poll(),"churn peers");
            if(i%6==0)check(anchor->input({0,0,true}),"anchor keepalive");
            check(churn->tick(),"churn join tick");
            if(!churn->resources_consistent()){
                std::cerr<<"churn cycle "<<cycle<<" tick "<<churn->host().tick()<<"\n"<<churn->diagnostic_text()<<'\n';
            }
            check(churn->resources_consistent(),"churn join invariant");
            if(visiting->roster())break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(visiting->roster()&&visiting->greeting()->player>previous_id,"fresh monotonic ID");
        previous_id=visiting->greeting()->player;
        const auto old_token=visiting->greeting()->token;
        visiting->close();
        for(unsigned i=0;i<240;++i){
            check(anchor->poll(),"anchor during expiry");
            if(i%6==0)check(anchor->input({0,0,true}),"anchor expiry keepalive");
            check(churn->tick()&&churn->resources_consistent(),"expiry invariant");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        const auto usage=churn->resources();
        check(usage.sockets==1&&usage.players==1&&usage.designs==0&&usage.reservations==0&&usage.baselines<=1&&usage.baseline_bytes<=max_snapshot,"expired session releases resources");
        check(usage.tx_bytes<=max_pending+tls_chunk+tls_buffer&&usage.rx_bytes<=max_pending+tls_buffer+tls_chunk,"bounded live buffers");
        if(cycle%4==0){
            auto socket=TcpSocket::connect("127.0.0.1",*churn->port());check(bool(socket),"expired token dial");
            auto replay=LanClient::resume_socket(std::move(*socket),206,old_token,invite);check(bool(replay),"expired token attempt");
            for(unsigned i=0;i<100&&replay->open();++i){
                replay->poll();check(anchor->poll(),"anchor during stale token");
                if(i%6==0)check(anchor->input({0,0,true}),"anchor replay keepalive");
                check(churn->tick()&&churn->resources_consistent(),"stale token invariant");
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            check(!replay->open()&&!replay->greeting(),"expired token rejected");
        }
    }
    check(churn->admitted()==17&&churn->expired()==16&&churn->resumed()==0&&churn->host().tick()>=3840&&anchor->greeting()->player==anchor_id,"persistent room churn counters");
    check(churn->resources_consistent()&&churn->host().arena().vehicles().size()==1,"persistent anchor intact");
    anchor->close();
    for(unsigned i=0;i<100;++i){
        check(churn->tick()&&churn->resources_consistent(),"final cleanup");
        if(churn->connections()==0&&churn->reserved()==0)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto empty=churn->resources();
    check(!empty.sockets&&!empty.players&&!empty.designs&&!empty.reservations&&!empty.baselines&&!empty.tx_bytes&&!empty.rx_bytes,"empty room releases all tracked network resources");
    // A real TLS peer presenting the wrong resume token must not publish
    // any greeting or establish a replica, even with the correct shared PSK.
    auto fake_listener=TcpSocket::listen("127.0.0.1",0);check(bool(fake_listener),"resume validation listener");
    auto fake_dial=TcpSocket::connect("127.0.0.1",*fake_listener->port());check(bool(fake_dial),"resume validation dial");
    auto fake_client=LanClient::resume_socket(std::move(*fake_dial),207,ResumeToken{1,2},invite);
    check(bool(fake_client),"resume validation client");
    std::optional<TcpSocket> fake_wire;
    for(unsigned i=0;i<100&&!fake_wire;++i){fake_wire=fake_listener->accept();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(bool(fake_wire),"resume validation accept");
    auto fake_tls=TlsContext::create(true,invite);check(bool(fake_tls),"resume validation TLS");
    FramedSocket fake_server(std::move(*fake_wire),fake_tls,true);
    auto fake_map=cv::maps::encode(cv::play::match_yard());check(bool(fake_map),"resume validation map");
    auto mismatched=welcome(207,0,1,*fake_map,ResumeToken{3,4});
    check(mismatched&&fake_server.queue(*mismatched),"mismatched welcome queued");
    for(unsigned i=0;i<200&&fake_client->open();++i){
        fake_client->poll();if(fake_server.open())fake_server.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!fake_client->open()&&!fake_client->greeting()&&!fake_client->replica()&&fake_client->pending_bytes()==0,"reject mismatched resume before publication");
    fake_server.close();check(!fake_server.open()&&!fake_server.secure()&&fake_server.pending()==0&&fake_server.buffered_receive()==0,"closed TLS frees buffered state");
    std::cerr<<"LAN transport assertions passed; releasing fixtures\n";
    return 0;
}
#include "lan_shared_editor_tests.h"
int main(int argc,char** argv){
    // Separate stack-heavy integration scenarios from the broad regression.
    if(argc==2&&std::string_view(argv[1])=="--staged-join"){
        std::cerr<<"LAN staged join start\n";staged_join_test();return 0;
    }
    if(argc==2&&std::string_view(argv[1])=="--highland"){
        SocketRuntime sockets;check(sockets.ready(),"Highland socket runtime");
        const auto draft=cv::engineering::preset("rover");check(bool(draft),"Highland draft");
        std::cerr<<"LAN Highland start\n";highland_lan_test(*draft);return 0;
    }
    if(argc==2&&std::string_view(argv[1])=="--coop-logistics")return coop_logistics_test();
    if(argc==2&&std::string_view(argv[1])=="--sandbox-dedicated")return dedicated_sandbox_test();
    if(argc==2&&std::string_view(argv[1])=="--sandbox-host")return sandbox_host_test();
    if(argc==2&&std::string_view(argv[1])=="--sandbox-guest")return sandbox_guest_test();
    if(argc==2&&std::string_view(argv[1])=="--shared-editor")return shared_editor_test();
    if(argc==2&&std::string_view(argv[1])=="--editor-checkpoint")return editor_checkpoint_test();
    if(argc==2&&std::string_view(argv[1])=="--capture")return capture_test(false);
    if(argc==2&&std::string_view(argv[1])=="--dedicated-capture")return capture_test(true);
    if(argc==2&&std::string_view(argv[1])=="--race-objectives")return objective_test(true);
    if(argc==2&&std::string_view(argv[1])=="--slalom-objectives")return objective_test(true,true);
    if(argc==2&&std::string_view(argv[1])=="--dedicated-slalom")return objective_test(true,true,true);
    if(argc==2&&std::string_view(argv[1])=="--capture-objectives")return objective_test(false);
    if(argc!=1)return 2;
    const auto result=regression_test();
    std::cout<<"bounded TLS TCP frames, loopback and LAN play passed\n";
    return result;
}
