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
static int capture_test(bool dedicated){
    SocketRuntime sockets;check(sockets.ready(),"capture socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"capture draft");
    std::cerr<<"capture fixture start\n";
    std::optional<LanHost> capture_room;
    std::unique_ptr<DedicatedRoom> dedicated_room;
    if(dedicated){
        DedicatedConfig config;config.port=0;config.capacity=1;config.grace_seconds=0;config.competition=Competition::capture;
        auto invalid=config;invalid.cooperative=true;
        check(!DedicatedRoom::create(invalid,109),"reject mixed capture and cargo");
        const auto map=cv::maps::encode(cv::play::match_yard());
        check(map&&!DedicatedRoom::create(config,109,"",*map),"reject custom competitive map");
        dedicated_room=DedicatedRoom::create(config,109);
        check(dedicated_room&&dedicated_room->host().capacity()==4&&dedicated_room->host().port(),"dedicated capture lobby");
        check(dedicated_room->status().find("Mode capture 2x2")!=std::string::npos,"dedicated capture mode status");
    }else{
        capture_room=LanHost::create(cv::play::match_yard(),109,"127.0.0.1",0,false,4,false,Competition::capture,0);
        check(capture_room&&capture_room->port(),"capture lobby");
    }
    const auto& room=dedicated?dedicated_room->host():*capture_room;
    const auto step=[&]{return dedicated?dedicated_room->advance(std::chrono::nanoseconds(8333334)):capture_room->tick();};
    const auto kick=[&](PlayerId id){return dedicated?dedicated_room->kick(id):capture_room->kick(id);};
    auto discovery=discovery_reply(DiscoveryInfo{321,room.epoch(),*room.port(),0,4,false,Competition::capture,false});
    check(discovery&&decode_discovery(*discovery,true)&&decode_discovery(*discovery,true)->competition==Competition::capture,"capture discovery roundtrip");
    std::vector<LanClient> capture_clients;
    for(unsigned i=0;i<4;++i){
        auto peer=LanClient::connect("127.0.0.1",*room.port(),*draft);check(bool(peer),"capture peer");capture_clients.push_back(std::move(*peer));
    }
    std::set<PlayerId> capture_ready;
    for(unsigned i=0;i<200;++i){
        for(auto& peer:capture_clients){check(peer.poll(),"capture poll");if(peer.roster()&&capture_ready.insert(peer.greeting()->player).second)check(peer.vote(true),"capture ready");}
        check(step(),"capture tick");
        if(std::all_of(capture_clients.begin(),capture_clients.end(),[](const auto& peer){return peer.roster()&&peer.roster()->phase==MatchPhase::running;}))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto capture_roster=capture_clients.front().roster();
    check(capture_roster&&capture_roster->phase==MatchPhase::running&&capture_roster->competition==Competition::capture&&capture_roster->capture==CaptureState{},"capture begins unclaimed");
    std::cerr<<"capture lobby running\n";
    const auto enemy1=capture_roster->members[1].id,enemy2=capture_roster->members[3].id;
    check(kick(enemy1)&&kick(enemy2),"capture team removal");
    for(unsigned i=0;i<100&&room.match_phase()==MatchPhase::running;++i){
        for(auto& peer:capture_clients)if(peer.greeting()->player!=enemy1&&peer.greeting()->player!=enemy2)check(peer.poll(),"capture result poll");
        check(step(),"capture result tick");
    }
    check(room.match_phase()==MatchPhase::first_wins&&room.history().size()==1,"capture elimination result");
    if(dedicated){
        check(dedicated_room->history_text().find("\"capture_first\":0")!=std::string::npos&&dedicated_room->history_text().find("\"capture_second\":0")!=std::string::npos,"dedicated capture result export");
        check(dedicated_room->status().find("Control ticks 0 : 0")!=std::string::npos,"dedicated capture score diagnostics");
    }
    for(unsigned i=0;i<100;++i){
        for(auto& peer:capture_clients)if(peer.greeting()->player!=enemy1&&peer.greeting()->player!=enemy2)check(peer.poll(),"capture final result poll");
        check(step(),"capture final publication");
        if(std::all_of(capture_clients.begin(),capture_clients.end(),[&](const auto& peer){
            const auto id=peer.greeting()->player;return id==enemy1||id==enemy2||(!peer.history().empty()&&peer.roster()&&peer.roster()->phase==MatchPhase::first_wins);
        }))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    for(const auto& peer:capture_clients)if(peer.greeting()->player!=enemy1&&peer.greeting()->player!=enemy2)
        check(!peer.history().empty()&&peer.roster()&&peer.roster()->phase==MatchPhase::first_wins&&peer.history().back().capture==room.capture_state(),"capture final state and history agree");
    // Close clients before destroying the room and socket runtime.
    for(auto& peer:capture_clients)peer.close();
    capture_clients.clear();
    capture_room.reset();dedicated_room.reset();
    std::cerr<<"capture fixtures released\n";
    return 0;
}
static int objective_test(bool race,bool slalom=false,bool dedicated=false){
    SocketRuntime sockets;check(sockets.ready(),"objective socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"objective draft");
    const std::string invite="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const auto mode=slalom?Competition::slalom:race?Competition::race:Competition::capture;
    std::optional<LanHost> local;
    std::unique_ptr<DedicatedRoom> server;
    if(dedicated){
        DedicatedConfig config;config.port=0;config.capacity=8;config.grace_seconds=3;config.competition=mode;config.code=invite;
        auto invalid=config;invalid.cooperative=true;
        check(!DedicatedRoom::create(invalid,110),"dedicated objective rejects mixed mode");
        auto map=cv::maps::encode(cv::play::match_yard());
        check(map&&!DedicatedRoom::create(config,110,"",*map),"dedicated objective rejects custom arena");
        server=DedicatedRoom::create(config,110);
        check(server&&server->host().capacity()==match_capacity(mode),"dedicated objective capacity");
        check(server->status().find("Mode slalom race")!=std::string::npos,"dedicated slalom mode");
    }else{
        local=LanHost::create(cv::play::match_yard(),110,"127.0.0.1",0,false,match_capacity(mode),false,mode,360,invite);
        check(bool(local),"objective room");
    }
    const auto* room=dedicated?&server->host():&*local;
    check(bool(room->port()),"objective room port");
    const auto port=*room->port();
    std::vector<LanClient> peers;peers.reserve(match_capacity(mode));
    for(unsigned i=0;i<match_capacity(mode);++i){
        auto client=LanClient::connect("127.0.0.1",port,*draft,invite);
        check(bool(client),"objective connect");peers.push_back(std::move(*client));
    }
    const auto tick=[&]{
        for(auto& peer:peers)if(peer.open()){check(peer.poll(),"objective poll");if(peer.roster())check(peer.input({0,0,true}),"objective keepalive drive");}
        check(dedicated?server->advance(std::chrono::nanoseconds(8333334)):local->tick(),"objective tick");
    };
    const auto until=[&](auto done){
        for(unsigned i=0;i<800;++i){tick();if(done())return true;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        return false;
    };
    std::set<PlayerId> ready;
    check(until([&]{
        for(auto& peer:peers)if(peer.roster()&&ready.insert(peer.greeting()->player).second)check(peer.vote(true),"objective ready");
        return std::all_of(peers.begin(),peers.end(),[&](const auto& p){return p.roster()&&(race?p.roster()->countdown>0:p.roster()->phase==MatchPhase::running);});
    }),"objective ready phase");
    if(race){
        check(room->match_phase()==MatchPhase::waiting&&room->countdown()>0&&room->match_elapsed()==0,"race countdown excludes elapsed");
        const auto id=peers.front().greeting()->player;
        check(peers.front().input({1,0,false}),"prestart throttle");
        tick();
        const auto drive=room->host().effective_drive(id);
        check(drive&&drive->throttle==0,"prestart throttle inhibited");
        check(peers.front().vote(false),"cancel race countdown");
        check(until([&]{return room->countdown()==0&&peers.front().roster()->countdown==0;}),"countdown canceled");
        check(room->match_phase()==MatchPhase::waiting&&room->match_elapsed()==0,"cancel leaves lobby");
        check(peers.front().vote(true),"restart race countdown");
        check(until([&]{return room->countdown()>0;}),"countdown restarts");
        const auto begin=room->host().tick();
        const auto remaining=room->countdown();
        check(until([&]{return room->match_phase()==MatchPhase::running;}),"countdown reaches start");
        check(room->host().tick()-begin==remaining&&room->match_elapsed()==1,"exact server start tick");
        check(until([&]{return std::all_of(peers.begin(),peers.end(),[](const auto& p){return p.roster()&&p.roster()->phase==MatchPhase::running&&p.roster()->countdown==0;});}),"running replicated");
    }
    const auto initial=*peers.front().roster();
    const auto first=initial.members[0].id,second=initial.members[1].id;
    const auto find_peer=[&](PlayerId id)->LanClient&{
        auto it=std::find_if(peers.begin(),peers.end(),[&](const auto& peer){return peer.greeting()&&peer.greeting()->player==id;});
        check(it!=peers.end(),"objective player identity");return *it;
    };
    auto& player=find_peer(first);auto& observer=find_peer(second);
    // The only injected input is server-side fixture placement, never score or result.
    const auto place=[&](PlayerId id,double x,double z,double speed=0){
        const auto* vehicle=room->host().arena().vehicle(id);check(vehicle!=nullptr,"objective vehicle");
        const Vec3 center{x,vehicle->body().pose().center.y,z};
        check(dedicated?server->test_place(id,center,{0,0,speed}):local->test_place(id,center,{0,0,speed}),"objective physical fixture");
    };
    const auto rejoin=[&](LanClient& peer,PlayerId id,ResumeToken token){
        auto socket=TcpSocket::connect("127.0.0.1",port);check(bool(socket),"objective reconnect socket");
        auto resumed=LanClient::resume_socket(std::move(*socket),room->epoch(),token,invite);
        check(bool(resumed),"objective reconnect TLS");peer=std::move(*resumed);
        check(until([&]{return peer.roster()&&peer.greeting()->player==id&&room->reserved()==0;}),"objective identity resumed");
    };
    if(slalom){
        const auto last=race_gate(mode,gate_count(mode)-1);place(first,last.x,last.z-0.01,12);
        for(unsigned i=0;i<8;++i)tick();
        check(observer.roster()->members[0].checkpoints==0,"slalom rejects skipped finish");
        for(unsigned i=0;i<gate_count(mode);++i){
            const auto gate=race_gate(mode,i);place(first,gate.x,gate.z-0.01,12);
            check(until([&]{return observer.roster()->members[0].checkpoints==i+1;}),"slalom ordered physical gate");
        }
        check(until([&]{return !observer.history().empty()&&observer.roster()->phase==MatchPhase::first_wins;}),"slalom finish replicated");
        check(observer.history().back().members[0].checkpoints==slalom_checkpoints,"slalom history complete");
        if(dedicated){
            check(server->history_text().find("\"checkpoints\":5")!=std::string::npos,"dedicated slalom result export");
            check(server->status().find("gates 5/5")!=std::string::npos,"dedicated slalom progress");
        }
    }else if(race){
        place(first,-8,22.99,12);
        for(unsigned i=0;i<8;++i)tick();
        check(observer.roster()->members[0].checkpoints==0,"server rejects skipped finish");
        place(first,-8,-8.01,12);
        check(until([&]{return observer.roster()->members[0].checkpoints==1;}),"server records first gate");
        const auto token=player.greeting()->token;player.close();
        check(until([&]{return room->reserved()==1;}),"race reservation");
        place(first,-8,6.99,12);
        for(unsigned i=0;i<12;++i)tick();
        check(observer.roster()->members[0].checkpoints==1,"detached racer cannot score");
        rejoin(player,first,token);
        place(first,-8,6.99,12);
        check(until([&]{return observer.roster()->members[0].checkpoints==2;}),"resumed racer progresses");
        place(first,-8,22.99,12);
        check(until([&]{return !observer.history().empty()&&observer.roster()->phase==MatchPhase::first_wins;}),"physical gate finish replicated");
        const auto result=observer.history().back();
        check(result.members[0].checkpoints==race_checkpoints&&result.members[0].finish_tick>0&&result.members[1].checkpoints==0,"authoritative race history");
    }else{
        place(first,-3.5,0);tick();
        check(room->capture_state().first>0&&room->capture_state().occupancy==1,"physical exclusive control scores");
        place(second,3.5,0);tick();
        check(room->capture_state().occupancy==3,"both teams contest");
        const auto contested=room->capture_state();
        for(unsigned i=0;i<6;++i)tick();
        check(room->capture_state()==contested,"contested ticks freeze score");
        const auto token=observer.greeting()->token;observer.close();
        check(until([&]{return room->reserved()==1;}),"capture reservation");
        check(room->capture_state().occupancy==1&&room->capture_state().first>contested.first,"detached vehicle cannot contest");
        rejoin(observer,second,token);
        check(room->capture_state().occupancy==3,"resumed player contests again");
        place(first,-10,-12);tick();
        check(room->capture_state().occupancy==2&&room->capture_state().second>contested.second,"opposing team gains control");
        check(until([&]{return player.roster()->capture.second>contested.second&&player.roster()->capture.occupancy==2;}),"capture progress replicated");
        place(second,10,12);tick();
        const auto empty=room->capture_state();check(empty.occupancy==0,"empty zone");
        for(unsigned i=0;i<6;++i)tick();
        check(room->capture_state()==empty,"empty ticks freeze score");
        place(first,-20,0);place(second,20,0);tick();
        const auto parallel=room->capture_state();
        check(parallel.zone(0)==0&&parallel.zone(1)==1&&parallel.zone(2)==2&&parallel.first==empty.first+1&&parallel.second==empty.second+1,"opposite side zones score simultaneously");
        const auto ally=initial.members[2].id;
        place(ally,0,0);tick();
        const auto triple=room->capture_state();
        check(triple.zone(0)==1&&triple.first==parallel.first+2&&triple.second==parallel.second+1,"two controlled zones double score");
        check(until([&]{return player.roster()->capture.zone(0)==1&&player.roster()->capture.zone(1)==1&&player.roster()->capture.zone(2)==2;}),"three zone state replicated");
    }
    for(auto& peer:peers)peer.close();
    peers.clear();local.reset();server.reset();
    std::cerr<<"objective physical fixtures passed\n";return 0;
}
static void staged_join_test(){
    SocketRuntime runtime;check(runtime.ready(),"staged join runtime");
    const std::string code(64,'a');
    auto host=LanHost::create(cv::play::match_yard(),992,"127.0.0.1",0,false,8,false,Competition::none,0,code);
    check(host&&host->port(),"staged join host");
    check(host->local_invitation_code()==code,"private host invitation key preserved");
    DedicatedConfig config;config.port=0;config.code=code;
    auto local_only=DedicatedRoom::create(config,993);
    check(local_only&&!local_only->invitation(),"loopback-only dedicated invitation refused");
    config.lan=true;
    auto dedicated=DedicatedRoom::create(config,994);
    check(dedicated&&dedicated->host().port()&&dedicated->invitation()==std::to_string(*dedicated->host().port())+"\n"+code,"dedicated invitation actual port and key");
    dedicated->lock(true);check(!dedicated->invitation(),"locked dedicated room invitation refused");
    dedicated->lock(false);check(dedicated->invitation().has_value(),"unlock dedicated invitation");
    auto board=cv::editor::Workbench::create();check(bool(board),"staged join board");
    check(board->command("edit")=="OK EDIT","staged editor");
    const auto revision=board->terrain_revision();
    const auto payload="[\"127.0.0.1\","+std::to_string(*host->port())+",\""+code+"\"]";
    check(board->command("lan_join_begin","[\"not-an-ip\",27851,\"\"]")=="LAN join failed: invalid IPv4 address","invalid address");
    check(board->command("lan_join_commit")=="LAN join not ready","premature commit rejected");
    check(board->command("lan_join_begin",payload)=="LAN JOIN TCP","nonblocking begin");
    check(board->command("lan_join_begin",payload)=="LAN join already pending","duplicate join rejected");
    check(board->command("play")=="LAN join already pending"&&board->editing(),"editor remains active");
    check(board->command("lan_join_cancel")=="LAN join cancelled","cancel TCP");
    check(board->command("lan_join_poll")=="LAN join not pending"&&board->terrain_revision()==revision,"cancel preserves draft");
    check(board->command("lan_join_begin",payload)=="LAN JOIN TCP","restart");
    board->suspend_network();
    check(board->command("lan_join_poll")=="LAN join not pending"&&board->editing(),"pause cancels pending join");
    check(board->command("lan_join_begin",payload)=="LAN JOIN TCP","retry after pause");
    std::string result;
    for(int i=0;i<600;++i){
        check(host->tick(),"host tick during staged join");
        result=board->command("lan_join_poll");
        check(board->editing()&&board->terrain_revision()==revision,"no mode switch during admission");
        check(board->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"editor keeps rendering during join");
        if(result=="LAN JOIN READY"||!result.starts_with("LAN JOIN "))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(result=="LAN JOIN READY","authenticated world snapshot ready");
    check(board->command("lan_join_commit")=="OK PLAY"&&!board->editing()&&board->lan()&&board->lan()->connected()&&board->lan()->authenticated(),"commit validated admission");
    check(!board->lan()->controls_armed(),"neutral input required at commit");
    check(board->command("lan_join_cancel")=="OK EDIT"&&board->editing()&&!board->lan(),"pause-race rollback");
    auto silent=TcpSocket::listen("127.0.0.1",0);check(bool(silent),"silent TCP listener");
    const auto silent_port=silent->port();check(bool(silent_port),"silent TCP port");
    const auto silent_payload="[\"127.0.0.1\","+std::to_string(*silent_port)+",\"\"]";
    check(board->command("lan_join_begin",silent_payload)=="LAN JOIN TCP","silent begin");
    for(int i=0;i<100;++i){
        result=board->command("lan_join_poll");if(result!="LAN JOIN TCP")break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(result=="LAN JOIN TLS","TCP established without TLS");
    check(board->command("lan_join_poll")=="LAN JOIN TLS","silent handshake polling does not commit");
    check(board->command("lan_join_cancel")=="LAN join cancelled"&&board->editing(),"TLS cancellation");
    silent.reset();
    result=board->command("lan_join_begin",silent_payload);
    const auto closed_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(6);
    while(result=="LAN JOIN TCP"&&std::chrono::steady_clock::now()<closed_deadline){
        result=board->command("lan_join_poll");
        if(result=="LAN JOIN TCP")std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    // Closed-port notification may arrive after retransmits on Windows.
    // Test the exact OS classification separately from timing.
#ifdef _WIN32
    check(std::string_view(tcp_connect_failure(WSAECONNREFUSED))=="TCP refused","Windows refusal classification");
#else
    check(std::string_view(tcp_connect_failure(ECONNREFUSED))=="TCP refused","POSIX refusal classification");
#endif
    check((result=="LAN join failed: TCP refused"||result=="LAN join failed: TCP timeout"||result=="LAN join failed: TCP connect"||result=="LAN join failed: TCP reset")&&board->editing(),"closed local port rejected before admission");
    // A wrong PSK must never activate the play scene, regardless of which TLS
    // or transport close the peer reports first.
    const std::string wrong(64,'b');
    const auto wrong_payload="[\"127.0.0.1\","+std::to_string(*host->port())+",\""+wrong+"\"]";
    check(board->command("lan_join_begin",wrong_payload)=="LAN JOIN TCP","wrong key begins");
    for(int i=0;i<600;++i){
        check(host->tick(),"host tick during bad key");
        result=board->command("lan_join_poll");
        check(board->editing(),"bad key never switches scene");
        if(!result.starts_with("LAN JOIN "))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(result.starts_with("LAN join failed:")&&board->command("lan_join_commit")=="LAN join not ready","wrong key rejected");
}
static int sandbox_host_test(){
    SocketRuntime sockets;check(sockets.ready(),"sandbox socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"sandbox draft");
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
    {
        const auto player=first->greeting()->player;
        const auto center=limited->host().arena().vehicle(player)->body().pose().center;
        check(limited->test_place(player,center),"stationary placement fixture");
        check(limited->sandbox_command(0,"lan_sandbox_spawn","crate")=="Only the connected room host can build","unbound operator refused");
        check(limited->sandbox_command(player,"lan_sandbox_spawn","crate:front:10:0")=="Temporary object placed","authoritative dynamic prop");
        check(limited->host().arena().world().body(900000)!=nullptr,"server owns new prop");
        check(limited->sandbox_command(player,"lan_sandbox_spawn","crate:front:10:0")=="Placement blocked; move vehicle","overlap refused");
        check(limited->sandbox_command(player,"lan_sandbox_spawn","platform_lift:right:10:0")=="Temporary object placed","authoritative lift");
        auto visible=[&](BodyId id){
            return first->replica()&&first->replica()->current()&&std::any_of(first->replica()->current()->scene.instances.begin(),
                first->replica()->current()->scene.instances.end(),[&](const auto& i){return i.key.player==0&&i.key.id==id;});
        };
        for(unsigned i=0;i<120&&(!visible(900000)||!visible(900001));++i){
            check(first->poll()&&limited->tick(),"network prop snapshot pump");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(visible(900000)&&visible(900001),"new objects replicated through existing snapshot");
        check(limited->test_place(player,center),"stationary bridge fixture");
        check(limited->sandbox_command(player,"lan_sandbox_spawn","bridge_short:back:15:0")=="Temporary object placed","authoritative articulated bridge");
        check(limited->host().arena().world().body(900002)&&limited->host().arena().world().body(900005),"four physical deck sections");
        auto bridge_visible=[&]{
            return visible(900002)&&visible(900003)&&visible(900004)&&visible(900005)&&
                first->replica()->current()->scene.ropes.size()>=10;
        };
        for(unsigned i=0;i<120&&!bridge_visible();++i){
            check(first->poll()&&limited->tick(),"bridge network snapshot pump");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(bridge_visible(),"bridge sections and cables replicated");
        const auto prefix=std::string("SANDBOX MAP JSON\n");
        auto exported=limited->sandbox_command(player,"lan_live_map_export");
        cv::maps::Definition built;
        check(exported.starts_with(prefix)&&cv::maps::decode(std::string_view(exported).substr(prefix.size()),built)&&
              built.objects.size()==custom.objects.size()+2&&built.bridges.size()==1&&built.bridges.front().first_id==900002&&
              cv::physics::Arena::create(built).has_value(),"retained layout export is reusable");
        check(limited->sandbox_command(player,"lan_sandbox_remove")=="Temporary object removed","remove whole bridge");
        check(!limited->host().arena().world().body(900002)&&!limited->host().arena().world().body(900005),"all bridge bodies removed");
        check(limited->sandbox_command(player,"lan_sandbox_remove")=="Temporary object removed","remove last lift");
        check(limited->sandbox_command(player,"lan_sandbox_clear")=="Temporary objects cleared","clear remaining props");
        for(unsigned i=0;i<120&&(visible(900000)||visible(900001)||visible(900002)||visible(900005));++i){
            check(first->poll()&&limited->tick(),"network removal snapshot pump");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(!visible(900000)&&!visible(900001)&&!visible(900002)&&!visible(900005)&&limited->host().arena().world().obstacles().contains(1000),"removal replicated; original map preserved");
        auto original=cv::maps::encode(custom);
        check(original&&limited->sandbox_command(player,"lan_live_map_export")==prefix+*original,"removed objects excluded from export");
    }
    return 0;
}
static int sandbox_guest_test(){
    SocketRuntime sockets;check(sockets.ready(),"guest sandbox socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"guest sandbox draft");
    {
        auto room=LanHost::create(cv::play::match_yard(),444,"127.0.0.1",0,false,2);
        check(room&&room->port(),"guest construction room");
        auto owner=LanClient::connect("127.0.0.1",*room->port(),*draft);
        auto builder=LanClient::connect("127.0.0.1",*room->port(),*draft);
        check(owner&&builder,"construction participants");
        const auto pump=[&]{check(owner->poll()&&builder->poll()&&room->tick(),"construction pump");};
        for(unsigned i=0;i<200&&(!owner->roster()||!builder->roster());++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(owner->roster()&&builder->roster()&&!builder->guest_build_allowed()&&!builder->request_build("crate"),"default deny");
        const auto host_id=owner->greeting()->player,guest_id=builder->greeting()->player;
        check(room->set_player_build(host_id,guest_id,true)&&!room->set_guest_build(guest_id,false),"only registered operator can alter policy");
        check(!room->guest_build_allowed()&&room->guest_build_allowed(guest_id)&&!room->guest_build_allowed(host_id),"individual grant independent of default");
        check(!room->set_player_build(host_id,999999,true)&&!room->set_player_build(host_id,host_id,true),"reject unknown and self target");
        for(unsigned i=0;i<120&&!builder->guest_build_allowed();++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(builder->guest_build_allowed(),"grant delivered");
        const auto center=room->host().arena().vehicle(guest_id)->body().pose().center;
        check(room->test_place(guest_id,center)&&builder->request_build("crate:front:10:0")&&!builder->request_build("crate"),"one outstanding build request");
        for(unsigned i=0;i<120&&builder->build_status()==1;++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(builder->build_status()==2&&room->host().arena().world().body(900000),"server accepted guest placement");
        check(room->layout_revision()==2&&builder->layout_revision()==2,"accepted construction increments revision");
        check(builder->request_layout(),"guest requests constructed layout");
        for(unsigned i=0;i<120&&builder->layout_pending();++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        const auto prefix=std::string("SANDBOX MAP JSON\n");
        check(builder->constructed_layout()&&room->sandbox_command(host_id,"lan_live_map_export")==prefix+*builder->constructed_layout(),"guest and host export identical retained layout");
        check(builder->request_build("crate:back:10:0")&&room->set_player_build(host_id,guest_id,false),"revoke queued placement");
        for(unsigned i=0;i<120&&(builder->guest_build_allowed()||builder->build_status()==1);++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(!builder->guest_build_allowed()&&builder->build_status()==3&&!room->host().arena().world().body(900001),"revocation enforced before mutation");
        check(room->sandbox_command(host_id,"lan_sandbox_clear")=="Temporary objects cleared"&&room->layout_revision()==3,"clear advances layout revision");
        for(unsigned i=0;i<120&&builder->layout_revision()!=3;++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(builder->layout_revision()==3&&!builder->constructed_layout(),"stale guest map invalidated");
        check(room->sandbox_command(host_id,"lan_sandbox_clear")=="No temporary objects"&&room->layout_revision()==3,"no-op preserves revision");
        check(room->set_guest_build(host_id,true),"grant again");
        check(room->set_player_build(host_id,guest_id,false)&&!room->guest_build_allowed(guest_id),"individual deny overrides global grant");
        check(room->set_guest_build(host_id,true)&&room->guest_build_allowed(guest_id),"global grant resets individual overrides");
        for(unsigned i=0;i<120&&!builder->guest_build_allowed();++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        for(unsigned i=0;i<35;++i)pump();
        check(room->test_place(guest_id,center)&&builder->request_build("crate:front:10:0"),"second guest placement");
        for(unsigned i=0;i<120&&builder->build_status()==1;++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(builder->build_status()==2&&room->host().arena().world().body(900001),"second guest object exists");
        check(room->kick(guest_id)&&room->sandbox_command(host_id,"lan_sandbox_clear")=="Temporary objects cleared"&&!room->host().arena().world().body(900001),"host cleanup survives guest departure");
    }
    return 0;
}
static int dedicated_sandbox_test(){
    SocketRuntime sockets;check(sockets.ready(),"dedicated construction sockets");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"dedicated construction draft");
    auto room=LanHost::create(cv::play::match_yard(),445,"127.0.0.1",0,false,2);
    check(room&&room->port(),"headless sandbox");
    room->enable_dedicated_build_admin();
    LocalAdmin admin;bool stop=false;
    auto allow=parse_admin("445 1 build-allow 0");
    check(allow&&admin.apply(*room,*allow,stop)==true&&!stop,"local global grant before any player");
    auto peer=LanClient::connect("127.0.0.1",*room->port(),*draft);check(bool(peer),"dedicated builder");
    const auto pump=[&]{check(peer->poll()&&room->tick(),"headless construction pump");};
    for(unsigned i=0;i<200&&(!peer->roster()||!peer->guest_build_allowed());++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->roster()&&peer->guest_build_allowed(),"dedicated policy delivered");
    const auto id=peer->greeting()->player;
    check(!room->set_guest_build(id,true),"dedicated player cannot become operator");
    const auto center=room->host().arena().vehicle(id)->body().pose().center;
    check(room->test_place(id,center)&&peer->request_build("crate:front:10:0"),"dedicated placement");
    for(unsigned i=0;i<120&&peer->build_status()==1;++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->build_status()==2&&room->host().arena().world().body(900000)&&room->layout_revision()==2,"headless construction accepted");
    auto deny=parse_admin("445 2 build-deny "+std::to_string(id));
    check(deny&&admin.apply(*room,*deny,stop)==true&&!room->guest_build_allowed(id),"dedicated individual revoke");
    check(room->kick(id)&&room->host().arena().vehicles().empty()&&room->host().arena().world().body(900000),"construction survives all departures");
    auto clear=parse_admin("445 3 build-clear");
    check(clear&&admin.apply(*room,*clear,stop)==true&&!room->host().arena().world().body(900000)&&room->layout_revision()==3,"headless cleanup with zero players");
    check(!admin.apply(*room,*clear,stop)&&!parse_admin("445 4 build-clear 1")&&!parse_admin("445 4 build-allow"),"strict local commands");
    return 0;
}
static int coop_logistics_test(){
    SocketRuntime sockets;check(sockets.ready(),"cooperative logistics sockets");
    auto tow=cv::engineering::preset("tow");check(bool(tow),"cooperative tow draft");
    const auto route=cv::play::convoy_route(),supply=cv::play::convoy_supply_route();
    check(CoopCargo::create(route)&&route.goals.size()==6&&CoopCargo::create(supply)&&supply.goals.size()==9,"built-in multi-cargo contracts");
    const auto relay_map=cv::net::cooperative_relay_map();
    check(cv::maps::valid(relay_map)&&relay_map.goals.size()==6&&CoopCargo::create(relay_map)->relay(),"relay map admission");
    check(!LanHost::create(relay_map,447,"127.0.0.1",0,true,1,true),"relay requires two slots");
    auto map=cv::play::convoy_yard();
    map.objects={{{1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}},false},
                 {{1001,PropKind::crate,{4,0.5,0},{0.5,0.5,0.5},20,{}},false}};
    map.spawn={0,1,0};
    map.goals={{1000,{0,0.5,-5},3,3,100,0.1,cv::maps::CargoCondition::attached},
               {1000,{0,0.5,-5},3,3,100,0.1,cv::maps::CargoCondition::released}};
    auto room=LanHost::create(map,446,"127.0.0.1",0,true,2,true);
    check(room&&room->port(),"cooperative logistics room");
    auto peer=LanClient::connect("127.0.0.1",*room->port(),*tow);check(bool(peer),"cooperative tow peer");
    const auto pump=[&]{check(peer->poll()&&room->tick(),"cooperative logistics pump");};
    for(unsigned i=0;i<200&&!peer->cargo();++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->cargo()&&peer->cargo()->completed==0,"initial objective delivered");
    const auto id=peer->greeting()->player;
    const auto part=*room->host().arena().vehicle(id)->first_winch();
    check(room->test_place(id,{0,1,0})&&peer->equipment(EquipmentAction::attach,part),"request contract cargo");
    for(unsigned i=0;i<120&&(!peer->receipt()||peer->cargo()->completed<1);++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->receipt()&&peer->receipt()->accepted&&peer->cargo()->completed==1&&room->host().arena().vehicle(id)->cargo_attached(1000)&&!room->host().arena().vehicle(id)->cargo_attached(1001),"only contract body attached");
    const auto old=peer->receipt()->sequence;
    check(peer->equipment(EquipmentAction::release,part),"release cargo");
    for(unsigned i=0;i<120&&(!peer->receipt()||peer->receipt()->sequence==old||peer->cargo()->result==cv::maps::Result::running);++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->receipt()->accepted&&peer->cargo()->result==cv::maps::Result::success,"physical release completes shared contract");
    const auto released=peer->receipt()->sequence;
    check(peer->equipment(EquipmentAction::attach,part),"terminal pickup request");
    for(unsigned i=0;i<120&&peer->receipt()->sequence==released;++i){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    check(peer->receipt()->sequence>released&&!peer->receipt()->accepted&&room->host().arena().vehicle(id)->cargo_free(1000),"terminal pickup refused without disconnect");
    return 0;
}
static void highland_lan_test(const cv::frame::Design& draft){
    const auto map=cv::play::highland_battlefield();
    const auto json=cv::maps::encode(map);
    check(json&&json->size()<=max_snapshot-16,"highland welcome byte budget");
    auto changed=map;changed.spawn.x+=1;
    check(!LanHost::create(changed,210,"127.0.0.1",0,false,2,false,Competition::duel,0,"",true),"reject nonofficial highland map");
    check(!LanHost::create(map,210,"127.0.0.1",0,false,4,false,Competition::capture,0,"",true),"large capture requires explicit mode");
    check(!LanHost::create(cv::play::match_yard(),210,"127.0.0.1",0,false,4,false,Competition::highland_capture,0),"large capture requires official terrain");
    check(!LanHost::create(map,210,"127.0.0.1",0,false,2,true,Competition::duel,0,"",true),"reject custom spawn policy");
    DedicatedConfig config;config.port=0;config.capacity=1;config.grace_seconds=0;config.highland=true;
    for(auto invalid:{Competition::none,Competition::race,Competition::capture,Competition::slalom,Competition::service_duel}){
        config.competition=invalid;check(!DedicatedRoom::create(config,211),"dedicated Highland rejects unsupported mode");
    }
    config.competition=Competition::highland_capture;config.highland=false;
    check(!DedicatedRoom::create(config,211),"dedicated Highland capture requires explicit arena");
    config.highland=true;config.cooperative=true;
    check(!DedicatedRoom::create(config,211),"dedicated Highland rejects cargo");config.cooperative=false;
    check(!DedicatedRoom::create(config,211,"",*json),"dedicated Highland rejects imported map");
    for(auto mode:{Competition::duel,Competition::teams,Competition::highland_capture}){
        {
        config.competition=mode;
        auto dedicated=DedicatedRoom::create(config,211);
        check(dedicated&&dedicated->host().highland()&&dedicated->host().capacity()==match_capacity(mode),"dedicated Highland mode and fixed capacity");
        check(dedicated->status().find("Map Highland battlefield")!=std::string::npos,"dedicated Highland status");
        if(is_capture(mode))check(dedicated->status().find("Control ticks")!=std::string::npos,"dedicated Highland capture status");
        auto peer=LanClient::connect("127.0.0.1",*dedicated->host().port(),draft);
        check(bool(peer),"dedicated Highland TLS peer");
        for(int i=0;i<200&&!peer->greeting();++i){
            check(peer->poll()&&dedicated->advance(std::chrono::nanoseconds(8333334)),"dedicated Highland pump");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(peer->greeting()&&cv::maps::encode(peer->greeting()->map)==json,"dedicated Highland authoritative map");
        } // release the dedicated peer and room before testing the listen host
        auto room=LanHost::create(map,210,"127.0.0.1",0,false,match_capacity(mode),false,mode,0,"",true);
        check(room&&room->highland()&&room->port()&&room->match_phase()==MatchPhase::waiting,"highland competitive listener");
        const auto recorded=cv::replay::encode_ground(room->host().arena().ground());
        check(recorded&&recorded->size()<=cv::replay::ground_limit,"highland archive terrain budget");
        auto decoded=cv::replay::decode_ground(*recorded);
        check(decoded&&decoded->field&&decoded->field->width()==65&&decoded->water.size()==2,"highland archive terrain decode");
        std::vector<LanClient> clients;
        for(unsigned i=0;i<match_capacity(mode);++i){
            auto peer=LanClient::connect("127.0.0.1",*room->port(),draft);
            check(bool(peer),"highland peer connect");clients.push_back(std::move(*peer));
        }
        std::set<PlayerId> ready;
        for(unsigned i=0;i<600;++i){
            for(auto& peer:clients){
                check(peer.poll(),"highland peer poll");
                if(peer.greeting()&&peer.roster()&&ready.insert(peer.greeting()->player).second){
                    check(cv::maps::encode(peer.greeting()->map)==json,"authoritative highland map bytes");
                    auto ground=cv::maps::ground(peer.greeting()->map);
                    check(ground&&cv::replay::encode_ground(*ground)==recorded,"client replay ground parity");
                    check(peer.vote(true),"highland ready");
                }
            }
            check(room->tick(),"highland room pump");
            if(room->match_phase()==MatchPhase::running&&std::all_of(clients.begin(),clients.end(),[](const auto& peer){
                return peer.roster()&&peer.roster()->phase==MatchPhase::running&&peer.replica()&&peer.replica()->current();
            }))break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(room->match_phase()==MatchPhase::running&&ready.size()==match_capacity(mode),"highland ready gate");
        const auto roster=clients.front().roster();
        check(roster&&roster->phase==MatchPhase::running&&roster->competition==mode&&roster->members.size()==match_capacity(mode),"highland roster");
        std::set<PlayerId> survivors;
        for(unsigned slot=0;slot<roster->members.size();++slot){
            const auto& member=roster->members[slot];const auto* v=room->host().arena().vehicle(member.id);
            check(v&&member.team==slot%2+1,"highland slot team");
            const auto pos=v->body().pose().center,start=cv::play::highland_starts[slot];
            check(std::hypot(pos.x-start.x,pos.z-start.z)<3,"highland spawn position");
            check(rotate(v->body().pose().rotation,{0,0,1}).z*(slot%2?-1:1)>0.9,"highland spawn heading");
            if(slot%2==0)survivors.insert(member.id);
        }
        if(mode==Competition::highland_capture){
            const auto discovery=discovery_reply(DiscoveryInfo{321,room->epoch(),*room->port(),4,4,false,mode,false});
            check(discovery&&decode_discovery(*discovery,true)&&decode_discovery(*discovery,true)->competition==mode,"highland capture discovery");
            const auto& g=room->host().arena().ground();
            check(cv::play::inside_offline_zone(g,{-35,1,0},1,true)&&!inside_capture({-35,1,0},1),"expanded zone does not use legacy radius");
            const std::array<Vec3,4> positions{{{-35,1,0},{35,1,0},{0,1,-4},{0,1,4}}};
            for(unsigned slot=0;slot<positions.size();++slot)
                check(room->test_place(roster->members[slot].id,positions[slot]),"highland capture placement");
            for(auto& peer:clients)check(peer.poll(),"highland capture poll");
            check(room->tick(),"highland capture physical tick");
            const auto score=room->capture_state();
            check(score.zone(0)==3&&score.zone(1)==1&&score.zone(2)==2&&score.first>0&&score.second>0,"contested center and exclusive flanks");
            for(unsigned i=0;i<60;++i){
                for(auto& peer:clients)check(peer.poll(),"highland capture score poll");
                check(room->tick(),"highland capture score pump");
                if(std::all_of(clients.begin(),clients.end(),[&](const auto& peer){return peer.roster()&&peer.roster()->capture.first>=score.first&&peer.roster()->capture.second>=score.second;}))break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            for(const auto& peer:clients)check(peer.roster()&&peer.roster()->capture.first>=score.first&&peer.roster()->capture.second>=score.second,"replicated highland capture scores");
        }
        for(unsigned slot=1;slot<roster->members.size();slot+=2)check(room->kick(roster->members[slot].id),"highland remove enemy");
        const auto surviving=[&](const auto& peer){return peer.greeting()&&survivors.contains(peer.greeting()->player);};
        for(unsigned i=0;i<200;++i){
            for(auto& peer:clients)if(surviving(peer))check(peer.poll(),"highland result poll");
            check(room->tick(),"highland result pump");
            if(room->match_phase()==MatchPhase::first_wins)break;
        }
        check(room->match_phase()==MatchPhase::first_wins&&room->history().size()==1,"highland authoritative result");
        for(unsigned i=0;i<200;++i){
            for(auto& peer:clients)if(surviving(peer))check(peer.poll(),"highland final roster");
            if(std::all_of(clients.begin(),clients.end(),[&](const auto& peer){return !surviving(peer)||(peer.roster()&&peer.roster()->phase==MatchPhase::first_wins);}))break;
            check(room->tick(),"highland final pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        for(auto& peer:clients)if(surviving(peer))check(peer.roster()&&peer.roster()->phase==MatchPhase::first_wins&&peer.vote(true),"highland rematch vote");
        for(unsigned i=0;i<200&&room->round()!=2;++i){
            for(auto& peer:clients)if(surviving(peer))check(peer.poll(),"highland rematch poll");
            check(room->tick(),"highland rematch pump");std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(room->round()==2&&room->match_phase()==MatchPhase::waiting&&room->history().size()==1&&room->history().front().competition==mode,"highland rematch preserves history and layout identity");
        check(room->capture_state()==CaptureState{},"highland rematch resets control score");
        for(unsigned slot=0;slot<roster->members.size();slot+=2){
            const auto* v=room->host().arena().vehicle(roster->members[slot].id);
            check(v&&std::hypot(v->body().pose().center.x-cv::play::highland_starts[slot].x,v->body().pose().center.z-cv::play::highland_starts[slot].z)<3,"highland rematch spawn");
        }
        for(auto& peer:clients)peer.close();
    }
}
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
static int shared_editor_test(){
    SocketRuntime sockets;check(sockets.ready(),"shared editor socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"shared editor draft");
    const std::string invite="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    std::cerr<<"LAN shared editor fixture\n";
    // Independent editor room: two guests start from the same revision.
    auto shared=SharedEditorRoom::host(*draft,0,invite,"127.0.0.1");
    check(bool(shared),"shared editor host");
    check(!shared->invitation(),"loopback-only shared editor invitation refused");
    check(!shared->enable_discovery(0),"loopback editor is not advertised");
    {
        auto lan_room=SharedEditorRoom::host(*draft,0,invite);
        check(lan_room&&lan_room->invitation(),"LAN editor invitation available");
        const auto token=*lan_room->invitation();
        check(token.starts_with(std::to_string(lan_room->port())+"\n"+invite+"\n"),"actual shared port and private key");
        check(lan_room->status().find(invite)==std::string::npos,"no key in shared status");
        check(lan_room->enable_discovery(0)&&lan_room->discovery_endpoint(),"shared discovery opt-in");
        auto shared_probe=DiscoveryProbe::create(7821);
        check(shared_probe&&shared_probe->query("127.0.0.1",*lan_room->discovery_endpoint()),"shared UDP query");
        for(int i=0;i<60&&shared_probe->rooms().empty();++i){
            check(lan_room->pump(),"shared discovery pump");
            shared_probe->poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(shared_probe->rooms().size()==1,"shared editor discovered");
        const auto info=shared_probe->rooms().front().info;
        check(info.shared&&info.code_required&&info.tcp_port==lan_room->port()&&info.players==1&&info.capacity==5,"shared advertisement metadata");
        auto invalid=info;invalid.cooperative=true;
        check(!discovery_reply(invalid),"reject mixed editor game mode");
        invalid=info;invalid.capacity=8;check(!discovery_reply(invalid),"reject editor capacity");
        invalid=info;invalid.players=0;check(!discovery_reply(invalid),"reject missing host");
        auto wire=discovery_reply(info);check(wire&&wire->size()==32,"same bounded datagram size");
        wire->at(30)=5;check(!decode_discovery(*wire,true),"reject contradictory mode bits");
        lan_room->close();check(!lan_room->invitation()&&!lan_room->discovery_endpoint()&&!lan_room->enable_discovery(0),"closed editor cannot advertise or export");
        auto open_room=SharedEditorRoom::host(*draft,0,"");
        check(open_room&&open_room->invitation()&&open_room->invitation()->starts_with(std::to_string(open_room->port())+"\n\n"),"open editor invitation");
    }
    auto editor_a=SharedEditorRoom::join("127.0.0.1",shared->port(),invite);
    auto editor_b=SharedEditorRoom::join("127.0.0.1",shared->port(),invite);
    check(editor_a&&editor_b,"shared editor guests");
    for(unsigned i=0;i<200;++i){
        check(editor_a->pump()&&editor_b->pump()&&shared->pump(),"editor TLS handshake");
        if(editor_a->ready()&&editor_b->ready())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_a->ready()&&editor_b->ready()&&shared->participants()==3,"shared editor joined");
    check(!editor_a->invitation()&&!editor_b->invitation(),"guests cannot export editor keys");
    check(!editor_a->enable_discovery(0)&&!editor_b->enable_discovery(0),"guests cannot advertise rooms");
    check(!editor_a->publish(*draft)&&editor_a->pulled()&&editor_b->pulled(),"explicit initial pull");
    cv::frame::Design empty_draft;
    check(editor_a->publish(empty_draft),"publish incomplete but valid draft");
    for(unsigned i=0;i<200;++i){
        check(editor_a->pump()&&editor_b->pump()&&shared->pump(),"editor update pump");
        if(!editor_a->pending()&&editor_b->revision()==2)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_a->result()==DraftResult::accepted&&editor_a->base()==2&&editor_b->base()==1&&editor_b->revision()==2,"canonical broadcast and retained local base");
    check(editor_b->publish(*draft),"stale proposal queued");
    for(unsigned i=0;i<200&&editor_b->pending();++i){
        check(editor_a->pump()&&editor_b->pump()&&shared->pump(),"editor conflict pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_b->result()==DraftResult::conflict&&editor_b->base()==1&&shared->revision()==2,"conflict never overwrites room");
    check(!shared->publish(*draft)&&shared->result()==DraftResult::conflict,"host obeys revision check too");
    check(shared->pulled()&&shared->publish(*draft)&&shared->revision()==3,"host explicit rebase and publish");
    for(unsigned i=0;i<200;++i){
        check(editor_a->pump()&&editor_b->pump()&&shared->pump(),"editor rebroadcast");
        if(editor_a->revision()==3&&editor_b->revision()==3)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_a->latest()==shared->latest()&&editor_b->latest()==shared->latest(),"all peers converge");
    auto late=SharedEditorRoom::join("127.0.0.1",shared->port(),invite);check(bool(late),"late editor join");
    for(unsigned i=0;i<200&&!late->ready();++i){
        check(late->pump()&&shared->pump(),"late editor pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(late->revision()==3&&late->latest()==shared->latest(),"late join receives current revision");
    // Reconnect on the same live epoch; never replay an outstanding proposal.
    check(editor_a->pulled()&&editor_a->reconnect()&&!editor_a->ready(),"shared reconnect starts");
    for(unsigned i=0;i<2000&&!editor_a->ready();++i){
        check(editor_a->pump()&&shared->pump(),"shared reconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_a->ready()&&editor_a->reconnects()==1&&editor_a->base()==3&&editor_a->latest()==shared->latest(),"same epoch reconnect retains local base");
    check(editor_a->publish(empty_draft)&&editor_a->reconnect()&&!editor_a->pending()&&editor_a->needs_pull(),"lost acknowledgement is not replayed");
    for(unsigned i=0;i<2000&&!editor_a->ready();++i){
        check(editor_a->pump()&&shared->pump(),"uncertain reconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(editor_a->ready()&&editor_a->reconnects()==2&&editor_a->needs_pull()&&!editor_a->publish(empty_draft),"uncertain operation requires explicit reconciliation");
    check(editor_a->pulled()&&!editor_a->needs_pull(),"explicit pull clears uncertainty");
    shared->close();check(!shared->open(),"editor room shutdown");
    // Pure merge fixtures: independent edits, conflicting IDs, overlap,
    // delete-vs-reference and idempotent application.
    cv::frame::Design base_draft;
    auto left=base_draft,right=base_draft;
    left.nodes.push_back({1,{0,4,0},{}});
    right.nodes.push_back({2,{8,4,0},{}});
    auto combined=merge_drafts(base_draft,left,right);
    check(combined&&combined->nodes.size()==2,"independent node changes merge");
    check(merge_drafts(base_draft,left,left)==left,"identical edits idempotent");
    auto same_id=right;same_id.nodes.front().id=1;
    check(!merge_drafts(base_draft,left,same_id),"colliding element IDs conflict");
    auto remapped=merge_with_new_ids(base_draft,left,same_id);
    check(remapped&&remapped->nodes.size()==2&&remapped->nodes[0].id!=remapped->nodes[1].id,"new ID collision remapped");
    auto moving=left,remote_nodes=left;
    moving.nodes[0].quarter.x=-4;remote_nodes.nodes[0].quarter.x=4;
    check(!merge_with_new_ids(left,moving,remote_nodes),"existing ID conflict remains rejected");
    auto local_links=left;local_links.nodes.push_back({2,{0,4,8},{}});
    local_links.beams.push_back({1,1,2});
    auto linked=merge_with_new_ids(base_draft,local_links,same_id);
    check(linked&&linked->nodes.size()==3&&linked->beams.size()==1&&linked->beams[0].a==2&&linked->beams[0].b==3,"remap rewrites link references");
    auto patch_base=cv::frame::encode_json(*draft);
    auto patch_changed=*draft;
    patch_changed.nodes.push_back({9999,{60,60,60},{}});
    auto patch_target=cv::frame::encode_json(patch_changed);
    check(patch_base&&patch_target,"patch fixture");
    auto compact_patch=encode_draft_patch(*patch_base,*patch_target);
    check(compact_patch&&compact_patch->size()<patch_target->size()&&apply_draft_patch(*patch_base,*compact_patch)==patch_target,"compact patch reconstructs canonical draft");
    auto delete_patch=encode_draft_patch(*patch_target,*patch_base);
    check(delete_patch&&apply_draft_patch(*patch_target,*delete_patch)==patch_base,"compact deletion");
    check(!apply_draft_patch(*patch_base,"[1,[[1,9999,null]]]"),"missing removal rejected");
    check(!apply_draft_patch(*patch_base,"[1,[[1,9,{}],[1,9,null]]]"),"invalid patch rejected");
    auto same_position=right;same_position.nodes.front().quarter=left.nodes.front().quarter;
    check(!merge_drafts(base_draft,left,same_position),"joint validation rejects spatial collision");
    auto removed_node=*combined;removed_node.nodes.pop_back();
    auto attached=*combined;attached.beams.push_back({1,1,2});
    check(!merge_drafts(*combined,removed_node,attached),"delete versus reference conflicts atomically");
    auto base_parts=base_draft;
    check(cv::domain::add_part(base_parts.blocks,"block",{0,0,0})==cv::domain::Fault::none&&
          cv::domain::add_part(base_parts.blocks,"block",{3,0,0})==cv::domain::Fault::none,"merge part fixture");
    auto part_left=base_parts,part_right=base_parts;
    part_left.blocks.parts[0].anchor.x=-1;part_right.blocks.parts[1].anchor.x=4;
    auto merged_parts=merge_drafts(base_parts,part_left,part_right);
    check(merged_parts&&merged_parts->blocks.parts[0].anchor.x==-1&&merged_parts->blocks.parts[1].anchor.x==4,"independent block operations merge");
    // Network path: optimistic merge using a retained base, then host
    // history actions create new revisions rather than rewinding counters.
    auto merge_room=SharedEditorRoom::host(base_draft,0,invite,"127.0.0.1");
    check(bool(merge_room),"merge room");
    auto merging_guest=SharedEditorRoom::join("127.0.0.1",merge_room->port(),invite);
    check(bool(merging_guest),"merge guest");
    const auto pump_merge=[&](auto done){
        for(unsigned i=0;i<200;++i){
            check(merging_guest->pump()&&merge_room->pump(),"merge room pump");
            if(done())return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    };
    check(pump_merge([&]{return merging_guest->ready();})&&merging_guest->pulled(),"initial merge revision");
    check(merge_room->publish(left)&&merge_room->revision()==2,"host first edit");
    check(pump_merge([&]{return merging_guest->revision()==2;}),"guest learns newer revision");
    check(merging_guest->base()==1&&merging_guest->publish(right,true)&&merging_guest->last_patch(),"stale independent compact patch");
    check(pump_merge([&]{return !merging_guest->pending();}),"merge response");
    check(merging_guest->result()==DraftResult::merged&&merging_guest->revision()==3&&merging_guest->latest()==merge_room->latest(),"merged revision converges");
    check(!merging_guest->publish(right,true)&&merging_guest->pulled(),"merge requires explicit pull");
    check(!merging_guest->history_step(false),"guest cannot undo room");
    check(merge_room->history_step(false)&&merge_room->revision()==4&&merge_room->latest()==*cv::frame::encode_json(left),"authoritative undo");
    check(!merge_room->publish(left),"host must pull after undo");
    check(merge_room->history_step(true)&&merge_room->revision()==5&&merge_room->latest()==*cv::frame::encode_json(*combined),"authoritative redo");
    check(pump_merge([&]{return merging_guest->revision()==5;}),"history changes replicated");
    check(merge_room->pulled(),"host pulls redo");
    // Retention bounded to 16 revisions. Expired base is explicitly refused.
    auto evolving=*combined;
    for(unsigned i=0;i<17;++i){
        evolving.nodes[0].quarter.z=static_cast<int>(i+1);
        check(merge_room->publish(evolving),"advance bounded history");
    }
    const auto newest_revision=merge_room->revision();
    check(pump_merge([&]{return merging_guest->revision()==newest_revision;}),"latest bounded revision");
    std::this_thread::sleep_for(std::chrono::milliseconds(110));
    check(merging_guest->publish(right,true)&&pump_merge([&]{return !merging_guest->pending();}),"expired proposal response");
    check(merging_guest->result()==DraftResult::base_expired&&merge_room->revision()==newest_revision,"expired base does not mutate room");
    merge_room->close();
    std::cerr<<"LAN shared editor assertions passed\n";
    return 0;
}
static int editor_checkpoint_test(){
    SocketRuntime sockets;check(sockets.ready(),"checkpoint socket runtime");
    const std::string invite="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    cv::frame::Design base_draft;
    std::cerr<<"LAN editor checkpoint fixture\n";
    // Workbench auto-sync over real TLS, including passive remote pull.
    auto auto_room=SharedEditorRoom::host(base_draft,0,invite,"127.0.0.1");
    check(bool(auto_room),"checkpoint room created");
    std::cerr<<"checkpoint room ready; creating workbench\n";
    auto auto_board=cv::editor::Workbench::create();
    check(auto_room&&auto_board,"automatic sync fixture");
    check(auto_board->command("edit")=="OK EDIT","auto editor mode");
    const auto private_auto=auto_board->save();
    std::cerr<<"checkpoint invalid join diagnostics\n";
    std::string join_failure;
    check(!SharedEditorRoom::join("127.0.0.1",auto_room->port(),"invalid",&join_failure)&&join_failure=="Shared editor TLS initialization failed","invalid invitation rejected before TCP");
    check(!SharedEditorRoom::join("127.0.0.999",auto_room->port(),invite,&join_failure)&&join_failure=="Shared editor TCP connection failed","invalid TCP address diagnosed");
    check(auto_board->command("shared_join","[\"127.0.0.999\","+std::to_string(auto_room->port())+",\""+invite+"\"]")=="LAN join failed: invalid IPv4 address"&&auto_board->save()==private_auto,"failed join preserves private draft");
    std::cerr<<"checkpoint valid join\n";
    const auto auto_port=auto_room->port();
    check(auto_port>=1024,"auto editor listener port");
    const auto auto_join_result=auto_board->command("shared_join","[\"127.0.0.1\","+std::to_string(auto_port)+",\""+invite+"\"]");
    check(auto_join_result=="LAN JOIN TCP","auto editor begins");
    check(auto_board->save()==private_auto,"private draft preserved during join");
    check(auto_board->command("shared_join_cancel")=="LAN join cancelled","cancel shared join");
    check(auto_board->save()==private_auto,"cancel preserves private draft");
    check(auto_board->command("shared_join","[\"127.0.0.1\","+std::to_string(auto_port)+",\""+invite+"\"]")=="LAN JOIN TCP","retry shared join");
    std::string stage;
    for(unsigned i=0;i<1200;++i){
        check(auto_room->pump(),"shared admission host pump");
        stage=auto_board->command("lan_join_poll");
        check(auto_board->save()==private_auto,"private draft preserved before commit");
        if(stage=="LAN JOIN READY"||!stage.starts_with("LAN JOIN "))break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(stage=="LAN JOIN READY","shared admission ready");
    check(auto_board->command("lan_join_commit")=="Shared editor opened. Latest draft loaded.","shared admission commit");
    const auto pump_board=[&](auto done){
        for(unsigned i=0;i<1200;++i){
            check(auto_room->pump()&&auto_board->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"auto workspace pump");
            if(done())return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    };
    check(pump_board([&]{return auto_board->command("shared_status").find("room revision 1")!=std::string::npos;}),"auto workspace initial state");
    check(auto_board->command("shared_pull")=="Shared revision loaded"&&auto_board->command("shared_auto").starts_with("Automatic sync ON"),"enable auto sync");
    check(auto_board->command("preset","rover")=="OK","local edit for auto publish");
    check(pump_board([&]{return auto_room->revision()==2&&auto_board->shared_status().find("local base 2")!=std::string::npos;}),"automatic publish accepted");
    check(auto_room->pulled()&&auto_room->publish(base_draft),"remote edit after local acknowledgment");
    check(pump_board([&]{return auto_board->design().blocks.parts.empty()&&auto_board->shared_status().find("local base 3")!=std::string::npos;}),"clean workspace auto pulls remote revision");
    check(auto_board->command("shared_auto")=="Automatic sync OFF","auto toggle off");
    check(!auto_board->shared_snapshot(),"guest cannot checkpoint authoritative room");
    check(auto_board->command("shared_invitation")=="Only the active shared editor host can share an invitation","workbench guest cannot export editor invitation");
    std::cerr<<"checkpoint auto-sync passed; restoring room\n";
    const auto saved_room=auto_room->latest();
#ifndef _WIN32
    const auto saved_port=auto_room->port();
#endif
    auto_room->close();
    auto recovered=cv::editor::Workbench::create();
    check(recovered&&recovered->command("edit")=="OK EDIT","checkpoint workspace");
    const auto private_before=recovered->save();
    check(private_before&&!recovered->restore_shared("invalid json",0,invite,"127.0.0.1")&&recovered->save()==private_before,"invalid checkpoint leaves private draft unchanged");
    // A live listener must not be displaced by recovery.
    auto occupied=TcpSocket::listen("127.0.0.1",0);
    check(occupied&&occupied->port()&&!recovered->restore_shared(saved_room,*occupied->port(),invite,"127.0.0.1")&&recovered->save()==private_before,"occupied port leaves private draft unchanged");
    occupied->close();
#ifndef _WIN32
    // Exercise immediate same-port restart after a real connected room.
    check(recovered->restore_shared(saved_room,saved_port,invite,"127.0.0.1"),"restore published room on original port");
#else
    // Windows has different exclusive bind/TIME_WAIT semantics. Use an
    // OS-selected free port for the independent checkpoint codec test.
    check(recovered->restore_shared(saved_room,0,invite,"127.0.0.1"),"restore published room on free port");
#endif
    check(recovered->shared_snapshot()==saved_room&&!recovered->save()&&recovered->shared_status().find("room revision 1")!=std::string::npos,"checkpoint starts fresh room");
    check(!recovered->restore_shared(saved_room,0,invite,"127.0.0.1"),"cannot replace active room");
    check(recovered->command("preset","rover")=="OK"&&recovered->shared_snapshot()==saved_room,"unpublished edits excluded from checkpoint");
    check(recovered->command("shared_publish").starts_with("Proposal submitted")&&recovered->shared_snapshot()!=saved_room,"checkpoint includes published edits");
    const auto published=recovered->shared_snapshot();
    check(recovered->command("shared_undo").starts_with("New room revision")&&recovered->shared_snapshot()==saved_room,"undo before checkpoint");
    const auto history_checkpoint=recovered->shared_checkpoint();
    check(history_checkpoint&&decode_room_checkpoint(*history_checkpoint)&&decode_room_checkpoint(*history_checkpoint)->redo.size()==1,"checkpoint retains redo");
    auto truncated=*history_checkpoint;truncated.pop_back();
    check(!decode_room_checkpoint(truncated)&&!decode_room_checkpoint(*history_checkpoint+"x"),"reject truncated and trailing checkpoint");
    check(!auto_board->shared_checkpoint()&&auto_board->shared_checkpoint_revision()==0,"guest cannot export checkpoint history");
    check(recovered->command("shared_leave")=="Original private draft restored"&&recovered->save()==private_before&&!recovered->shared_snapshot(),"restore preserves private draft");
    check(recovered->restore_shared(*history_checkpoint,0,invite,"127.0.0.1")&&recovered->shared_checkpoint_revision()==1,"history restores in fresh epoch");
    check(recovered->command("shared_redo").starts_with("New room revision")&&recovered->shared_snapshot()==published,"restored redo recovers published design");
    check(recovered->command("shared_undo").starts_with("New room revision")&&recovered->shared_snapshot()==saved_room,"restored undo recovers prior design");
    check(recovered->command("shared_leave")=="Original private draft restored"&&recovered->save()==private_before,"history restore leaves private draft intact");
    std::cerr<<"LAN assertions passed; releasing fixtures\n";
    return 0;
}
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
