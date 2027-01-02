#pragma once
// Included by match_test.cpp. Use the actual trigger, sight rays and steering.
static unsigned second_peek(unsigned pause){
    auto m=MatchSession::create_tanks(TankDrill::corner,BotStyle::pressure);
    check(bool(m),"peek fixture");
    unsigned stage=0,stopped=0,exposed=0;
    bool lost=false,forgot=false,spotted=false,remembered=false,expired=false;
    Vec3 last{};
    for(unsigned t=0;t<2700;++t){
        const double z=m->vehicle().body().pose().center.z;
        if(stage==0&&z>=0)stage=1;
        if(stage==1&&z<=-5){stage=2;stopped=t;}
        if(stage==2&&t>=stopped+pause)stage=3;
        if(stage==3&&z>=0)stage=4;
        const double throttle=stage==0||stage==3?1:stage==1?-1:0;
        check(m->tick({throttle,0,throttle==0}),"drive past corner and back");
        const auto* marker=m->player_contact(2);
        if(marker&&marker->visible)spotted=true;
        if(spotted&&marker&&!marker->visible)remembered=true;
        if(remembered&&!marker)expired=true;
        const auto* c=m->bot_contact(2,1);
        if(c&&!c->visible){
            if(!lost){lost=true;last=c->position;}
            check(norm(c->position-last)<1e-8&&!m->report()->damage_events,"hidden movement does not update aim or allow hits");
            if(stage==2)check(std::abs(z-last.z)>2,"real movement behind wall");
        }
        if(lost&&!c)forgot=true;
        if(stage>=3&&c&&c->visible){
            if(!exposed)exposed=t;
            if(m->report()->damage_events){
                check(lost&&forgot==(pause>BotMemory::lifetime),"only a long absence clears memory");
                check(spotted&&remembered&&expired==(pause>BotMemory::lifetime),"player sight forgets hidden contacts after four seconds");
                return t-exposed;
            }
        }
    }
    check(false,"guard must reacquire");
    return 0;
}

static void hidden_drivers(){
    // Same patrol, different movement behind a wall. Even a hidden shot
    // must not change the search path or the turret angle of the patrol.
    const auto preset=tank_scenario_template("flank");
    check(bool(preset),"hidden drivers preset");
    auto a=MatchSession::create_tanks(TankDrill::duel,BotStyle::standard,
                                      std::make_shared<const cv::maps::Definition>(*preset));
    check(bool(a),"hidden drivers setup");
    auto b=a->retry_tanks();
    check(b&&a->command("weapon_selected")=="Pulse requested","alternate hidden run");
    for(unsigned tick=0;tick<240;++tick){
        check(a->tick({0.7,0,false})&&b->tick({-0.7,0,false}),"opposite directions");
        check(!a->bot_contact(2,1)&&!b->bot_contact(2,1)&&!a->player_contact(2)&&!b->player_contact(2),
              "neither minimap learns a hidden position");
        const auto& first=*a->arena().vehicle(2);
        const auto& second=*b->arena().vehicle(2);
        check(norm(first.body().pose().center-second.body().pose().center)<1e-8&&
              norm(first.body().velocity()-second.body().velocity())<1e-8&&
              first.turret_angle(a->tanks()->turret)==second.turret_angle(b->tanks()->turret)&&
              a->navigation().at(2).opponent==0&&b->navigation().at(2).opponent==0,
              "hidden motion cannot steer the patrol");
    }
    check(norm(a->vehicle().body().pose().center-b->vehicle().body().pose().center)>3&&
          a->stats().activations==1&&b->stats().activations==0,"distinct hidden histories");
}

static void bot_memory_tests(){
    hidden_drivers();
    const auto quick=second_peek(90),delayed=second_peek(750);
    check(quick>=30&&delayed>quick+60,"remembered corner saves traverse but never skips reaction");

    auto m=MatchSession::create_tanks(TankDrill::corner,BotStyle::pressure);
    check(m&&m->command("weapon_selected")=="Pulse requested"&&m->tick({0,0,true})&&
          m->stats().activations==1&&!m->bot_contact(2,1),"hidden shot gives no position or timing");
    auto yard=Arena::create();
    const auto chassis=cv::engineering::tracked_rover();
    check(yard&&chassis&&yard->spawn(1,*chassis,{0,1,12},true)&&yard->spawn(2,*chassis,{0,1,0})&&
          yard->configure_training_hulls(4,1.8),"visible shot fixture");
    BotCombat bot;
    check(bot.select(*yard,2,0)==1&&yard->fire_group(1,1),"visible opponent");
    auto frame=yard->step();
    check(frame&&frame->vehicles.at(1).pulse_activations==1,"actual launch");
    bot.memory.shots(*yard,2,*frame,216);
    const auto* c=bot.memory.find(1);
    check(c&&c->fired==1&&c->opening(2,60)&&!c->opening(157,60),"bounded return window");
    check(yard->fire_group(1,1),"request during cooldown");
    frame=yard->step();
    check(frame&&!frame->vehicles.at(1).pulse_activations,"cooldown blocks actual launch");
    bot.memory.shots(*yard,2,*frame,216);
    check(c->fired==1,"blocked input and old trails do not reset estimate");

    const auto profile=BotProfile::choose(BotStyle::distance,2,true,false);
    BotNavigation nav;
    const auto& v=*yard->vehicle(2);
    bot.update(*yard,2,1,6,profile,*c);
    const auto push=bot.drive(*yard,v,nav,c->position,c->position,6,false,profile);
    check(bot.advancing&&push.throttle>0&&!push.brake,"ranged rival closes after a visible shot");
    auto unseen=*c;
    unseen.visible=false;
    bot.update(*yard,2,1,12,profile,unseen);
    check(!bot.advancing&&!bot.reaction.watching,"lost sight cancels both attack and reaction");

    check(yard->spawn(3,*chassis,{0,1,6})&&yard->set_team(2,1)&&yard->set_team(3,1),"intervening ally");
    check(bot.select(*yard,2,18)==1&&!c->visible&&!bot.memory.find(3),"ally blocks observation");
    check(bot.select(*yard,2,481)==0&&!bot.memory.find(1),"contact expires on schedule");
    check(yard->remove(3)&&bot.select(*yard,2,486)==1&&!bot.memory.find(1)->fired,"fresh contact after expiry");

    BotContact learned;
    learned.visible=true;
    learned.note_shot(1,0);
    check(!learned.opening(2,0),"unknown loadout has no inferred gap after one shot");
    learned.note_shot(301,0);
    check(learned.interval==120,"long pauses capped");
    learned.note_shot(345,0);
    check(learned.interval==44&&learned.opening(346,30)&&!learned.opening(346,60),"faster group revises estimate");
}
