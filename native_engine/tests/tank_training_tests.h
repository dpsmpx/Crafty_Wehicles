#pragma once
// Included by match_test.cpp. Use the actual workbench dispatch, arena,
// reports and physics tick, without teleportation or direct damage hooks.
static void tank_training_tests(){
    using W=cv::editor::Workbench;
    auto bench=W::create();
    check(bench&&bench->command("edit")=="OK EDIT","tank garage");
    const auto original=bench->design();
    check(bench->command("match_tanks","bogus")=="Unknown tank drill"&&bench->editing(),"invalid drill stays in garage");
    check(bench->command("match_tanks","corner")=="OK PLAY"&&bench->match()->tanks(),"start from garage");
    check(bench->vehicle().tracked()&&bench->vehicle().design()==cv::engineering::preset("tracked_rover")->blocks,
          "training uses the shared garage chassis");
    const auto flags=bench->game_ui_flags();
    check((flags&W::hud_tanks)&&(flags&W::hud_match)&&(flags&W::hud_pulse)&&!(flags&W::hud_mission),"tank HUD");
    check((flags&W::hud_turret)&&(flags&W::hud_camera_aim)&&!(flags&W::hud_target_lock)&&
          bench->command("weapon_lock")=="No clear target","cover blocks player lock");
    check(!(flags&W::hud_tank_review)&&bench->command("match_tanks_review")=="Finish the match first","review requires finish");
    const auto spawn=bench->vehicle().body().pose().center;
    const auto yaw=bench->camera().yaw;
    const auto revision=bench->terrain_revision();
    auto frame=bench->advance(std::chrono::nanoseconds(8333334),{0,0,true},true);
    check(frame&&frame->replay_scene&&!frame->replay_scene->track_links.empty()&&!frame->batches.boxes.empty(),"native tank scene");
    const auto w=bench->vehicle().weapon_states().front();
    check(w.turret&&w.group==1&&w.aim>0&&w.aim<0.012,"camera requests limited traverse");
    check(bench->command("weapon_select","2")=="Only group 1 is installed"&&
          bench->command("weapon_left",std::to_string(w.part))=="Aim by rotating the camera","no bypass through tools");
    bench->camera().orbit(0.7,0.1);
    check(bench->command("weapon_selected")=="Pulse requested","player input");
    check(bench->advance(std::chrono::milliseconds(25),{1,0,false}).has_value(),"advance before retry");
    check(bench->command("match_tanks_retry")=="OK PLAY"&&bench->terrain_revision()>revision,"retry in place");
    check(!bench->match()->stats().ticks&&bench->match()->tanks()->drill==TankDrill::corner&&
          bench->vehicle().weapon_states().front().loaded==w.loaded&&bench->camera().yaw==yaw&&
          norm(bench->vehicle().body().pose().center-spawn)<1e-8,"repeat all initial conditions");
    check(bench->command("edit")=="OK EDIT"&&bench->design()==original,"preserve private draft");
    check(bench->command("match_duel")=="OK PLAY"&&!(bench->game_ui_flags()&W::hud_tanks)&&
          bench->command("match_tanks_retry")!="OK PLAY","no tank actions in ordinary matches");

    check(bench->command("edit")=="OK EDIT"&&bench->command("match_tanks","duel")=="OK PLAY"&&
          bench->command("weapon_lock")=="Target locked"&&(bench->game_ui_flags()&W::hud_target_lock),"HUD lock");
    check(bench->command("match_tanks_retry")=="OK PLAY"&&!(bench->game_ui_flags()&W::hud_target_lock),"retry clears lock");

    auto cover=MatchSession::create_tanks(TankDrill::corner);
    check(cover&&cover->remaining()==120,"corner setup");
    for(int tick=0;tick<300;++tick){
        if(tick==160)cover->command("weapon_selected");
        check(cover->tick({0,0,true}),"guard behind cover");
    }
    check(cover->stats().activations==1&&!cover->stats().contacts&&!cover->stats().damage_received&&
          cover->arena().vehicle(2)->weapon_states().front().loaded==w.loaded,"wall stops both fire and bot lock");
    check(!cover->tanks()->hits&&!cover->tanks()->first_hit,"cover contacts do not count as enemy hits");
    for(int tick=0;tick<640&&!cover->stats().damage_received;++tick)
        check(cover->tick({tick<275?1.0:0.0,0,tick>=275}),"drive out of cover");
    check(cover->stats().damage_received==1&&cover->arena().cab_health(1)==0.75,"guard responds to exposure");

    auto duel=MatchSession::create_tanks(TankDrill::duel);
    check(duel&&!duel->free_for_all(),"duel setup");
    duel->camera.orbit(0.5,0);
    check(duel->command("weapon_lock")=="No clear target","outside acquisition cone");
    duel->camera.orbit(-0.5,0);
    check(duel->command("weapon_lock")=="Target locked"&&duel->locked_target()==2,"acquire visible rival");
    duel->camera.orbit(1.2,0);
    for(int i=0;i<24;++i)check(duel->tick({0,0,true}),"look around");
    check(duel->locked_target()==2&&std::abs(duel->vehicle().weapon_states().front().aim)<0.02&&
          !duel->stats().activations,"lock independent from camera and trigger");
    check(duel->command("weapon_unlock")=="Target released"&&!duel->locked_target(),"tap to release");
    duel->camera.orbit(-1.2,0);
    check(duel->command("weapon_lock")=="Target locked","reacquire");
    for(int tick=0;tick<900&&duel->stats().result==MatchResult::running;++tick){
        if(tick%12==0)duel->command("weapon_selected");
        check(duel->tick({0,0,true}),"duel tick");
        if(tick==60){
            check(duel->stats().activations==1&&duel->arena().cab_health(2)==0.75&&
                  duel->arena().cab_health(1)==1,"one hit, real cooldown and delayed bot");
            const auto sights=duel->vehicle().turret_sights(1,duel->ground());
            check(sights.size()==1&&!sights.front().ready&&sights.front().remaining>1&&
                  duel->arena().owner(sights.front().ray.target)==2,"cooldown retains actual trace");
            cv::render::Batches full,damaged;
            const auto center=duel->arena().vehicle(2)->body().pose().center;
            cv::render::append_target_lock(full,duel->camera,center,1,TankTraining::lives);
            cv::render::append_target_lock(damaged,duel->camera,center,duel->arena().cab_health(2),TankTraining::lives);
            check(full.boxes.size()==damaged.boxes.size()+1,"one missing health segment");
        }
    }
    check(duel->stats().result==MatchResult::win&&duel->stats().contacts==4&&!duel->locked_target()&&
          duel->command("match_result").starts_with("MATCH RESULT\nWIN\t"),"four hits and standard result");
    const auto terminal=duel->stats().ticks;
    const auto row="WIN\t"+std::to_string(terminal)+"\t4\t4\t25\t"+
        std::to_string(std::lround(100*duel->arena().cab_health(1)))+"\t0";
    check(duel->command("match_tanks_review")=="TANK_REVIEW1\tduel\n"+row&&duel->tank_attempt()==row,"duel review includes first hit and real shots");
    auto retry=duel->retry_tanks();
    check(retry&&retry->tanks()->previous==row&&!retry->tanks()->hits&&!retry->tanks()->first_hit,"completed attempt retained once");
    check(retry->tick({})&&retry->retry_tanks()->tanks()->previous==row,"abort does not replace last completed attempt");
    for(int i=0;i<14400&&retry->stats().result==MatchResult::running;++i)check(retry->tick({0,0,true}),"retry to defeat");
    check(retry->stats().result==MatchResult::loss&&retry->command("match_tanks_review")==
        "TANK_REVIEW1\tduel\nLOSS\t"+std::to_string(retry->stats().ticks)+"\t0\t0\t0\t0\t1\n"+row,"no shots and previous win");
    check(duel->tick({})&&terminal==duel->stats().ticks,"terminal state frozen");
    auto melee=MatchSession::create_tanks(TankDrill::melee);
    check(melee&&melee->free_for_all()&&melee->stats().enemy_alive==3,"three independent rivals");
    for(int tick=0;tick<20*120&&melee->stats().enemy_alive==3;++tick)
        check(melee->tick({0,0,true}),"melee tick");
    check(melee->stats().enemy_alive<3&&!melee->stats().activations,"bots can eliminate one another");
}
