#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::play;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    check(match_result(1,0,false)==MatchResult::win&&match_result(0,1,false)==MatchResult::loss&&
          match_result(0,0,false)==MatchResult::draw&&match_result(1,1,true)==MatchResult::draw&&
          match_result(2,1,true)==MatchResult::win&&match_result(1,2,false)==MatchResult::running,"match rules");
    const std::vector<NavRect> wall{{-3,-1,3,1}};
    check(nav_clear({-10,0,-10},{-10,0,10},wall),"clear segment");
    check(!nav_clear({0,0,-10},{0,0,10},wall),"blocked segment");
    const auto detour=navigation_waypoint({0,0,-10},{0,0,10},wall);
    check(detour&&nav_clear({0,0,-10},*detour,wall)&&std::abs(detour->x)>3,"wall detour");
    check(!navigation_waypoint({0,0,-10},{0,0,10},{{-30,-1,30,1}}),"no route through sealed barrier");
    check(!navigation_waypoint({0,0,0},{31,0,0},{}),"bounded arena");
    auto direct=navigation_waypoint({0,0,0},{4,0,4},{});
    check(direct&&direct->x==4&&direct->z==4,"direct route");
    check(nav_escape_clear({2,0,0},{6,0,0},wall),"escape expanded obstacle");
    check(!nav_escape_clear({2,0,0},{-6,0,0},wall),"no reverse through obstacle");
    BotRecovery recovery;
    check(!recovery.update(0,{0,0,0},true,true),"initial sample");
    check(!recovery.update(119,{0,0,0},true,true),"no premature recovery");
    check(recovery.update(120,{0,0,0},true,true)&&recovery.attempts==1,"stuck reverse");
    check(recovery.update(140,{0,0,-0.2},true,true),"bounded reverse");
    check(!recovery.update(150,{0,0,-0.4},true,false),"obstruction cancels reverse");
    check(!recovery.update(151,{0,0,-0.4},true,true)&&!recovery.update(271,{0,0,-0.4},true,true),"retry cooldown");
    check(!recovery.update(272,{0,0,-0.4},false,true),"arrived resets recovery");
    auto d=cv::engineering::preset("pulse_rover");check(bool(d),"design");
    auto duel=MatchSession::create(*d,MatchMode::duel,1);
    check(duel&&duel->arena().vehicles().size()==2&&duel->stats().friendly_alive==1&&duel->stats().enemy_alive==1,"duel setup");
    check(duel->command("weapon_select","5")=="Match: select a pulse group in TOOLS","group bounds");
    const auto near=duel->vehicle().body().pose().center+Vec3{0,0,2};
    check(bot_drive(duel->vehicle(),near).brake&&!bot_drive(duel->vehicle(),near,0.8).brake,"detour uses smaller stop radius");
    const auto& enemy=*duel->arena().vehicle(2);
    const auto occupied=navigation_obstacles(duel->arena(),duel->vehicle());
    const auto ignored=navigation_obstacles(duel->arena(),duel->vehicle(),2);
    check(occupied.size()>ignored.size(),"other physical car is a navigation obstacle");
    check(!nav_clear(duel->vehicle().body().pose().center,enemy.body().pose().center,occupied),"dynamic destination occupied");
    check(nav_clear(duel->vehicle().body().pose().center,enemy.body().pose().center,ignored),"pursuit target exclusion");
    auto drive=bot_drive(duel->vehicle(),{0,1,0});check(drive.throttle>0&&std::abs(drive.steer)<0.1,"forward waypoint");
    check(duel->command("weapon_selected")=="Pulse requested","player activation");
    for(int i=0;i<120;++i)check(duel->tick({0,0,true}),"match tick");
    check(duel->stats().ticks==120&&duel->stats().result!=MatchResult::running&&duel->remaining()==0&&duel->stats().activations==1,"timeout and statistics");
    check(duel->tick({1,1,false})&&duel->stats().ticks==120,"terminal frozen");
    auto teams=MatchSession::create(*d,MatchMode::teams);check(teams&&teams->arena().vehicles().size()==4&&teams->arena().allies(1,3)&&!teams->arena().allies(1,2),"team setup");
    auto f=teams->advance(std::chrono::nanoseconds(8333334),{});check(f&&f->ticks==1&&!f->batches.boxes.empty(),"arena rendering");
    auto friendly=Arena::create();check(friendly&&friendly->spawn(1,*d,{0,1,0})&&friendly->spawn(2,*d,{0,1,12}),"friendly fixture");
    check(friendly->set_team(1,1)&&friendly->set_team(2,1)&&!friendly->set_team(99,1)&&friendly->fire_group(1,1),"team request");
    auto report=friendly->step();check(report&&report->vehicles.at(1).pulse_hits==0&&report->vehicles.at(2).damage_events==0,"friendly pulse blocked");
    auto wb=cv::editor::Workbench::create();check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("preset","pulse_rover")=="OK"&&
          wb->command("match_duel")=="OK PLAY"&&wb->match().has_value(),"workbench match");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("play")=="OK PLAY","normal mode restored");
    check(duel->command("match_result").starts_with("MATCH RESULT\n"),"terminal result");
    auto service=MatchSession::create(*d,MatchMode::service_duel);
    check(service&&service->service_enabled()&&service->stats().credits==100&&service->command("match_result")=="Finish the match first","service match");
    check(service->command("match_service").starts_with("Stop on")&&service->stats().credits==100,"no charge at full health");
    auto repaired=Vehicle::create_hybrid(*d);
    check(bool(repaired),"repair vehicle");
    const auto part=d->blocks.parts.front().id;
    check(repaired->hit_part(part,10),"damage");
    const double damaged=repaired->damage().health(part);
    check(std::abs(repaired->repairable_damage()-10)<1e-6,"repair quote");
    check(repaired->repair_attached(5)>4.99&&repaired->damage().health(part)>damaged,"bounded repair");
    check(repaired->repair_attached(100)>4.99&&repaired->damage().health(part)==1&&repaired->repair_attached(5)==0,"repair cap");
    Damage destroyed=*Damage::create(d->blocks);
    check(destroyed.hit(part,10000)&&destroyed.repair(part,100)==0&&destroyed.health(part)==0,"no resurrection");
    auto shop=Arena::create();check(shop&&shop->spawn(1,*d,{0,1,0}),"service arena");
    check(shop->service(1,{100,1,0},25)==0&&shop->service(99,{0,1,0},25)==0,"station and player checks");
    check(shop->prepare_service_damage(1)&&shop->vehicle(1)->repairable_damage()>0,"actual damage for service");
    const auto quote=shop->vehicle(1)->repairable_damage();
    check(shop->service(1,{100,1,0},25)==0&&std::abs(shop->vehicle(1)->repairable_damage()-quote)<1e-6,"remote repair refused");
    const auto pad=shop->vehicle(1)->body().pose().center;
    check(shop->service(1,pad,25)>0&&shop->vehicle(1)->repairable_damage()<quote,"physical service at pad");
    check(combined_match_result(true,0,cv::maps::Result::running,false,true)==MatchResult::running,"elimination alone insufficient");
    check(combined_match_result(true,1,cv::maps::Result::success,false,true)==MatchResult::running,"route alone insufficient");
    check(combined_match_result(true,0,cv::maps::Result::success,false,true)==MatchResult::win,"combined victory");
    check(combined_match_result(true,0,cv::maps::Result::success,true,true)==MatchResult::loss,"deadline");
    check(combined_match_result(true,0,cv::maps::Result::success,false,false)==MatchResult::loss,"integrity");
    auto patrol=MatchSession::create(*d,MatchMode::patrol,1);
    check(patrol&&patrol->objectives()&&patrol->objective_total()==5&&patrol->stats().enemy_alive==2&&!patrol->career_record(),"patrol setup");
    for(unsigned i=0;i<120;++i)check(patrol->tick({0,0,true}),"patrol NPC physics");
    check(patrol->navigation().size()==2&&patrol->navigation().at(2).plans>0,"NPC route planning");
    check(patrol->stats().result==MatchResult::loss&&patrol->career_record()->starts_with("COMBINED\tTIMEOUT\t"),"combined timeout record");
    check(patrol->command("match_result")=="Record combined result in mission results","no duplicate combat record");
    auto armed=cv::engineering::preset("armed_tow");check(bool(armed),"armed tow draft");
    auto freight=MatchSession::create(*armed,MatchMode::freight);
    check(freight&&freight->objective_total()==6&&freight->arena().world().body(1200),"contested freight setup");
    check(freight->command("equipment_list").find("winch")!=std::string::npos,"freight equipment");
    auto winch=*freight->vehicle().first_winch();
    check(freight->command("winch_attach",std::to_string(winch))=="Cargo attached"&&freight->vehicle().cargo_attached(1200),"physical freight pickup");
    for(unsigned i=0;i<15;++i)check(freight->tick({0,0,true}),"freight NPC physics");
    check(freight->objectives()->completed()==1&&!freight->career_record(),"pickup only");
    check(freight->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"combined rendering");
    std::cout<<"match rules, repair, NPC controls and session checks passed\n";
}
