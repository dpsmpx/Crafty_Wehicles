#include "workbench.h"
#include "arena.h"
#include "bot_navigation.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
static void turret_controls(){
    constexpr double dt=1.0/120;
    const auto pi=std::acos(-1.0),step=75*pi/180*dt;
    auto d=cv::engineering::tracked_rover();
    check(bool(d),"turret fixture");
    auto rotated=*d;
    for(auto& p:rotated.blocks.parts)if(p.kind=="turret")p.yaw=1;
    auto v=Vehicle::create_hybrid(rotated);
    check(bool(v)&&v->has_turret(1)&&!v->has_turret(2),"rotated turret");
    const auto id=v->weapon_states().front().part;
    for(int i=0;i<20;++i)v->request_traverse(1,TurretAim::camera(pi));
    check(v->turret_angle(id)==0&&v->step(dt)&&std::abs(*v->turret_angle(id)+step)<1e-8,
          "one traverse budget per physics tick in mount coordinates");
    v->request_traverse(2,TurretAim::camera(0));
    check(v->step(dt)&&std::abs(*v->turret_angle(id)+step)<1e-8,"inactive group unchanged");
    check(v->aim_weapon(id,pi-step/2),"start near seam");
    v->request_traverse(1,{{-1,0,0.03},false});
    check(v->step(dt)&&*v->turret_angle(id)<-3.1,"shortest path across seam");
    auto arena=Arena::create();
    check(arena&&arena->spawn(1,*d,{0,1,0})&&arena->spawn(2,*d,{0,1,18}),"lock arena");
    cv::play::TargetLock lock;
    check(lock.acquire(*arena,1,pi)&&lock.target()==2,"visible rival in range");
    check(arena->set_team(1,1)&&arena->set_team(2,1),"assign ally");
    lock.update(*arena,1,6);
    check(!lock.target()&&!lock.acquire(*arena,1,pi),"never lock ally");
    check(arena->set_team(2,2)&&lock.acquire(*arena,1,pi)&&arena->spawn(3,*d,{0,1,9}),"intervening vehicle");
    lock.update(*arena,1,12);
    check(!lock.target(),"occlusion cancels instead of switching");
    check(lock.acquire(*arena,1,pi)&&lock.target()==3&&arena->disable_recovery_cab(3),"knockout");
    lock.update(*arena,1,13);
    check(!lock.target(),"disabled rival released immediately");
    check(arena->remove(2)&&arena->remove(3)&&arena->spawn(4,*d,{0,1,50})&&
          !lock.acquire(*arena,1,pi),"beyond range");

    auto ordinary=cv::play::MatchSession::create(*d,cv::play::MatchMode::duel);
    check(ordinary&&ordinary->command("weapon_lock")=="Target locked"&&
          ordinary->command("weapon_select","2")=="Pulse group 2"&&!ordinary->locked_target(),
          "ordinary match lock is group scoped");
    check(ordinary->command("weapon_lock")=="Select a turret group","no empty group lock");
    auto rover=Vehicle::create_hybrid(*cv::engineering::preset("pulse_rover"));
    check(bool(rover),"sandbox fixture");
    cv::play::Session session(std::move(*rover));
    session.camera.yaw=pi/2;
    check(!session.camera_aim()&&session.weapon_command("weapon_camera","")=="Select a turret group"&&
          session.weapon_command("weapon_select","2")=="Pulse group 2"&&
          session.weapon_command("weapon_camera","")=="Camera aim ON","opt in on turret group");
    check(bool(session.advance(std::chrono::nanoseconds(8333334),{})),"sandbox tick");
    const auto weapons=session.vehicle().weapon_states();
    check(!weapons[0].aim&&std::abs(weapons[1].aim+step)<1e-8,"fixed gun unaffected");
    check(session.weapon_command("weapon_center",std::to_string(weapons[1].part))=="Aim updated"&&
          !session.camera_aim(),"manual control takes over");
    check(session.weapon_command("weapon_scope","")=="Scope ON"&&session.camera_aim(),"scope from manual");
    session.camera_input(0.3,-1,1);
    check(session.advance(std::chrono::milliseconds(25),{})&&
          session.vehicle().turret_elevation(weapons[1].part)>0&&
          session.vehicle().turret_elevation(weapons[0].part)==0,"only turret elevates");
    check(session.weapon_command("weapon_select","1")=="Pulse group 1"&&!session.scoped()&&!session.camera_aim()&&
          session.weapon_command("weapon_scope","")=="Select a turret group","group change restores manual mode");

    auto raised=Vehicle::create_hybrid(*d);
    check(bool(raised),"elevation fixture");
    auto aim=TurretAim::camera(pi);
    aim.elevation=1.0;
    for(int i=0;i<100;++i){
        raised->request_traverse(1,aim);
        check(bool(raised->step(dt)),"raise gun");
    }
    const auto port=raised->weapon_states().front().part;
    check(raised->turret_elevation(port)<=TurretAim::raise_limit&&
          raised->turret_elevation(port)>19*TurretAim::degree,"upper stop");
    raised->request_traverse(1,aim);
    check(raised->fire_group(1),"fire elevated");
    const auto report=raised->step(dt);
    const auto projected=raised->turret_sights(1,Ground{});
    check(report&&report->pulse_events.size()==1&&projected.size()==1&&
          norm(report->pulse_events.front().end-projected.front().ray.end)<1e-8&&
          projected.front().ray.end.y-projected.front().ray.start.y>12,"elevated preview and shot agree");
    aim.elevation=-1.0;
    for(int i=0;i<120;++i){
        raised->request_traverse(1,aim);
        check(bool(raised->step(dt)),"lower gun");
    }
    check(raised->turret_elevation(port)>=TurretAim::depression&&
          raised->turret_elevation(port)<-9*TurretAim::degree,"lower stop");
}
int main(){
    turret_controls();
    constexpr double dt=1.0/120;
    World wall;Ground ground;
    check(wall.add_obstacle(100,{0,2,4},{1,1,0.5}),"occluder");
    auto hit=trace_pulse(wall,ground,{0,2,0},{0,0,1},10,25);
    check(hit.blocked&&hit.target==100&&std::abs(hit.end.z-3.5)<1e-8,"nearest solid");
    auto earth=trace_pulse(wall,ground,{0,2,0},{0,-1,0},10,25);
    check(earth.blocked&&earth.target==0&&std::abs(earth.end.y)<0.001,"terrain");
    auto draft=cv::engineering::preset("pulse_rover");check(bool(draft),"preset");
    auto v=Vehicle::create_hybrid(*draft);check(bool(v),"vehicle");
    auto states=v->weapon_states();check(states.size()==2&&states[0].group==1&&states[1].group==2,"groups");
    check(!v->fire_group(0)&&!v->fire_group(5)&&!v->fire_group(3),"group validation");
    check(v->aim_weapon(states[1].part,0.5)&&!v->aim_weapon(states[0].part,0.5),"turret only");
    check(v->add_prop({1000,PropKind::crate,{0,1.7,8},{1,1.7,1},20,{}}),"target");
    check(v->fire_group(1)&&v->fire_group(1),"coalesced input");
    auto tick=v->step(dt);check(tick&&tick->pulses==1&&tick->pulse_hits==1&&v->weapon_states()[0].loaded==7,"pulse and hit");
    check(v->fire_group(1)&&v->step(dt)&&v->weapon_states()[0].loaded==7,"cooldown");
    check(v->reload_group(1),"reload");
    for(int i=0;i<210;++i)check(bool(v->step(dt)),"reload tick");
    check(v->weapon_states()[0].loaded==8&&v->weapon_states()[0].reserve==39,"charge conservation");
    auto powered=*draft;
    for(auto& p:powered.blocks.parts)if(p.kind=="pulse")p.settings["weapon_config"]={{"group",1.0},{"powered",true}};
    auto p=Vehicle::create_hybrid(powered);check(p&&p->fire_group(1)&&p->step(dt)&&p->weapon_states()[0].loaded==8,"no energy no pulse");
    check(p->ready_pulse_previews(ground).size()==1,"unpowered preview excludes empty circuit");
    check(cv::domain::add_part(powered.blocks,"battery_large",{0,2,0})==cv::domain::Fault::none,"battery");
    p=Vehicle::create_hybrid(powered);check(p&&p->fire_group(1)&&p->step(dt)&&p->weapon_states()[0].loaded==7,"powered pulse");
    auto target=cv::engineering::preset("rover");check(bool(target),"target blueprint");
    check(cv::domain::add_part(target->blocks,"armor",{0,2,0})==cv::domain::Fault::none,"armor");
    const auto armor=target->blocks.parts.back().id;
    auto arena=Arena::create();check(arena&&arena->spawn(1,*draft,{0,1,0})&&arena->spawn(2,*target,{0,1,12}),"arena");
    const auto before=arena->vehicle(1)->weapon_states();
    const auto choice=cv::play::bot_pulse_choice(*arena,1);
    check((choice.fire&1u)!=0&&choice.reload==0,"visible opponent group request");
    check(arena->vehicle(1)->weapon_states()[0].loaded==before[0].loaded,"preview does not consume ammo");
    check(arena->set_team(1,1)&&arena->set_team(2,1)&&!(cv::play::bot_pulse_choice(*arena,1).fire&1u),"allied preview excluded");
    check(arena->set_team(2,2),"restore opposition");
    auto blocked_map=cv::engineering::pulse_yard();
    check(cv::maps::valid(blocked_map),"original training map valid");
    blocked_map.objects.clear();blocked_map.goals.clear();
    // Training target references must not survive removal of their bodies.
    check(!cv::maps::valid(blocked_map)&&!Arena::create(blocked_map),"dangling target references rejected");
    blocked_map.targets.clear();
    blocked_map.objects.push_back({{1000,PropKind::platform,{0,2,6},{5,2,0.5},100,{}},true});
    check(cv::maps::valid(blocked_map),"obstruction fixture valid");
    auto blocked=Arena::create(blocked_map);
    check(bool(blocked),"blocked preview arena");
    check(blocked->spawn(1,*draft,{0,1,0}),"blocked preview source");
    check(blocked->spawn(2,*target,{0,1,12}),"blocked preview opponent");
    const auto previews=blocked->vehicle(1)->ready_pulse_previews(blocked->ground());
    const auto first=std::find_if(previews.begin(),previews.end(),[](const auto& entry){return entry.first==1;});
    check(first!=previews.end()&&first->second.blocked&&first->second.target==1000,"preview intersects fixture obstruction");
    check(!(cv::play::bot_pulse_choice(*blocked,1).fire&1u),"solid obstruction blocks preview");
    check(blocked->vehicle(1)->weapon_states()[0].loaded==before[0].loaded,"blocked preview preserves ammo");
    check(!arena->fire_group(9,1)&&arena->fire_group(1,1),"host command");
    auto report=arena->step();check(report&&report->vehicles.at(1).pulse_hits==1&&arena->vehicle(2)->damage().health(armor)<1&&
        arena->vehicle(2)->damage().health(armor)>0.9,"armored game damage");
    check(!(cv::play::bot_pulse_choice(*arena,1).fire&1u),"cooldown blocks preview request");
    auto map=cv::engineering::pulse_yard();check(cv::maps::valid(map)&&cv::maps::encode(map).has_value(),"training map");
    std::cout<<"arcade pulse groups, charges, power and shared world checks passed\n";
}
