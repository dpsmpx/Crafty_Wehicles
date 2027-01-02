#pragma once
// Included by match_test.cpp with the same fixtures as ordinary NPC matches.
static void equal_fire_limits(){
    auto yard=Arena::create();
    const auto chassis=cv::engineering::tracked_rover();
    check(yard&&chassis&&yard->spawn(1,*chassis,{0,1,-8})&&yard->spawn(2,*chassis,{0,1,8},true)&&
          yard->configure_training_hulls(4,5.0),"mirrored five second duel");
    // A held player trigger competes with the fastest normal controller.
    // Count actual pulses. Accepting a request does not mean a shot left the barrel.
    BotCombat bot;
    const auto profile=BotProfile::choose(BotStyle::pressure,2,true,false);
    std::array<unsigned,2> count{},first{};
    for(unsigned tick=0;tick<780;++tick){
        check(bot.select(*yard,2,tick)==1,"continuous line of sight");
        bot.update(*yard,2,1,tick,profile,*bot.memory.find(1));
        if(tick>=profile.opening_ticks)check(yard->fire_group(1,1),"player trigger");
        const auto step=yard->step({{1,{0,0,true}},{2,{0,0,true}}});
        check(bool(step),"paired fire step");
        for(unsigned id=1;id<=2;++id)if(step->vehicles.at(id).pulse_activations){
            const auto idx=id-1;
            if(count[idx]++==0)first[idx]=tick;
            else check(tick>=first[idx]+600,"five second cooldown applies to both drivers");
        }
    }
    check(count[0]==2&&count[1]==2&&first[0]==profile.opening_ticks&&first[1]==first[0],
          "both drivers can fire on opening and after cooldown");
}

static void bot_profile_tests(){
    equal_fire_limits();
    const auto fast=BotProfile::choose(BotStyle::pressure,2,true,false);
    BotReaction reaction;
    check(!reaction.update(1,300,fast)&&!reaction.update(3,324,fast),"independent group warmup");
    check(reaction.update(3,330,fast)==1&&reaction.update(2,354,fast)==2,"only ready groups fire");
    check(!reaction.update(1,400,fast)&&!reaction.update(0,424,fast)&&
          !reaction.update(1,430,fast)&&reaction.update(1,460,fast)==1,"exposure restarts after cover");
    check(BotProfile::choose(BotStyle::mixed,2,true,false).reaction_ticks==30&&
          BotProfile::choose(BotStyle::mixed,3,false,false).retreat_distance==10&&
          BotProfile::choose(BotStyle::mixed,4,true,false).reaction_ticks==144,"stable mixed roster");

    auto yard=Arena::create();
    const auto chassis=cv::engineering::tracked_rover();
    check(yard&&chassis&&yard->spawn(1,*chassis,{0,1,18})&&yard->spawn(2,*chassis,{0,1,0})&&
          yard->spawn(3,*chassis,{8,1,0}),"alternative target fixture");
    BotCombat controller;
    check(controller.select(*yard,2,0)==3,"nearest visible rival");
    controller.update(*yard,2,3,0,fast,*controller.memory.find(3));
    check(controller.select(*yard,2,334)==3,"no premature target change");
    check(controller.select(*yard,2,394)==1,"switch to clear lane after three seconds");
    controller.update(*yard,2,1,394,fast,*controller.memory.find(1));
    check(controller.select(*yard,2,395)==1,"retain new target through traverse");
    check(yard->disable_recovery_cab(1)&&controller.select(*yard,2,396)==3,"do not retain destroyed target");
    check(yard->set_team(2,1)&&yard->set_team(3,1)&&!controller.select(*yard,2,397),"exclude allies");

    auto garage=cv::editor::Workbench::create();
    check(garage&&garage->command("edit")=="OK EDIT","profile garage");
    const auto draft=garage->design();
    check(garage->command("match_tanks","duel:mixed")=="Unknown bot profile"&&
          garage->command("match_free","60:invalid")=="Unknown bot profile"&&
          garage->command("match_duel",":pressure:distance")=="Unknown bot profile"&&garage->editing(),"reject invalid profiles");
    check(garage->command("match_free","60:mixed")=="OK PLAY"&&garage->match()->style()==BotStyle::mixed&&
          garage->match()->remaining()==60,"duration and roster");
    check(garage->command("edit")=="OK EDIT"&&garage->command("match_duel",":distance")=="OK PLAY"&&
          garage->match()->style()==BotStyle::distance,"garage rover profile");
    check(garage->command("edit")=="OK EDIT"&&garage->command("match_tanks","ffa:mixed")=="OK PLAY"&&
          garage->match()->style()==BotStyle::mixed,"drill roster");
    check(garage->advance(std::chrono::milliseconds(50),{}).has_value()&&garage->command("match_tanks_retry")=="OK PLAY"&&
          !garage->match()->stats().ticks&&garage->match()->style()==BotStyle::mixed,"retry keeps roster and resets clock");
    check(garage->command("edit")=="OK EDIT"&&garage->design()==draft&&garage->command("match_duel")=="OK PLAY"&&
          garage->match()->style()==BotStyle::standard,"profile stays local to the match");

    auto rover=cv::engineering::preset("pulse_rover");
    check(rover&&!MatchSession::create(*rover,MatchMode::race_sprint,180,false,BotStyle::pressure),"no profiles in races");
    for(bool drill:{false,true})for(auto style:{BotStyle::pressure,BotStyle::distance,BotStyle::learner}){
        auto m=drill?MatchSession::create_tanks(TankDrill::duel,style):MatchSession::create(*rover,MatchMode::duel,180,false,style);
        check(bool(m),"profile duel setup");
        int first=-1;
        for(int tick=0;tick<600;++tick){
            check(m->tick({0,0,true}),"profile duel tick");
            if(m->stats().damage_received&&first<0)first=tick;
        }
        check(first==(style==BotStyle::pressure?90:style==BotStyle::distance?120:240),"opening delay on both chassis");
        const auto offset=m->arena().vehicle(2)->body().pose().center-m->vehicle().body().pose().center;
        const auto distance=std::hypot(offset.x,offset.z);
        if(style==BotStyle::distance)check(distance>9&&distance<16,"keeps a firing position");
        if(style==BotStyle::pressure)check(distance<8,"closes on opponent");
    }
}
