#include "arena.h"
#include "play_session.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
cv::frame::Design design(bool battery=true){
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design d;d.blocks=demo->vehicle().design();
    check(dm::add_part(d.blocks,"gripper",{0,1,-1},2)==dm::Fault::none,"rear grip");
    if(battery)check(dm::add_part(d.blocks,"battery",{0,2,-1})==dm::Fault::none,"battery");
    return d;
}
PropDesc cargo(BodyId id=1000){return {id,PropKind::crate,{0,2,-2.4},{0.5,0.5,0.5},20,{}};}
int main(){
    constexpr double dt=1.0/120;
    World w;auto a=Body::box({0,2,0},{0.5,0.5,0.5},20),b=Body::box({0,2,2},{0.5,0.5,0.5},20);
    check(a&&b&&w.add_body(1,std::move(*a))&&w.add_body(2,std::move(*b)),"fixed bodies");
    auto slot=w.grip(1,2,{0,2,1.5},10000);check(bool(slot),"fixed joint");
    check(!w.command_actuator(*slot,0,1),"not motor actuator");
    check(w.body(2)->add_impulse({20,0,0},w.body(2)->pose().center),"load");
    for(int i=0;i<120;++i)check(bool(w.step(dt,{})),"fixed tick");
    const auto& joint=w.actuators()[*slot];
    check(!joint.broken&&norm(w.body(1)->point_from_local(joint.local_a)-w.body(2)->point_from_local(joint.local_b))<0.1,"fixed anchor");
    check(norm(rotation_error(*w.body(1),*w.body(2),joint))<0.1,"rotation held");
    check(w.release_grip(*slot)&&w.grip(1,2,{0,2,1.5},0.01,slot)==slot,"reuse");
    check(w.body(2)->add_impulse({500,0,0},w.body(2)->pose().center)&&w.step(dt,{})&&w.actuators()[*slot].broken,"overload");
    check(w.remove_bodies({2})&&w.step(dt,{}),"broken removed endpoint safe");
    auto d=design();auto v=Vehicle::create_hybrid(d);check(bool(v),"vehicle");
    v->collision_damage(false);auto ids=v->gripper_ids();check(ids.size()==1,"registered");
    const auto id=ids.front(),battery=d.blocks.parts.back().id;
    check(v->add_prop(cargo())&&v->grip_close(id,1000)&&!v->grip_close(id),"queue once");
    check(v->grip_state(id)->queued&&!v->grip_state(id)->attached,"defer to tick");
    const auto charge=v->energy().charge(battery);
    check(v->step(dt)&&v->grip_state(id)->attached&&v->grip_state(id)->cargo==1000,"powered close");
    for(int i=0;i<60;++i)check(bool(v->step(dt)),"carry tick");
    check(v->grip_state(id)->attached&&v->energy().charge(battery)<charge,"powered hold");
    check(v->grip_open(id)&&!v->grip_state(id)->attached,"release");
    auto dry=Vehicle::create_hybrid(design(false));check(dry&&dry->add_prop(cargo())&&dry->grip_close(id),"unpowered request");
    check(dry->step(dt)&&!dry->grip_state(id)->attached&&!dry->grip_state(id)->queued,"no free grip");
    auto blocked=Vehicle::create_hybrid(d);
    check(blocked&&blocked->add_prop(cargo())&&blocked->add_obstacle(1001,{0,2,-1.7},{0.3,0.3,0.06}),"wall");
    check(!blocked->grip_close(id),"blocked ray");
    auto broken=Vehicle::create_hybrid(d);check(broken&&broken->add_prop(cargo())&&broken->grip_close(id)&&broken->step(dt),"destroy fixture");
    check(broken->hit_part(id,10000)&&!broken->grip_state(id)->attached,"fracture release");
    cv::maps::Definition map;map.objects.push_back({cargo(),false});
    auto arena=Arena::create(map);
    check(arena&&arena->spawn(1,d,{0,1,0})&&arena->spawn(2,d,{8,1,0}),"shared arena");
    check(!arena->grip_close(99,id,1000)&&!arena->grip_close(1,id,arena->vehicle(2)->root_id()),"ownership");
    check(arena->grip_close(1,id,1000)&&arena->step()&&arena->vehicle(1)->grip_state(id)->attached,"shared grip");
    check(arena->remove(1)&&arena->world().body(1000)&&arena->step(),"disconnect safe");
    auto session=cv::play::Session::from_map(map,d);check(bool(session),"session");
    check(session->equipment_list().find("\tgripper\n")!=std::string::npos,"list");
    check(session->equipment_command("grip_close","-1")=="Invalid part ID","invalid command");
    std::cout<<"cargo equipment checks passed\n";
}
