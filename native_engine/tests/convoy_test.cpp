#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::play;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto draft=cv::engineering::preset("rover");check(bool(draft),"draft");
    auto c=ConvoySession::create(*draft);check(c&&c->arena().vehicles().size()==3&&c->selected()==1&&!c->cargo_owner(),"convoy");
    const auto count=c->arena().world().body_count();
    check(c->command("convoy_select","4")=="Vehicle unavailable"&&c->selected()==1,"invalid switch");
    check(c->command("convoy_select","2")=="Controlling vehicle 2"&&c->vehicle().first_winch(),"tow switch");
    const auto id=*c->vehicle().first_winch();
    check(c->command("winch_attach",std::to_string(id))=="Cargo attached"&&c->cargo_owner()==2,"shared physical attachment");
    for(unsigned i=0;i<15;++i)check(c->tick({0,0,true}),"pickup tick");
    check(c->mission()->completed()==1&&c->arena().world().body_count()==count,"pickup objective");
    check(c->select(1)&&c->cargo_owner()==2,"switch keeps cargo");
    check(c->command("convoy_follow")=="Unselected vehicles follow"&&c->following(),"follow");
    check(c->tick({0,0,true})&&c->cargo_owner()==2,"follower holds attached load");
    check(c->command("convoy_hold")=="Unselected vehicles hold"&&!c->following(),"hold");
    check(c->select(2)&&c->command("winch_release",std::to_string(id))=="Cargo released"&&!c->cargo_owner()&&
          c->vehicle().cargo_free(ConvoySession::cargo_id),"release shared cargo");
    check(c->select(3)&&c->vehicle().gripper_ids().size()==1,"carrier switch");
    auto frame=c->advance(std::chrono::nanoseconds(8333334),{});check(frame&&frame->ticks==1,"convoy render");
    auto fresh=ConvoySession::create(*draft);check(fresh&&fresh->mission()->completed()==0&&!fresh->cargo_owner(),"restart");
    auto route=ConvoySession::create(*draft,true);
    check(route&&route->route()&&route->credits()==100&&route->mission()->total()==6,"service freight route");
    check(route->arena().world().body(1003)!=nullptr&&route->active_cargo()==1000,"two real cargo bodies");
    check(route->command("convoy_follow_one","1")=="Vehicle unavailable","cannot order manual cab");
    check(route->command("convoy_follow_one","2")=="Vehicle follows"&&route->following(2)&&!route->following(3),"individual follow");
    check(route->command("convoy_hold_one","2")=="Vehicle holds"&&!route->following(2),"individual hold");
    check(route->command("convoy_follow_one","3")=="Vehicle follows"&&route->select(3)&&!route->following(3),"manual selection clears follow");
    check(route->command("match_service")=="Stop on the green service pad with damaged attached parts"&&route->credits()==100,"invalid service no charge");
    check(route->select(2)&&route->command("winch_attach",std::to_string(*route->vehicle().first_winch()))=="Cargo attached","active cargo pickup");
    check(route->cargo_owner(1000)==2&&!route->cargo_owner(1003),"separate cargo custody");
    check(route->command("match_service")=="Release cargo before service"&&route->credits()==100,"loaded service blocked");
    check(route->command("convoy_status").starts_with("CONVOY STATUS\n"),"status");
    for(unsigned i=0;i<15;++i)check(route->tick({0,0,true}),"route tick");
    check(route->mission()->completed()==1&&route->active_cargo()==1000,"route initial pickup");
    check(route->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"route rendering");
    auto supplyMap=convoy_supply_route();
    check(cv::maps::valid(supplyMap)&&supplyMap.goals.size()==9,"supply route valid");
    auto supplyBytes=cv::maps::encode(supplyMap);cv::maps::Definition supplyDecoded;
    check(supplyBytes&&cv::maps::decode(*supplyBytes,supplyDecoded)&&cv::maps::encode(supplyDecoded)==supplyBytes,"supply map roundtrip");
    ConvoySupply ledger;unsigned credits=25;
    check(!ledger.observe(0,credits)&&!ledger.observe(2,credits)&&credits==25,"no premature supply");
    check(ledger.observe(3,credits)&&credits==100&&ledger.delivered,"delivery credits");
    check(!ledger.observe(4,credits)&&credits==100,"no repeat credit");
    credits=10;check(!ledger.observe(9,credits)&&credits==10,"spent credits not restored twice");
    ConvoySupply cap;credits=80;check(cap.observe(3,credits)&&credits==100,"supply cap");
    check(convoy_control_choice(2,{{1,true},{2,true},{3,true}})==2,"keep healthy manual cab");
    check(convoy_control_choice(2,{{1,true},{2,false},{3,true}})==1,"deterministic emergency cab");
    check(convoy_control_choice(1,{{1,false},{2,false},{3,false}})==0,"all disabled");
    auto supply=ConvoySession::create(*draft,false,true);
    check(supply&&supply->route()&&supply->supply_route()&&!supply->supplied()&&supply->credits()==25&&supply->active_cargo()==1004,"supply session");
    check(supply->arena().world().body(1004)!=nullptr&&supply->arena().world().body(1000)!=nullptr,"physical distinct supplies");
    check(supply->select(2)&&supply->command("winch_attach",std::to_string(*supply->vehicle().first_winch()))=="Cargo attached","supply pickup");
    for(unsigned i=0;i<15;++i)check(supply->tick({0,0,true}),"supply pickup physics");
    check(supply->mission()->completed()==1&&supply->credits()==25&&!supply->supplied(),"pickup alone gives no credit");
    check(supply->command("match_service")=="Release cargo before service","supply carrier service blocked");
    check(supply->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"supply render");
    check(supply->command("convoy_status").ends_with("\tPending\t0"),"supply status");
    // Normal cargo interfaces cannot attach vehicles; the explicit
    // recovery interface also rejects live and self targets.
    auto testArena=Arena::create(convoy_recovery_yard());
    auto towDraft=cv::engineering::preset("tow");
    check(testArena&&towDraft&&testArena->spawn(1,*towDraft,{0,1,0})&&testArena->spawn(2,*draft,{0,1,-7}),"recovery fixture");
    auto towPart=*testArena->vehicle(1)->first_winch();
    auto targetBody=testArena->vehicle(2)->root_id();
    check(!testArena->winch_attach(1,towPart,targetBody)&&!testArena->recovery_attach(1,towPart,2)&&!testArena->recovery_attach(1,towPart,1),"live/self tow rejected");
    check(testArena->disable_recovery_cab(2)&&!testArena->vehicle(2)->cab_operational(),"actual cab destruction");
    targetBody=testArena->recovery_body(2);
    check(targetBody&&testArena->world().body(targetBody),"surviving chassis selected");
    check(!testArena->winch_attach(1,towPart,targetBody),"normal cargo still rejects casualty");
    // Positive physical rope attachment; test positions preserve the
    // vehicle assemblies. No gameplay or wire teleport command.
    check(testArena->recovery_attach(1,towPart,2),"physical recovery attachment");
    check(testArena->vehicle(1)->cargo_attached(targetBody)&&!testArena->vehicle(1)->cargo_free(targetBody),"recovery constraint");
    check(!testArena->recovery_attach(1,towPart,2),"duplicate tow refused");
    for(unsigned i=0;i<12;++i)check(testArena->step({{1,{0,0,true}}}).has_value(),"recovery rope physics");
    check(testArena->vehicle(1)->cargo_attached(targetBody),"rope survives initial physics");
    cv::maps::Definition fixture;
    const auto start=testArena->world().body(targetBody)->pose().center;
    const Vec3 delta{0,0,20},destination=start+delta;
    fixture.goals={{targetBody,start,3,3,100,0,cv::maps::CargoCondition::attached},
        {targetBody,destination,3,3,2,0.25,cv::maps::CargoCondition::attached},
        {targetBody,destination,3,3,0.5,1,cv::maps::CargoCondition::released}};
    cv::maps::Mission testMission(fixture);
    testMission.tick(*testArena->vehicle(1),1.0/120);
    check(testMission.completed()==1,"pickup counted");
    check(testArena->test_place(1,testArena->vehicle(1)->body().pose().center+delta)&&
          testArena->test_place(2,testArena->vehicle(2)->body().pose().center+delta),"controlled delivery positions");
    for(unsigned i=0;i<30;++i)testMission.tick(*testArena->vehicle(1),1.0/120);
    check(testMission.completed()==2,"transport stage counted");
    for(unsigned i=0;i<120;++i)testMission.tick(*testArena->vehicle(1),1.0/120);
    check(testMission.completed()==2,"attached load cannot finish");
    check(testArena->winch_release(1,towPart)&&testArena->vehicle(1)->cargo_free(targetBody),"physical release");
    for(unsigned i=0;i<120;++i)testMission.tick(*testArena->vehicle(1),1.0/120);
    check(testMission.result()==cv::maps::Result::success&&testMission.career_record().has_value(),"released recovery goal completed");
    auto recovery=ConvoySession::create(*draft,false,false,true);
    check(recovery&&recovery->recovery()&&recovery->mission()->total()==3,"recovery session");
    check(!recovery->arena().vehicle(3)->cab_operational()&&recovery->active_cargo()==recovery->arena().recovery_body(3),"actual disabled vehicle goal");
    check(!recovery->career_record(),"running convoy record rejected");
    check(!recovery->select(3)&&recovery->select(2),"disabled cab not selectable");
    auto recoveryWinch=*recovery->vehicle().first_winch();
    check(recovery->command("grip_close","1")=="Use winch for vehicle recovery","gripper refused");
    // Run native physics with the damaged body; attaching and completing
    // the full route depend on approach/line of sight and driver control.
    for(unsigned i=0;i<30;++i)check(recovery->tick({0,0,true}),"recovery physical tick");
    check(recovery->mission()->completed()==0&&!recovery->cargo_owner(),"no unearned recovery");
    check(recovery->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"recovery rendering");
    check(recovery->command("winch_release",std::to_string(recoveryWinch))=="No attached cargo","release without attachment");
    auto maintenance=ConvoySession::create(*draft,false,false,false,true);
    check(maintenance&&maintenance->maintenance_pending()&&maintenance->selected()==2&&maintenance->credits()==60,"maintenance session");
    check(maintenance->maintenance_damage()>0&&maintenance->vehicle().block_integrity()<1&&maintenance->active_cargo()==0,"actual repair required");
    auto maintenanceWinch=*maintenance->vehicle().first_winch();
    check(maintenance->command("winch_attach",std::to_string(maintenanceWinch))=="Repair the tow truck before loading cargo","repair gate");
    check(maintenance->select(1)&&maintenance->command("match_service")=="Select the damaged tow truck first","wrong vehicle refused");
    check(maintenance->select(2),"select damaged tow");
    const auto beforeRepair=maintenance->maintenance_damage();
    for(unsigned i=0;i<2&&maintenance->maintenance_pending();++i)maintenance->command("match_service");
    check(!maintenance->maintenance_pending()&&maintenance->maintenance_damage()<1e-6&&maintenance->vehicle().block_integrity()>0.99999,"paid repair unlocks cargo");
    check(maintenance->credits()<60&&maintenance->credits()>=60-std::ceil(beforeRepair)-1&&maintenance->services()>0,"repair ledger");
    check(maintenance->active_cargo()==1000&&maintenance->mission()->completed()==0&&!maintenance->career_record(),"repair is not delivery");
    const auto balance=maintenance->credits();
    check(maintenance->command("match_service").starts_with("Stop on")&&maintenance->credits()==balance,"no charge after full repair");
    check(maintenance->command("convoy_status").ends_with("\tRepaired\t0"),"maintenance status");
    check(maintenance->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"maintenance frame");
    auto workshop=ConvoySession::create(*draft,false,false,false,false,true);
    check(workshop&&workshop->overhaul()&&workshop->maintenance_pending()&&workshop->credits()==120,"workshop scenario");
    check(!workshop->vehicle().damage().destroyed().empty()&&workshop->overhaul_price()==80,"real destroyed component");
    const auto originalDesign=workshop->vehicle().design();
    const auto otherRoot=workshop->arena().vehicle(1)->root_id();
    const auto otherCenter=workshop->arena().vehicle(1)->body().pose().center;
    check(workshop->command("match_service")=="Use workshop overhaul for destroyed parts","ordinary repair not reconstruction");
    check(workshop->select(1)&&workshop->command("convoy_overhaul")=="Select the damaged tow truck first"&&workshop->credits()==120,"wrong player rejected");
    check(workshop->select(2)&&workshop->command("convoy_overhaul")=="Workshop overhaul complete; freight objective unlocked","transactional reconstruction");
    check(workshop->vehicle().damage().destroyed().empty()&&workshop->vehicle().block_integrity()>0.99999&&workshop->vehicle().design()==originalDesign,"original design restored");
    check(workshop->arena().vehicle(1)->root_id()==otherRoot&&norm(workshop->arena().vehicle(1)->body().pose().center-otherCenter)<1e-8,"other vehicle unchanged");
    check(workshop->credits()==40&&workshop->services()==1&&workshop->active_cargo()==1000,"single purchase");
    check(workshop->command("convoy_overhaul")=="No workshop overhaul required"&&workshop->credits()==40,"no repeated purchase");
    check(workshop->tick({0,0,true})&&workshop->mission()->completed()==0&&!workshop->career_record(),"new vehicle shares world and no free completion");
    auto rollback=Arena::create(convoy_recovery_yard());
    check(rollback&&rollback->spawn(1,*towDraft,{0,1,0})&&rollback->prepare_overhaul_damage(1),"rollback fixture");
    auto oldIds=rollback->vehicle(1)->owned_bodies();
    check(!rollback->workshop_overhaul(1,{100,1,0})&&rollback->vehicle(1)->owned_bodies()==oldIds&&!rollback->vehicle(1)->damage().destroyed().empty(),"remote reconstruction refused without mutation");
    check(rollback->workshop_overhaul(1,{0,1,0})&&rollback->vehicle(1)->damage().destroyed().empty(),"local reconstruction");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("convoy_start")=="OK PLAY"&&wb->convoy().has_value(),"workbench");
    const auto before=wb->design();
    check(wb->command("convoy_select","2")=="Controlling vehicle 2"&&wb->command("edit")=="OK EDIT"&&!wb->convoy()&&wb->design()==before,"draft preserved");
    check(wb->command("convoy_route")=="OK PLAY"&&wb->convoy()->route(),"route workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"route draft preserved");
    check(wb->command("convoy_supply")=="OK PLAY"&&wb->convoy()->supply_route(),"supply workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"supply draft preserved");
    check(wb->command("convoy_recovery")=="OK PLAY"&&wb->convoy()->recovery(),"recovery workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"recovery draft preserved");
    check(wb->command("convoy_maintenance")=="OK PLAY"&&wb->convoy()->maintenance(),"maintenance workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"maintenance draft preserved");
    check(wb->command("convoy_workshop")=="OK PLAY"&&wb->convoy()->overhaul(),"workshop workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"workshop draft preserved");
    std::cout<<"convoy shared cargo, switching and session checks passed\n";
}
