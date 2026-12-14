#pragma once
// Included by lan_test.cpp after the shared assertion helper.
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
