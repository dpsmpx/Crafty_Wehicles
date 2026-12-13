#include "logic_runtime.h"
#include <cstdlib>
#include <iostream>
using namespace cv::domain;
using namespace cv::runtime;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b){return std::abs(a-b)<1e-8;}
Id add(Blueprint& b,const char* kind,Cell c){
    auto id=b.next_id;check(add_part(b,kind,c)==Fault::none,kind);return id;
}
Blueprint car(){
    Blueprint b;
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add(b,"block",{x,0,z});
    add(b,"cab",{0,1,0});add(b,"electric_motor",{0,1,-1});
    for(int x:{-2,2}){add(b,"wheel_steer",{x,0,1});add(b,"wheel_drive",{x,0,-1});}
    return b;
}
void cfg(Blueprint& b,Id id,Config v){
    for(auto& p:b.parts)if(p.id==id)p.settings["logic"]=v;
}
int main(){
    auto b=car();
    auto sw=add(b,"switch",{-1,1,-1});
    auto bat=add(b,"battery",{-1,1,0});
    auto gen=add(b,"generator",{-1,1,1});
    auto wire=add(b,"wire",{0,1,1});
    auto lamp=add(b,"lamp",{1,1,1});
    const Id motor=11;
    auto original=b;
    auto energy=Energy::create(b);check(bool(energy),"energy setup");auto& e=*energy;
    check(e.circuit_count()==1&&near(e.charge(bat),120),"initial circuit");
    check(e.begin(1)&&near(e.consume(motor,20),1)&&near(e.consume(lamp,2),1)&&e.end(),"generation before storage");
    check(near(e.charge(bat),110)&&near(e.requested(),22)&&near(e.delivered(),22),"conservation");
    check(e.powered(motor)==1&&e.powered(lamp)==1&&e.powered(999)==0&&near(e.circuit_storage_ratio(motor),110.0/120),"node telemetry and cached capacity");
    auto copy=e;
    check(copy.begin(0.5)&&copy.powered(motor)==0&&copy.consume(motor,0)==1&&copy.powered(motor)==0&&copy.end(),"tick resets copied telemetry");
    check(e.powered(motor)==1&&near(e.charge(bat),110),"copy independent");
    check(!copy.spend_stored(motor,1000)&&near(copy.charge(bat),116),"atomic failed withdrawal");
    check(e.set_switches_enabled(false)&&e.begin(1)&&near(e.consume(motor,20),0)&&e.end(),"open switch");
    check(near(e.charge(bat),120),"surplus recharge");
    check(e.powered(motor)==0&&e.circuit_storage_ratio(motor)==0&&e.circuit_storage_ratio(bat)==1,"split updates membership and capacity");
    check(e.set_switches_enabled(true)&&e.spend_stored(motor,120)&&!e.spend_stored(motor,1),"atomic withdrawal");
    check(e.begin(1)&&near(e.consume(motor,20),0.6)&&e.end(),"generation limited");
    check(e.set_health(gen,0.5)&&e.begin(1)&&near(e.consume(motor,20),0.3)&&e.end(),"damaged generator");
    check(e.set_health(sw,0)&&e.begin(1)&&near(e.consume(motor,20),0)&&e.end(),"destroyed conductor");
    check(!e.set_health(sw,1)&&b==original,"destroyed part and immutable blueprint");
    check(e.set_group(wire,99)&&e.circuit_count()>=3,"runtime split");
    check(!e.begin(0)&&!e.begin(2)&&!e.end(),"tick validation");
    b=car();
    auto battery=add(b,"battery",{-1,1,-1});
    auto input=add(b,"logic_input",{-1,1,0});
    auto not_gate=add(b,"logic_not",{-1,1,1});
    auto timer=add(b,"logic_timer",{0,1,1});
    auto and_gate=add(b,"logic_and",{1,1,1});
    auto relay=add(b,"switch",{1,1,-1});
    add(b,"wire",{1,1,0});
    cfg(b,input,{{"a",1.0},{"out",1.0}});
    cfg(b,not_gate,{{"a",1.0},{"out",3.0}});
    cfg(b,timer,{{"a",1.0},{"out",2.0},{"threshold",0.1}});
    cfg(b,and_gate,{{"a",1.0},{"b",2.0},{"out",4.0}});
    cfg(b,relay,{{"a",4.0}});
    cfg(b,10,{{"a",4.0},{"b",3.0}});
    auto logic=Logic::create(b);energy=Energy::create(b);
    check(bool(logic)&&bool(energy),"automation setup");
    auto& l=*logic;auto& power=*energy;
    auto step=[&](){check(l.apply_relays(power)&&power.begin(1.0/120)&&l.tick(power)&&power.end(),"logic step");};
    check(l.toggle_manual(1),"manual input");step();
    check(l.read(1)==1&&l.read(3)==1&&l.read(4)==0,"previous tick snapshot");
    step();check(l.read(3)==0,"not propagation");
    for(int n=0;n<125;++n)step();
    check(l.read(2)==1&&l.read(4)==1,"timer and chain");
    auto logic_copy=l;
    check(logic_copy.read(4)==1&&logic_copy.apply_relays(power)&&logic_copy.lamp_enabled(999)&&!logic_copy.actuator_target(999,power),"copied logic indices and missing lookup");
    check(l.drive_command(0,false,power).throttle==0,"automatic drive opt in");
    l.set_drive_enabled(true);
    check(l.drive_command(0,false,power).throttle==1&&l.drive_command(-0.4,false,power).throttle==-0.4,"manual priority");
    check(l.toggle_manual(1),"manual reset");step();step();
    check(l.read(3)==1&&l.drive_command(0.8,false,power).brake,"automatic brake");
    check(power.set_health(battery,0),"battery destruction");step();
    check(l.read(1)==0&&l.read(3)==0&&l.read(4)==0,"unpowered logic clears");
    check(evaluate("xor",1,0,0.5,0).value==1&&evaluate("latch",1,1,0.5,1).state==0,"operators");
    check(evaluate("edge",1,0,0.5,0).value==1&&evaluate("edge",1,0,0.5,1).value==0,"edge pulse");
    std::cout<<"runtime checks passed\n";
}
