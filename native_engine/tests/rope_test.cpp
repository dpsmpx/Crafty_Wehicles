#include "physics_world.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body make(Vec3 pos){
    auto b=Body::box(pos,{0.25,0.25,0.25},10);check(bool(b),"body");return std::move(*b);
}
int main(){
    constexpr double dt=1.0/120;
    World w;check(w.add_body(1,make({0,2,0})),"body");
    auto r=w.rope(1,0,{0,2,0},{0,4,0},3);
    check(bool(r),"anchor rope");
    auto first=w.step(dt,{});check(first&&w.ropes()[*r].tension_impulse==0,"slack no compression");
    for(int i=0;i<600;++i)check(bool(w.step(dt)),"gravity");
    check(std::abs(w.body(1)->pose().center.y-1)<0.1&&!w.ropes()[*r].broken,"hanging body");
    check(w.set_rope_length(*r,2),"shorten");
    for(int i=0;i<360;++i)check(bool(w.step(dt)),"retract");
    check(std::abs(w.body(1)->pose().center.y-2)<0.1,"length control");
    check(!w.set_rope_length(*r,0)&&!w.rope(1,1,{},{},1),"validation");
    World tow;check(tow.add_body(1,make({0,1,0}))&&tow.add_body(2,make({0,1,-2})),"tow bodies");
    auto t=tow.rope(1,2,{0,1,0},{0,1,-2},2);check(bool(t),"tow rope");
    for(int i=0;i<240;++i){
        auto* lead=tow.body(1);check(lead->add_force({0,0,20},lead->pose().center),"pull");
        check(bool(tow.step(dt,{})),"tow");
    }
    check(tow.body(2)->pose().center.z>-1&&norm(tow.body(1)->pose().center-tow.body(2)->pose().center)<2.1,"towed");
    World weak;check(weak.add_body(1,make({0,1,0})),"weak body");
    auto q=weak.rope(1,0,{0,1,0},{0,2,0},1,0.01);check(bool(q),"weak rope");
    auto report=weak.step(dt);check(report&&report->broken_ropes==1&&!weak.set_rope_length(*q,2),"break");
    std::cout<<"rope checks passed\n";
}
