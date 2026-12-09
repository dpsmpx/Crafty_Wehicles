#include "rigid_body.h"
#include "fixed_step.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double tolerance=1e-8){return std::abs(a-b)<tolerance;}
cv::domain::Cluster cube(){
    cv::domain::Cluster c;c.properties.mass=12;c.properties.inertia={2,2,2,0,0,0};c.shapes.push_back({1,{0,0,0},12});return c;
}
int main(){
    auto q=normalized({2,0,0,0});check(q&&near(q->w,1),"normalization");
    auto r=rotation_delta({0,1,0},std::acos(-1.0)/2);
    auto p=rotate(r,{1,0,0});check(near(p.x,0)&&near(p.z,-1),"rotation");
    auto inv=Tensor{3,4,5,0.2,0.3,0.4}.inverse();
    check(inv&&norm(inv->apply(Tensor{3,4,5,0.2,0.3,0.4}.apply({1,2,3}))-Vec3{1,2,3})<1e-8,"full inertia inverse");
    check(!Tensor{1,1,-1,0,0,0}.inverse(),"invalid inertia");
    auto b=Body::create(cube(),{0,10,0});check(bool(b),"body");
    constexpr double dt=1.0/120;
    {
        Ground wet;auto field=Heightfield::create(3,3,-10,-10,10,std::vector<double>(9,-5));
        check(bool(field),"water physics field");wet.field=std::make_shared<Heightfield>(*field);
        wet.water={{-8,-8,8,8,0}};
        auto floating=Body::box({0,0,0},{0.5,0.5,0.5},500);
        check(bool(floating),"floating box");
        auto immersion=floating->immersion(wet);
        check(near(immersion.volume,1)&&near(immersion.displaced,0.5)&&near(immersion.fraction(),0.5),"half-submerged cube");
        auto equilibrium=floating->step_ground(dt,{0,-9.81,0},wet);
        check(equilibrium&&near(equilibrium->buoyancy_force,4905)&&near(equilibrium->submerged_fraction,0.5)&&near(floating->velocity().y,0),"Archimedes equilibrium");
        check(floating->reset({{0,-1,0},{}},{4,0,0},{0,100,0}),"fully submerged moving box");
        auto submerged=floating->step_ground(dt,{0,-9.81,0},wet);
        check(submerged&&near(submerged->submerged_fraction,1)&&near(submerged->displaced_volume,1)&&
            near(floating->velocity().x,4*std::exp(-water_linear_damping*dt))&&floating->velocity().y>0&&
            near(floating->angular_momentum().y,100*std::exp(-water_angular_damping*dt)),"buoyancy and exponential damping");
        auto dense=Body::box({0,-1,0},{0.5,0.5,0.5},2000);
        auto heavy=dense->step_ground(dt,{0,-9.81,0},wet);
        check(heavy&&near(heavy->buoyancy_force,9810)&&dense->velocity().y<0,"heavy body sinks");
        auto light=Body::box({0,-1,0},{0.5,0.5,0.5},1);
        auto capped=light->step_ground(dt,{0,-9.81,0},wet);
        check(capped&&near(capped->buoyancy_force,3*9.81)&&near(light->velocity().y,2*9.81*dt),"light proxy acceleration cap");
        auto dry=Body::box({9,2,0},{0.5,0.5,0.5},500);
        auto dry_result=dry->step_ground(dt,{0,-9.81,0},wet);
        check(dry_result&&dry_result->submerged_fraction==0&&near(dry->velocity().y,-9.81*dt),"outside water unchanged");
        auto above=Body::box({0,2,0},{0.5,0.5,0.5},500);
        check(above->immersion(wet).displaced==0,"above water unchanged");
        auto cylinder=Body::cylinder({0,-2,0},0.5,0.5,500);
        check(cylinder&&near(cylinder->immersion(wet).volume,3*std::sin(std::acos(-1.0)/12)),"prism displacement volume");
        for(int i=0;i<600;++i)check(bool(floating->step_ground(dt,{0,-9.81,0},wet)),"water stability step");
        check(finite(floating->pose().center)&&finite(floating->velocity())&&std::abs(floating->pose().center.y)<0.2,"floating equilibrium recovers");
        check(!floating->step_ground(0,{0,-9.81,0},wet),"invalid water tick");
    }
    for(int i=0;i<120;++i)check(bool(b->step(dt,{0,-9.81,0},std::nullopt)),"fall step");
    check(near(b->velocity().y,-9.81)&&near(b->pose().center.y,10-9.81*121/240),"semi implicit fall");
    check(b->reset({{0,10,0},{}}),"reset");
    check(b->add_force({12,0,0},{0,10,0})&&bool(b->step(dt,{},std::nullopt))&&near(b->velocity().x,dt),"force");
    check(bool(b->step(dt,{},std::nullopt))&&near(b->velocity().x,dt),"force cleared");
    check(b->add_impulse({0,12,0},b->pose().center+Vec3{1,0,0})&&near(b->angular_momentum().z,12),"off center impulse");
    for(int i=0;i<120;++i)check(bool(b->step(dt,{},std::nullopt)),"rotation step");
    check(near(b->angular_momentum().z,12)&&near(norm(b->angular_velocity()),6),"free rotation momentum");
    check(b->reset({{0,3,0},{}}),"drop reset");
    double total=0;
    for(int i=0;i<600;++i){auto s=b->step(dt);check(bool(s),"ground step");total+=s->normal_impulse;}
    check(total>0&&near(b->pose().center.y,0.5,0.03)&&norm(b->velocity())<0.08,"settle on plane");
    check(b->reset({{0,0.5,0},{}},{4,0,0}),"friction reset");
    for(int i=0;i<240;++i)check(bool(b->step(dt)),"friction step");
    check(std::abs(b->velocity().x)<0.2,"friction slows sliding");
    auto c=cube();c.properties.mass=0;check(!Body::create(c),"zero mass");
    check(!b->step(0)&&!b->step(1)&&!b->reset({{0,0,0},{0,0,0,0}}),"invalid step pose");
    cv::domain::Blueprint rover;
    auto add=[&](const char* kind,cv::vehicle::Cell cell){check(cv::domain::add_part(rover,kind,cell)==cv::domain::Fault::none,"rover part");};
    add("cab",{0,1,0});add("motor",{0,1,1});add("block",{0,1,-1});
    for(int z=-1;z<=1;++z)for(int x:{-1,1})add("wheel_drive",{x,1,z});
    cv::domain::Plan plan;check(cv::domain::plan(rover,plan)==cv::domain::Fault::none,"rover plan");
    auto car=Body::create(plan.clusters.at(plan.root),{0,4,0});check(bool(car),"compound body");
    check(near(car->world_point({0,1,0}).y,5),"blueprint pose transform");
    cv::core::FixedStep clock;
    for(int f=0;f<120;++f){auto steps=clock.advance(std::chrono::nanoseconds((f%3==2)?16666666:16666667));
        for(unsigned i=0;i<steps;++i)check(bool(car->step(clock.step_seconds())),"fixed step car");}
    check(clock.ticks()==240&&finite(car->pose().center)&&car->pose().center.y>0.4,"fixed cadence compound drop");
    std::cout<<"physics checks passed\n";
}
