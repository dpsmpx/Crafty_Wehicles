#include "render_links.h"
#include "render_camera.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace r=cv::render;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body make(Vec3 pos){
    auto b=Body::box(pos,{0.2,0.2,0.2},10);check(bool(b),"body");return std::move(*b);
}
int main(){
    constexpr double dt=1.0/120;
    World w;check(w.add_body(1,make({0,2,0})),"spring body");
    auto id=w.spring(1,0,{0,2,0},{0,4,0},1,1000,100,10000,100000);
    check(bool(id),"spring");
    for(int i=0;i<600;++i)check(bool(w.step(dt)),"spring tick");
    check(std::abs(w.body(1)->pose().center.y-(3-98.1/1000))<0.08,"loaded equilibrium");
    check(std::abs(w.body(1)->velocity().y)<0.1,"damping");
    check(!w.spring(1,0,{},{},1,-1,0,10,20),"invalid stiffness");
    World compression;check(compression.add_body(1,make({0,1,0})),"compression");
    auto c=compression.spring(1,0,{0,1,0},{0,1.5,0},1,500,30,10000,100000);
    check(c&&compression.step(dt,{})&&compression.body(1)->velocity().y<0,"compression pushes");
    World weak;check(weak.add_body(1,make({0,1,0})),"weak");
    auto k=weak.spring(1,0,{0,1,0},{0,3,0},0.5,1000,30,10000,1);
    auto report=weak.step(dt,{});
    check(k&&report&&report->broken_springs==1,"spring break");
    r::Scene scene;scene.ropes.push_back({{0,0,0},{0,2,0}});scene.springs.push_back({{0,0,0},{2,0,0}});
    auto simple=r::scene_batches(scene,r::SpringStyle::simple),coil=r::scene_batches(scene,r::SpringStyle::coil);
    check(simple.boxes.size()==4&&coil.boxes.size()==51,"bounded spring geometry");
    check(scene.springs.size()==1,"visual style independent");
    const auto& samples=r::coil_samples();
    check(samples.size()==49&&samples.front().t==0&&samples.back().t==1&&samples.front().taper==0&&samples.back().taper==0,"coil table endpoints");
    // Compare every packed segment against the previous formula.
    const auto& sp=scene.springs.front();
    const auto d=sp.b-sp.a;const auto length=norm(d),radius=std::min(0.13,length*0.15);
    const auto axis=d/length;
    auto x=cross(std::abs(axis.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},axis);x=x/norm(x);
    const auto y=cross(axis,x),start=sp.a+d*0.1,end=sp.a+d*0.9;
    const auto old_point=[&](unsigned i){
        const double t=double(i)/48,angle=2*std::acos(-1.0)*6*t;
        return start+(end-start)*t+(x*std::cos(angle)+y*std::sin(angle))*(radius*std::min({1.0,t*8,(1-t)*8}));
    };
    r::Batches old;
    for(unsigned i=0;i<48;++i)r::append_link(old,old_point(i),old_point(i+1),0.018,{0.65,0.66,0.7});
    check(old.boxes.size()==48,"reference segment count");
    for(std::size_t i=0;i<old.boxes.size();++i)check(old.boxes[i]==coil.boxes[i+3],"coil geometry unchanged");
    check(coil.boxes.capacity()>=51,"coil reserve");
    r::OrbitCamera camera;
    auto matrix=camera.matrix(16.0/9);check(bool(matrix),"camera");
    check(camera.orbit(0.2,100)&&camera.pitch<=1.45&&camera.zoom(0.001)&&camera.distance==2,"camera bounds");
    check(!camera.matrix(0)&&!r::look_at({},{})&&!r::perspective(0,1,0.1,100),"invalid camera");
    std::cout<<"spring and camera checks passed\n";
}
