#include "frame_json.h"
#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace fr=cv::frame;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
fr::Design design(bool electric=false){
    fr::Design d;
    auto add=[&](const char* kind,dm::Cell p){auto id=d.blocks.next_id;check(dm::add_part(d.blocks,kind,p)==dm::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0});auto motor=add(electric?"electric_motor":"motor",{0,1,4});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});
    add("wheel_free",{-1,1,4});add("wheel_free",{1,1,4});
    if(electric)add("battery",{0,1,5});
    d.nodes={{1,{0,4,2},fr::Port{cab,{0,1,0},{0,0,1}}},{2,{0,4,14},fr::Port{motor,{0,1,4},{0,0,-1}}},{3,{4,8,8},{}}};
    d.beams={{1,1,2,fr::Material::aluminum,fr::Section::standard},{2,1,3,fr::Material::aluminum,fr::Section::light},{3,2,3,fr::Material::aluminum,fr::Section::light}};
    return d;
}
int main(){
    auto d=design();auto bytes=fr::encode_json(d);check(bool(bytes),"encode");
    fr::Design decoded;check(fr::decode_json(*bytes,decoded)&&decoded==d,"roundtrip");
    auto reversed=d;std::reverse(reversed.nodes.begin(),reversed.nodes.end());std::reverse(reversed.beams.begin(),reversed.beams.end());
    check(fr::encode_json(reversed)==bytes,"canonical");
    auto corrupt=*bytes;auto index=corrupt.find("\"version\":1");check(index!=std::string::npos,"version");corrupt[index+10]='2';
    check(!fr::decode_json(corrupt,decoded)&&decoded==d,"version rollback");
    auto legacy=dm::encode_json(d.blocks);check(legacy&&fr::decode_json(*legacy,decoded)&&decoded.blocks==d.blocks&&decoded.beams.empty(),"legacy import");
    check(!dm::decode_json(*bytes,decoded.blocks),"legacy reader does not silently drop beams");
    auto v=Vehicle::create_hybrid(d);check(v&&v->hybrid_design()&&v->wheels().size()==4,"runtime");
    check(v->world().body_count()==1&&v->body().local_cells().size()==5,"compound geometry");
    constexpr double dt=1.0/120;
    for(int i=0;i<360;++i)check(bool(v->step(dt)),"settle");
    double start=v->body().pose().center.z;
    VehicleReport r;
    for(int i=0;i<240;++i){auto next=v->step(dt,{0.6,0,false});check(bool(next),"drive");r=*next;}
    check(r.motor_force>0&&r.speed>0.5&&v->body().pose().center.z>start+0.5,"hybrid moves");
    check(v->hit_part(2,1)&&v->damage().health(2)<1,"partial damage");
    check(!v->hit_part(2,10000)&&v->energy().alive(2)&&v->world().body_count()==1,"unsupported fracture transactional");
    check(!v->break_rigid_bond(1,2)&&*v->hybrid_design()==d,"immutable frame");
    auto electric=Vehicle::create_hybrid(design(true));check(bool(electric),"electric frame");
    const auto initial=electric->energy().charge(7);
    for(int i=0;i<360;++i)check(bool(electric->step(dt)),"electric settle");
    for(int i=0;i<120;++i){auto next=electric->step(dt,{0.6,0,false});check(bool(next),"electric drive");r=*next;}
    check(r.motor_force>0&&r.delivered_energy>0&&electric->energy().charge(7)<initial,"powered hybrid");
    std::cout<<"hybrid runtime checks passed\n";
}
