#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using cv::domain::Blueprint;
using cv::domain::Fault;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Blueprint design(bool trailer){
    Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p,unsigned yaw=0){check(cv::domain::add_part(b,kind,p,yaw)==Fault::none,kind);};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2}){add("wheel_drive",{x,0,-1});add("wheel_drive",{x,0,0});add("wheel_steer",{x,0,1});}
    if(trailer){
        add("coupler",{0,0,-2},2);add("trailer_hitch",{0,0,-3});
        for(int x=-1;x<=1;++x)for(int z=-5;z<=-4;++z)add("block",{x,0,z});
        add("cargo",{0,1,-4});
        for(int x:{-2,2})for(int z:{-5,-4})add("wheel_free",{x,0,z});
    }
    return b;
}
constexpr double dt=1.0/120;
VehicleReport run(Vehicle& v,int ticks,DriverInput input={}){
    VehicleReport r;
    for(int i=0;i<ticks;++i){auto next=v.step(dt,input);check(bool(next),"world vehicle tick");r=std::move(*next);}
    return r;
}
int main(){
    auto box=make_box({0,0.2,0},{1,0.2,1});
    check(bool(box),"box");
    auto hit=ray_box(*box,{0,2,0},{0,-1,0},3);
    check(hit&&std::abs(hit->point.y-0.4)<1e-9&&hit->normal.y>0.99,"box ray");
    check(!ray_box(*box,{2,2,0},{0,-1,0},3),"ray miss");
    World platform;
    check(platform.add_obstacle(10,{0,0.2,0},{1,0.2,1}),"platform");
    auto wheel=scene_wheel_contact(platform,Ground{},{0,1.2,0},{0,1,0},0.49,0.6);
    check(wheel&&std::abs(wheel->point.y-0.4)<1e-8,"wheel selects raised surface");
    auto b=design(true),original=b;
    auto v=Vehicle::create(b);
    check(v&&v->world().body_count()==2&&v->world().pins().size()==1&&v->wheels().size()==10,"trailer world setup");
    const Vec3 origin{10,1,20};
    auto forward=Vehicle::create(b,origin),reverse=Vehicle::create(b,origin,true);
    check(forward&&reverse&&reverse->world().body_count()==2,"mirrored articulated spawn");
    const auto mirror=[&](Vec3 p){const auto d=p-origin;return origin+Vec3{-d.x,d.y,-d.z};};
    for(const auto& [id,body]:forward->world().bodies()){
        const auto* other=reverse->world().body(id);
        check(other&&norm(other->pose().center-mirror(body.pose().center))<1e-9,"mirrored component center");
        check(norm(other->world_point({1,0,2})-mirror(body.world_point({1,0,2})))<1e-9,"mirrored blueprint point");
        check(norm(other->previous_pose().center-other->pose().center)<1e-9,"initial interpolation center");
    }
    const auto& reversed_pin=reverse->world().pins().front();
    check(norm(reverse->world().body(reversed_pin.a)->point_from_local(reversed_pin.local_a)-reverse->world().body(reversed_pin.b)->point_from_local(reversed_pin.local_b))<1e-9,"mirrored hitch anchors");
    for(std::size_t i=0;i<forward->wheels().size();++i)
        check(norm(reverse->wheels()[i].center-mirror(forward->wheels()[i].center))<1e-9,"mirrored wheel center");
    check(bool(reverse->step(dt)),"mirrored articulated physics tick");
    auto r=run(*v,360);
    check(r.grounded>=8&&finite(v->body().pose().center),"trailer settle");
    const auto pin=v->world().pins()[0];
    const BodyId trailer=pin.a==v->root_id()?pin.b:pin.a;
    const double start=v->world().body(trailer)->pose().center.z;
    r=run(*v,360,{0.6,0,false});
    check(r.speed>0.5&&v->world().body(trailer)->pose().center.z>start+1,"trailer follows");
    const auto& joint=v->world().pins()[0];
    check(!joint.broken&&norm(v->world().body(joint.a)->point_from_local(joint.local_a)-v->world().body(joint.b)->point_from_local(joint.local_b))<0.25,"hitch anchor");
    check(b==original,"design unchanged");
    auto blocked=Vehicle::create(design(false));
    check(blocked&&blocked->add_obstacle(100,{0,1,5},{4,2,0.3}),"vehicle wall");
    run(*blocked,360);
    bool contacted=false;
    for(int i=0;i<480;++i){auto s=blocked->step(dt,{0.5,0,false});check(bool(s),"wall tick");contacted|=s->world.contacts>0;}
    check(contacted&&blocked->body().pose().center.z<4.8,"chassis hits wall");
    auto damaged=Vehicle::create(design(false));
    check(bool(damaged),"damage setup");
    check(damaged->energy().set_health(11,0.5),"motor health");
    auto d=run(*damaged,1,{0.5,0,false});
    check(std::abs(d.motor_force-325)<1e-8,"damage scales motor");
    std::cout<<"articulated vehicle checks passed\n";
}
