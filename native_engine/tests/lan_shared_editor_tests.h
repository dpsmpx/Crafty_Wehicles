#pragma once
// Included by lan_test.cpp after the shared assertion helper.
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
