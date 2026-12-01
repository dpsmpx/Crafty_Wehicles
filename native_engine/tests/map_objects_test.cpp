#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
int main(){
    auto box=Body::box({0,3,0},{1,0.25,0.6},30);
    check(bool(box),"box body");
    auto shape=collider(*box);
    check(shape.boxes.size()==1&&near(shape.bounds.high.y,3.25)&&near(shape.bounds.high.x,1),"custom geometry");
    check(near(box->inverse_mass(),1.0/30),"mass");
    check(!Body::box({},{0,1,1},10)&&!Body::box({},{1,1,1},0),"invalid box");
    constexpr double dt=1.0/120;
    World props;
    check(add_prop(props,{10,PropKind::crate,{0,1,0},{0.5,0.5,0.5},20,{}}),"crate");
    check(add_prop(props,{11,PropKind::container,{2,1,0},{0.7,0.5,0.4},50,{}}),"container");
    check(!add_prop(props,{10,PropKind::crate,{},{1,1,1},10,{}}),"duplicate id");
    check(props.body(10)->add_impulse({40,0,0},props.body(10)->pose().center),"push");
    bool touched=false;
    for(int i=0;i<240;++i){auto r=props.step(dt,{});check(bool(r),"prop tick");touched|=r->contacts>0;}
    check(touched&&props.body(11)->velocity().x>0.1,"crate pushes container");
    World bridge;
    BridgeDesc d;d.first_id=100;d.start={0,3,0};d.end={0,3,6};d.segments=6;
    auto ids=add_bridge(bridge,d);
    check(ids&&ids->size()==6&&bridge.body_count()==6&&bridge.pins().size()==7,"bridge setup");
    const auto count=bridge.body_count();
    check(!add_bridge(bridge,d)&&bridge.body_count()==count,"atomic duplicate rejection");
    auto invalid=d;invalid.first_id=200;invalid.segment_mass=-1;
    check(!add_bridge(bridge,invalid)&&bridge.body_count()==count,"atomic invalid rejection");
    for(int i=0;i<240;++i){auto r=bridge.step(dt);check(r&&r->broken_pins==0,"bridge under gravity");}
    for(auto id:*ids)check(finite(bridge.body(id)->pose().center)&&bridge.body(id)->pose().center.y>1.0,"bridge remains suspended");
    const auto& first=bridge.pins().front();
    check(first.b==0&&norm(bridge.body(first.a)->point_from_local(first.local_a)-first.local_b)<0.2,"fixed anchor");
    World platform;
    check(add_prop(platform,{30,PropKind::platform,{0,0.25,0},{2,0.25,2},200,{}}),"dynamic platform");
    auto hit=dynamic_wheel_contact(platform,Ground{},{0,1.3,0},{0,1,0},0.49,0.7,{30});
    check(hit&&hit->dynamic_body==30&&near(hit->hit.point.y,0.5),"dynamic support");
    auto excluded=dynamic_wheel_contact(platform,Ground{},{0,1.3,0},{0,1,0},0.49,0.7,{});
    check(!excluded,"unregistered support excluded");
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){check(cv::domain::add_part(b,kind,p)==cv::domain::Fault::none,"part");};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2})for(int z=-1;z<=1;++z)add("wheel_drive",{x,0,z});
    auto vehicle=Vehicle::create(b);check(bool(vehicle),"vehicle");
    check(vehicle->add_prop({80,PropKind::crate,{0,0.5,4},{0.5,0.5,0.5},15,{}}),"shared prop");
    for(int i=0;i<360;++i)check(bool(vehicle->step(dt)),"settle");
    for(int i=0;i<360;++i)check(bool(vehicle->step(dt,{0.5,0,false})),"drive");
    check(vehicle->world().body(80)->pose().center.z>4.1,"vehicle pushes prop");
    std::cout<<"map object checks passed\n";
}
