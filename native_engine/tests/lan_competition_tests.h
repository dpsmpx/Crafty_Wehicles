#pragma once
// Included by lan_test.cpp after the shared assertion helper.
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
