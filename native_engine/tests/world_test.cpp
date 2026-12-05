#include "physics_world.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
Body cube(Vec3 position,Vec3 velocity={}){
    cv::domain::Cluster c;c.properties.mass=12;c.properties.inertia={2,2,2,0,0,0};c.shapes.push_back({1,{0,0,0},12});
    auto b=Body::create(c,position);check(bool(b),"cube");
    check(b->reset({position,{}},velocity),"initial velocity");return std::move(*b);
}
int main(){
    auto a=make_box({0,0,0},{0.5,0.5,0.5}),b=make_box({0.8,0,0},{0.5,0.5,0.5});
    check(a&&b,"boxes");
    auto hit=intersect(*a,*b);check(hit&&near(hit->depth,0.2)&&near(hit->normal.x,1),"SAT face");
    auto rotated=make_box({1.1,0,0},{0.5,0.5,0.5},rotation_delta({0,1,0},std::acos(-1.0)/4));
    check(rotated&&intersect(*a,*rotated),"rotated intersection");
    auto distant=make_box({2,0,0},{0.5,0.5,0.5});check(distant&&!intersect(*a,*distant),"separation");
    check(!make_box({0,0,0},{0,1,1}),"degenerate box");
    constexpr double dt=1.0/120;
    World wall;
    check(wall.add_body(1,cube({0,1,0},{4,0,0}))&&wall.add_obstacle(2,{2,1,0},{0.25,2,2}),"wall setup");
    bool touched=false;
    for(int i=0;i<180;++i){auto r=wall.step(dt,{});check(bool(r),"wall step");touched|=r->contacts>0;}
    check(touched&&wall.body(1)->pose().center.x<1.27&&std::abs(wall.body(1)->velocity().x)<0.05,"wall stops body");
    World crash;check(crash.set_material({0,1}),"elastic material");
    check(crash.add_body(1,cube({-1,1,0},{3,0,0}))&&crash.add_body(2,cube({1,1,0},{-3,0,0})),"crash setup");
    bool collided=false;
    for(int i=0;i<120;++i){auto r=crash.step(dt,{});check(bool(r),"crash step");collided|=r->contacts>0;}
    check(collided&&crash.body(1)->velocity().x<-2.9&&crash.body(2)->velocity().x>2.9,"elastic collision");
    check(near(crash.body(1)->velocity().x+crash.body(2)->velocity().x,0),"momentum");
    World sparse;
    for(unsigned i=1;i<=16;++i)check(sparse.add_body(i,cube({double(i)*4,1,0})),"sparse add");
    auto sr=sparse.step(dt,{});check(sr&&sr->broad_pairs==0&&sr->box_tests==0,"broad phase");
    World hitch;
    check(hitch.add_body(1,cube({0,2,0}))&&hitch.add_body(2,cube({0,2,-1})),"hitch bodies");
    check(hitch.pin(1,2,{0,2,-0.5})&&!hitch.pin(1,2,{0,2,-0.5}),"pin");
    for(int i=0;i<240;++i){
        auto* lead=hitch.body(1);check(lead->add_force({0,0,24},lead->pose().center),"pull");
        auto r=hitch.step(dt,{});check(r&&r->contacts==0,"linked collision exclusion");
    }
    const auto& p=hitch.pins()[0];
    check(!p.broken&&norm(hitch.body(1)->point_from_local(p.local_a)-hitch.body(2)->point_from_local(p.local_b))<0.03,"pin anchor");
    check(hitch.body(2)->pose().center.z>0,"trailer pulled");
    World weak;
    check(weak.add_body(1,cube({0,2,0},{0,0,10}))&&weak.add_body(2,cube({0,2,-1}))&&weak.pin(1,2,{0,2,-0.5},0.1),"weak pin");
    auto wr=weak.step(dt,{});check(wr&&wr->broken_pins==1,"break threshold");
    check(!weak.step(1),"invalid tick");
    std::cout<<"world checks passed\n";
}
