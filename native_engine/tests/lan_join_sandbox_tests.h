#pragma once
// Included by lan_test.cpp after the shared assertion helper.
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
