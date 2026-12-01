#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body cube(Vec3 position){
    cv::domain::Cluster c;c.properties.mass=12;c.properties.inertia={2,2,2,0,0,0};c.shapes.push_back({1,{0,0,0},12});
    auto b=Body::create(c,position);check(bool(b),"cube");return std::move(*b);
}
constexpr double dt=1.0/120;
int main(){
    for(auto kind:{JointKind::hinge,JointKind::slider}){
        World w;check(w.add_body(1,cube({0,2,0}))&&w.add_body(2,cube({0,2,1})),"bodies");
        auto j=w.actuator(1,2,kind,{0,2,0.5},kind==JointKind::hinge?Vec3{0,1,0}:Vec3{0,0,1},0,1,1,1500);
        check(bool(j)&&w.command_actuator(*j,0.7,1),"command");
        for(int i=0;i<360;++i)check(bool(w.step(dt,{})),"step");
        check(std::abs(w.actuator_position(*j)-0.7)<0.08,"target reached");
        check(!w.actuators()[*j].broken,"joint alive");
        check(w.command_actuator(*j,5,1)&&w.actuators()[*j].target==1,"clamped target");
        for(int i=0;i<360;++i)check(bool(w.step(dt,{})),"limit step");
        check(w.actuator_position(*j)<1.06&&w.actuator_position(*j)>0.9,"travel limit");
        check(!w.command_actuator(*j,0,2),"invalid power");
    }
    World off;check(off.add_body(1,cube({0,2,0}))&&off.add_body(2,cube({0,2,1})),"unpowered bodies");
    auto j=off.actuator(1,2,JointKind::slider,{0,2,0.5},{0,0,1},0,1,1,1000);
    check(j&&off.command_actuator(*j,1,0),"unpowered");
    for(int i=0;i<120;++i)check(bool(off.step(dt,{})),"off step");
    check(std::abs(off.actuator_position(*j))<1e-6,"no power no movement");
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p,unsigned yaw=0){
        auto id=b.next_id;check(cv::domain::add_part(b,kind,p,yaw)==cv::domain::Fault::none,"part");return id;
    };
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2})for(int z=-1;z<=1;++z)add("wheel_drive",{x,0,z});
    auto forward=std::find_if(cv::domain::bases.begin(),cv::domain::bases.end(),[](auto r){return r.z==cv::vehicle::Cell{0,1,0};});
    auto backward=std::find_if(cv::domain::bases.begin(),cv::domain::bases.end(),[](auto r){return r.z==cv::vehicle::Cell{0,-1,0};});
    auto piston=add("piston",{-1,1,0},static_cast<unsigned>(forward-cv::domain::bases.begin()));
    add("actuator_head",{-1,2,0},static_cast<unsigned>(backward-cv::domain::bases.begin()));
    auto battery=add("battery",{-1,1,-1});
    auto sensor=add("sensor_position",{-1,1,1});
    for(auto& p:b.parts){
        if(p.id==piston)p.settings["logic"]={{"a",1.0}};
        if(p.id==sensor)p.settings["logic"]={{"a",1.0},{"out",2.0}};
    }
    auto v=Vehicle::create(b);check(v&&v->world().actuators().size()==1,"vehicle piston");
    v->logic().set_enabled(false);check(v->set_actuator_target(piston,0.65),"manual target");
    for(int i=0;i<360;++i)check(bool(v->step(dt)),"vehicle step");
    auto pos=v->actuator_position(piston);
    check(pos&&*pos>0.45&&*pos<0.85,"powered piston travel");
    check(v->energy().charge(battery)<120,"piston consumes energy");
    v->logic().set_enabled(true);
    for(int i=0;i<2;++i)check(bool(v->step(dt)),"sensor tick");
    check(v->logic().read(2)>0.3,"position sensor");
    std::cout<<"actuator checks passed\n";
}
