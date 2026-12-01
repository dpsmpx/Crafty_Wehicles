#include "vehicle_model.h"
#include <cstdlib>
#include <iostream>
using namespace cv::vehicle;
void check(bool pass,const char* msg) {
    if (!pass) { std::cerr<<msg<<'\n'; std::exit(1); }
}
bool near(double a,double b) { return std::abs(a-b)<1e-9; }
int main() {
    std::set<Rotation> unique(orientations.begin(),orientations.end());
    check(unique.size()==24,"24 orientations");
    for (auto r:orientations) check(cross(r.x,r.y)==r.z && dot(r.x,r.y)==0 && dot(r.x,r.x)==1 && dot(r.y,r.y)==1,"proper rotation");
    check(transform(orientations[0],{1,2,3})==Cell{1,2,3},"identity");
    Model m; Topology t;
    check(inspect(m,t,true)==Error::missing_cab,"empty");
    check(upsert(m,{1,Kind::cab,{0,1,0},0})==Error::none,"cab");
    check(upsert(m,{2,Kind::beam,{0,1,1},0})==Error::none,"beam");
    const Model old=m;
    check(upsert(m,{3,Kind::block,{1,1,1},0})==Error::overlap && m==old,"atomic overlap");
    check(upsert(m,{3,Kind::beam,{16,1,1},0})==Error::bounds && m==old,"multicell bounds");
    check(upsert(m,{3,Kind::block,{2147483647,0,0},0})==Error::bounds,"hostile coordinate");
    check(upsert(m,{3,Kind::block,{0,0,0},24})==Error::orientation,"bad rotation");
    check(upsert(m,{3,static_cast<Kind>(255),{0,0,0},0})==Error::type,"bad kind");
    check(upsert(m,{0,Kind::block,{0,0,0},0})==Error::id,"zero id");
    check(upsert(m,{3,Kind::cab,{0,0,0},0})==Error::multiple_cabs,"second cab");
    Model duplicate=old; duplicate.parts.push_back(old.parts[0]);
    check(replace(m,duplicate)==Error::id && m==old,"duplicate id");
    check(upsert(m,{3,Kind::block,{10,0,10},0})==Error::none,"disconnected draft allowed");
    check(!assemble(m),"disconnected launch rejected");
    check(erase(m,3) && m==old && !erase(m,99),"erase");
    check(inspect(m,t,true)==Error::none && t.occupancy.size()==3 && t.neighbors.at(1).contains(2),"connected multi-cell");
    Model pair; check(upsert(pair,{1,Kind::cab,{0,0,0},0})==Error::none,"pair cab");
    check(upsert(pair,{2,Kind::cab,{1,0,0},0})==Error::multiple_cabs,"pair reject");
    check(upsert(pair,{2,Kind::block,{1,0,0},0})==Error::none,"pair block");
    auto a=assemble(pair);
    check(a && near(a->properties.mass,120) && near(a->properties.center.x,1.0/3),"center of mass");
    check(near(a->properties.inertia[0],20) && near(a->properties.inertia[1],20+80.0/3) && near(a->properties.inertia[3],0),"inertia");
    Model rover; check(upsert(rover,{1,Kind::cab,{0,1,0},0})==Error::none,"rover cab");
    check(upsert(rover,{2,Kind::block,{0,1,-1},0})==Error::none,"frame rear");
    check(upsert(rover,{3,Kind::motor,{0,1,1},0})==Error::none,"frame front");
    std::uint32_t id=4;
    for (int z=-1;z<=1;++z) for (int x:{-1,1}) check(upsert(rover,{id++,Kind::wheel,{x,1,z},0})==Error::none,"wheel");
    a=assemble(rover);
    check(a && a->wheels.size()==6 && a->shapes.size()==9 && near(a->properties.mass,330),"six-wheel assembly");
    auto reversed=rover; std::reverse(reversed.parts.begin(),reversed.parts.end());
    auto b=assemble(reversed);
    check(b && b->wheels==a->wheels && b->properties.inertia==a->properties.inertia,"stable assembly");
    Model large; for(int z=0;z<8;++z) for(int x=0;x<16;++x)
        large.parts.push_back({static_cast<std::uint32_t>(z*16+x+1),z==0&&x==0?Kind::cab:Kind::block,{x,0,z},0});
    check(assemble(large).has_value(),"128 part workload");
    check(upsert(large,{129,Kind::block,{0,1,0},0})==Error::limit,"part budget");
    std::cout<<"vehicle_model checks passed\n";
}
