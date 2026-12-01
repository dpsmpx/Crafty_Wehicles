#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using cv::domain::Blueprint;
using cv::domain::Fault;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Blueprint car(bool electric=false,bool battery=true){
    Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){check(cv::domain::add_part(b,kind,p)==Fault::none,kind);};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add(electric?"electric_motor":"motor",{0,1,1});
    if(electric&&battery)add("battery",{1,1,1});
    for(int x:{-2,2}){
        add("wheel_drive",{x,0,-1});add("wheel_drive",{x,0,0});add("wheel_steer",{x,0,1});
    }
    return b;
}
constexpr double dt=1.0/120;
VehicleReport run(Vehicle& v,int ticks,DriverInput input={},Ground ground={}){
    VehicleReport r;
    for(int i=0;i<ticks;++i){auto next=v.step(dt,input,ground);check(bool(next),"vehicle tick");r=*next;}
    return r;
}
int main(){
    auto design=car();auto v=Vehicle::create(design);check(bool(v)&&v->wheels().size()==6,"six wheel setup");
    auto r=run(*v,360);
    check(r.grounded==6&&norm(v->body().velocity())<0.15,"suspension equilibrium");
    double total=0;for(auto& w:v->wheels())total+=w.load;
    check(total>1000&&std::isfinite(total),"supported weight");
    r=run(*v,240,{0.6,0,false});
    check(r.speed>1&&v->body().pose().center.z>1,"forward motion");
    r=run(*v,120,{0.4,0.35,false});
    check(std::abs(v->body().pose().rotation.y)>0.01,"steering");
    const double speed=norm(v->body().velocity());
    run(*v,240,{0,0,true});
    check(norm(v->body().velocity())<speed*0.4,"braking");
    auto electric=Vehicle::create(car(true,true));auto dead=Vehicle::create(car(true,false));
    check(bool(electric)&&bool(dead),"electric setup");
    run(*electric,360);run(*dead,360);
    auto powered=run(*electric,120,{0.5,0,false});
    auto unpowered=run(*dead,120,{0.5,0,false});
    check(powered.motor_force>0&&powered.delivered_energy>0&&unpowered.motor_force==0,"energy drives physics");
    check(powered.speed>1&&std::abs(unpowered.speed)<0.2,"electric movement");
    auto road=Vehicle::create(design),mud=Vehicle::create(design);
    check(bool(road)&&bool(mud),"surface setup");
    run(*road,360);run(*mud,360);
    auto asphalt=run(*road,240,{0.8,0,false});
    Ground muddy;muddy.base=Surface::mud;
    auto dirt=run(*mud,240,{0.8,0,false},muddy);
    check(asphalt.speed>dirt.speed+0.1,"surface resistance");
    for(auto& w:mud->wheels())check(w.surface==Surface::mud,"wheel material");
    auto settings=car();
    for(auto& p:settings.parts)if(p.kind=="cab")p.settings["transmission"]={{"mode",std::string("manual")},{"profile",std::string("crawl")}};
    auto manual=Vehicle::create(settings);check(bool(manual),"manual");
    check(manual->shift(-1),"neutral shift");run(*manual,360);
    auto neutral=run(*manual,120,{1,0,false});check(neutral.gear==0&&std::abs(neutral.speed)<0.2,"neutral disconnect");
    check(manual->shift(1),"first gear");auto first=run(*manual,240,{1,0,false});check(first.speed>1,"first gear drive");
    check(!manual->step(1)&&!manual->step(dt,{NAN,0,false}),"invalid input");
    std::cout<<"vehicle physics checks passed\n";
}
