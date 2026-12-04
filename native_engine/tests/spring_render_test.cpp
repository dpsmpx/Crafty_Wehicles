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
    const auto detailed_simple=r::scene_batches(scene,r::SpringStyle::simple,true);
    const auto detailed_coil=r::scene_batches(scene,r::SpringStyle::coil,true);
    check(detailed_simple.boxes.empty()&&detailed_simple.cylinders.size()==4,"round cable and spring sleeve");
    check(detailed_coil.boxes.size()==48&&detailed_coil.cylinders.size()==3,"bounded detailed coil");
    const auto endpoints=[](const r::PackedInstance& p,Vec3 a,Vec3 b){
        const Vec3 center{p.model[12],p.model[13],p.model[14]};
        const Vec3 half{p.model[4],p.model[5],p.model[6]};
        return norm(center-half-a)<1e-6&&norm(center+half-b)<1e-6;
    };
    check(endpoints(detailed_simple.cylinders[0],scene.ropes[0].a,scene.ropes[0].b),"cable endpoints");
    check(endpoints(detailed_simple.cylinders[1],sp.a,start)&&endpoints(detailed_simple.cylinders[2],end,sp.b)&&endpoints(detailed_simple.cylinders[3],start,end),"spring endpoints");
    check(detailed_simple.cylinders[0].material==static_cast<float>(r::Material::cable),"cable texture");
    for(std::size_t i=1;i<detailed_simple.cylinders.size();++i)
        check(detailed_simple.cylinders[i].material==static_cast<float>(r::Material::metal),"spring metal");
    for(std::size_t i=0;i<48;++i){
        auto p=detailed_coil.boxes[i];check(p.material==static_cast<float>(r::Material::metal),"coil metal");
        p.material=0;check(p==old.boxes[i],"detailed coil geometry unchanged");
    }
    r::Scene invalid;invalid.ropes.push_back({{1,2,3},{1,2,3}});invalid.actuator_rods=invalid.ropes;
    check(r::scene_batches(invalid,r::SpringStyle::simple,true).cylinders.empty(),"skip degenerate links");
    const auto legacy_again=r::scene_batches(scene,r::SpringStyle::coil);
    check(legacy_again.boxes==coil.boxes&&legacy_again.cylinders==coil.cylinders,"legacy switch parity");
    r::OrbitCamera camera;
    auto matrix=camera.matrix(16.0/9);check(bool(matrix),"camera");
    check(camera.orbit(0.2,100)&&camera.pitch<=1.45&&camera.zoom(0.001)&&camera.distance==2,"camera bounds");
    check(!camera.matrix(0)&&!r::look_at({},{})&&!r::perspective(0,1,0.1,100),"invalid camera");
    std::cout<<"spring and camera checks passed\n";
}
