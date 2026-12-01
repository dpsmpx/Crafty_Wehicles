#include "frame_domain.h"
#include <cstdlib>
#include <iostream>
using namespace cv::frame;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
Design rover(){
    Design d;
    auto add=[&](const char* kind,Cell p){auto id=d.blocks.next_id;check(cv::domain::add_part(d.blocks,kind,p)==cv::domain::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0}),motor=add("motor",{0,1,4});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});
    add("wheel_free",{-1,1,4});add("wheel_free",{1,1,4});
    d.nodes={{1,{0,4,2},Port{cab,{0,1,0},{0,0,1}}},{2,{0,4,14},Port{motor,{0,1,4},{0,0,-1}}},{3,{4,8,8},{}}};
    d.beams={{1,1,2,Material::aluminum,Section::standard},{2,1,3,Material::aluminum,Section::light},{3,2,3,Material::aluminum,Section::light}};
    return d;
}
int main(){
    auto d=rover();Index i;check(inspect(d,i)==Fault::none,"hybrid geometry");
    check(i.geometry.size()==3&&near(i.geometry[0].length,3)&&near(i.geometry[0].shape.mass,81),"beam mass");
    Assembly a;check(compile(d,a)==Fault::none&&a.wheels.size()==4&&a.cab==1,"hybrid assembly");
    auto b=make_body(d,{0,3,0});check(b&&near(1/b->inverse_mass(),a.mass),"compound mass");
    auto c=collider(*b);
    check(c.boxes.size()==5&&b->local_axes().size()==5,"oriented beams and blocks");
    check(std::abs(c.boxes.back().axes[2].y)>0.1,"diagonal orientation");
    check(near(b->world_point({0,1,0}).y,4),"design transform");
    auto duplicate=d;duplicate.beams.push_back({4,2,1});
    check(inspect(duplicate,i)==Fault::duplicate,"duplicate reverse edge");
    auto missing=d;missing.beams[0].a=99;check(inspect(missing,i)==Fault::reference,"missing node");
    auto wrong=d;wrong.nodes[0].quarter.z=3;check(inspect(wrong,i)==Fault::port,"wrong port");
    auto floating=d;floating.nodes.push_back({4,{8,8,8},{}});
    check(compile(floating,a)==Fault::disconnected,"floating node");
    auto broken=d;broken.beams.clear();check(compile(broken,a)==Fault::disconnected,"no fake connection");
    auto crossing=d;crossing.nodes.push_back({4,{-4,4,8},{}});crossing.nodes.push_back({5,{4,4,8},{}});
    crossing.beams.push_back({4,4,5});
    check(inspect(crossing,i)==Fault::overlap,"unjoined crossing");
    auto original=d;check(replace(d,duplicate)==Fault::duplicate&&d==original,"atomic edit");
    auto reversed=d;std::reverse(reversed.nodes.begin(),reversed.nodes.end());std::reverse(reversed.beams.begin(),reversed.beams.end());
    check(replace(d,reversed)==Fault::none&&d==original,"stable order");
    for(int k=0;k<120;++k)check(bool(b->step(1.0/120,{0,-9.81,0},std::nullopt)),"hybrid physics");
    check(near(b->velocity().y,-9.81),"gravity");
    std::cout<<"hybrid frame checks passed\n";
}
