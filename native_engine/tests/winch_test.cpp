#include "arena.h"
#include "play_session.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
cv::frame::Design design(bool battery){
    auto demo=cv::play::Session::create();check(bool(demo),"demo");
    cv::frame::Design d;d.blocks=demo->vehicle().design();
    check(dm::add_part(d.blocks,"winch",{0,1,-1})==dm::Fault::none,"winch part");
    if(battery)check(dm::add_part(d.blocks,"battery",{0,2,-1})==dm::Fault::none,"battery");
    return d;
}
int main(){
    auto d=design(true);auto v=Vehicle::create_hybrid(d);check(bool(v),"vehicle");
    v->collision_damage(false);
    const auto id=v->first_winch();check(bool(id),"winch registered");
    const auto battery=d.blocks.parts.back().id;
    check(v->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}}),"cargo");
    check(v->add_prop({1001,PropKind::crate,{0,2,-15},{0.5,0.5,0.5},20,{}}),"distant cargo");
    check(!v->winch_attach(*id,1001)&&!v->winch_attach(*id,v->root_id()),"range and ownership");
    check(v->winch_attach(*id),"nearest cargo");
    auto state=v->winch_state(*id);check(state&&state->attached&&state->cargo==1000,"cargo state");
    const auto length=state->length,charge=v->energy().charge(battery);
    check(!v->winch_attach(*id)&&!v->winch_target(*id,0),"reject duplicate/invalid");
    check(v->winch_target(*id,length-0.8),"reel target");
    for(int i=0;i<60;++i)check(bool(v->step(1.0/120)),"powered tick");
    state=v->winch_state(*id);
    check(state&&state->attached&&state->length<length-0.1&&v->energy().charge(battery)<charge,"powered shortening");
    check(v->winch_release(*id)&&!v->winch_state(*id)->attached,"release");
    const auto slots=v->world().ropes().size();
    // Fresh stationary vehicle avoids moving test cargo leaving reach.
    auto reuse=Vehicle::create_hybrid(d);check(bool(reuse),"reuse fixture");
    check(reuse->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}}),"reuse cargo");
    for(int i=0;i<300;++i)check(reuse->winch_attach(*id)&&reuse->winch_release(*id),"rearm same slot");
    check(reuse->world().ropes().size()==slots,"bounded released slots");
    check(reuse->winch_attach(*id)&&reuse->hit_part(*id,10000),"destroy winch");
    check(!reuse->winch_state(*id)->attached,"fracture releases cable");
    auto dry=Vehicle::create_hybrid(design(false));check(bool(dry),"unpowered vehicle");
    check(dry->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}})&&dry->winch_attach(*id),"manual attach");
    const double before=dry->winch_state(*id)->length;
    check(dry->winch_target(*id,before-0.5),"unpowered target");
    for(int i=0;i<12;++i)check(bool(dry->step(1.0/120)),"unpowered tick");
    check(dry->winch_state(*id)->length==before,"no free energy");
    auto blocked=Vehicle::create_hybrid(d);check(bool(blocked),"occlusion fixture");
    check(blocked->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}})&&blocked->add_obstacle(1002,{0,1.8,-3},{1,1,0.25}),"wall");
    check(!blocked->winch_attach(*id),"wall blocks attachment");
    cv::maps::Definition map;
    map.objects.push_back({{1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}},false});
    auto a=Arena::create(map);check(a&&a->spawn(1,d,{0,1,0})&&a->spawn(2,d,{5,1,0}),"shared cargo");
    check(!a->winch_attach(99,*id,1000)&&!a->winch_attach(1,*id,a->vehicle(2)->root_id()),"host ownership");
    check(a->winch_attach(1,*id,1000)&&!a->winch_attach(2,*id,1000),"exclusive ownership");
    check(a->remove(1)&&a->world().body(1000)&&a->world().ropes().back().broken,"disconnect releases cargo");
    check(a->step().has_value(),"world remains valid");
    std::cout<<"winch checks passed\n";
}
