#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){auto id=b.next_id;check(cv::domain::add_part(b,kind,p)==cv::domain::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0});auto connector=add("block",{0,1,1});auto motor=add("motor",{0,1,2});
    auto wheel=add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});
    add("wheel_free",{-1,1,2});add("wheel_free",{1,1,2});
    auto v=Vehicle::create(b);check(bool(v),"vehicle");
    const auto root=v->root_id();
    const double mass=1/v->body().inverse_mass();
    check(v->hit_part(motor,1)&&v->damage().health(motor)<1&&v->world().body_count()==1,"partial damage");
    check(v->hit_part(connector,10000),"live split");
    check(v->world().body_count()==3&&v->part_owner(cab)==root&&v->part_owner(motor)!=root,"owners");
    double total=0;
    for(auto id:{cab,connector,motor})total+=1/v->world().body(*v->part_owner(id))->inverse_mass();
    check(std::abs(total-mass)<1e-8,"mass conserved");
    check(v->wheels().size()==4&&v->design()==b&&!v->energy().alive(connector),"runtime data");
    auto step=v->step(1.0/120,{1,0,false});
    check(step&&step->motor_force==0,"detached motor cannot drive root");
    check(v->hit_part(wheel,10000)&&v->wheels().size()==3&&v->world().body_count()==4,"wheel detaches");
    check(!v->hit_part(wheel,1),"repeat rejected");
    for(int i=0;i<120;++i)check(bool(v->step(1.0/120)),"fragments step");
    auto split=Vehicle::create(b);check(bool(split),"second vehicle");
    check(split->break_rigid_bond(connector,motor)&&split->world().body_count()==2,"live bond split");
    check(!split->break_rigid_bond(cab,motor),"nonadjacent");
    auto dead=Vehicle::create(b);check(bool(dead)&&dead->hit_part(cab,10000),"cab destruction");
    auto dr=dead->step(1.0/120,{1,1,true});check(dr&&dr->motor_force==0,"cab disabled");
    World w;
    auto p=Body::box({0,2,0},{0.5,0.5,0.5},10);
    auto q=Body::box({0,2,2},{0.5,0.5,0.5},10);
    check(p&&q&&w.add_body(1,*p)&&w.add_body(2,*q)&&w.pin(1,2,{0,2,1}),"pin");
    auto moved=Body::box({0.1,2,0},{0.4,0.4,0.4},5);
    check(moved&&w.replace_body(1,{{1,*p},{3,*moved}},{{false,0,3,2,false}}),"remap");
    check(w.pins()[0].a==3&&norm(w.body(3)->point_from_local(w.pins()[0].local_a)-Vec3{0,2,1})<1e-8,"anchor preserved");
    check(!w.replace_body(1,{{3,*p}},{}),"invalid replacement");
    std::cout<<"live fracture checks passed\n";
}
