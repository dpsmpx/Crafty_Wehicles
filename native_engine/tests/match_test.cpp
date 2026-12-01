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
    auto d=cv::engineering::preset("pulse_rover");check(bool(d),"design");
    auto duel=MatchSession::create(*d,MatchMode::duel,1);
    check(duel&&duel->arena().vehicles().size()==2&&duel->stats().friendly_alive==1&&duel->stats().enemy_alive==1,"duel setup");
    check(duel->command("weapon_select","5")=="Match: select a pulse group in TOOLS","group bounds");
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
    check(repaired->repair_attached(5)>4.99&&repaired->damage().health(part)>damaged,"bounded repair");
    check(repaired->repair_attached(100)>4.99&&repaired->damage().health(part)==1&&repaired->repair_attached(5)==0,"repair cap");
    Damage destroyed=*Damage::create(d->blocks);
    check(destroyed.hit(part,10000)&&destroyed.repair(part,100)==0&&destroyed.health(part)==0,"no resurrection");
    auto shop=Arena::create();check(shop&&shop->spawn(1,*d,{0,1,0}),"service arena");
    check(shop->service(1,{100,1,0},25)==0&&shop->service(99,{0,1,0},25)==0,"station and player checks");
    std::cout<<"match rules, repair, NPC controls and session checks passed\n";
}
