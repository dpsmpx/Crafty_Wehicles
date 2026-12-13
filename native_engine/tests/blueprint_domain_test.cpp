#include "blueprint_domain.h"
#include <cstdlib>
#include <iostream>
using namespace cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
void add(Blueprint& b,const char* kind,Cell c,unsigned yaw=0){check(add_part(b,kind,c,yaw)==Fault::none,kind);}
Blueprint car(){
    Blueprint b;
    add(b,"cab",{0,1,0}); add(b,"motor",{0,1,1}); add(b,"block",{0,1,-1});
    for(int z=-1;z<=1;++z) for(int x:{-1,1}) add(b,z==1?"wheel_steer":"wheel_drive",{x,1,z});
    return b;
}
int main(){
    check(specs.size()==72,"catalog count");
    std::set<std::string_view> ids;
    for(const auto& s:specs)check(ids.insert(s.id).second&&s.mass>0&&s.durability>0&&s.size.x%2==1,"catalog invariants");
    check(find_spec("motor_heavy")->power==1250&&find_spec("battery_large")->capacity==300,"legacy balance");
    check(find_spec("armor_long")->durability==260&&find_spec("wheel_offroad_drive")->has(Flag::drive),"metadata");
    check(std::set<Rotation>(bases.begin(),bases.end()).size()==24,"rotations");
    check(bases[0].z==Cell{0,0,1}&&bases[1].z==Cell{1,0,0}&&bases[2].z==Cell{0,0,-1},"legacy yaw");
    auto cells=footprint(*find_spec("platform"),{0,0,0},0);
    check(cells.size()==6&&std::find(cells.begin(),cells.end(),Cell{-1,0,1})!=cells.end(),"centered platform");
    auto rotated=footprint(*find_spec("beam_5"),{0,0,0},1);
    check(rotated.size()==5&&rotated.back()==Cell{4,0,0},"rotated beam");
    check(find_spec("axle_mount")->has(Flag::wheel_mount)&&find_spec("suspension_mount")->has(Flag::wheel_mount),"standalone mounts");
    const auto* paired=find_spec("paired_axle");
    check(paired&&paired->has(Flag::wheel_mount)&&paired->size==Cell{3,1,1}&&footprint(*paired,{0,0,0},0).size()==3,"paired axle catalog footprint");
    auto b=car(); Plan p;
    check(plan(b,p)==Fault::none&&p.clusters.size()==1&&p.clusters[0].wheels.size()==6,"six wheel");
    check(std::abs(p.clusters[0].properties.mass-156)<1e-9,"actual legacy masses");
    auto old=b;
    check(add_part(b,"platform",{0,1,0})==Fault::overlap&&b==old,"rollback");
    check(add_part(b,"unknown",{0,2,0})==Fault::type&&b==old,"unknown id");
    check(add_part(b,"beam_5",{0,0,16})==Fault::bounds&&b==old,"bounds");
    Index i; auto invalid=b; invalid.next_id=1; check(index(invalid,i)==Fault::sequence,"sequence");
    add(b,"coupler",{0,1,2}); add(b,"trailer_hitch",{0,1,3},2); add(b,"block",{0,1,4});
    add(b,"wheel_free",{-1,1,4});add(b,"wheel_free",{1,1,4});
    check(plan(b,p)==Fault::none&&p.clusters.size()==2&&p.links.size()==1&&p.links[0].type==Edge::hitch,"trailer");
    auto rev=b; std::reverse(rev.parts.begin(),rev.parts.end());Plan other;
    check(plan(rev,other)==Fault::none&&p.owner==other.owner&&p.links[0].part_a==other.links[0].part_a,"stable plan");
    add(b,"motor",{0,2,4});check(plan(b,p)==Fault::trailer_drive,"powered trailer legacy gate");
    b=car();
    add(b,"servo_heavy",{0,2,0},4); // replaced below with explicit upward base orientation
    auto base=std::find_if(bases.begin(),bases.end(),[](auto r){return r.z==Cell{0,1,0};});
    auto head=std::find_if(bases.begin(),bases.end(),[](auto r){return r.z==Cell{0,-1,0};});
    b.parts.back().yaw=static_cast<unsigned>(base-bases.begin());
    add(b,"actuator_head",{0,3,0},static_cast<unsigned>(head-bases.begin()));
    check(plan(b,p)==Fault::none&&p.links.size()==1&&p.links[0].type==Edge::servo,"servo cluster");
    b=car();add(b,"block",{8,0,8});check(plan(b,p)==Fault::link_tree,"disconnected");
    b=car();add(b,"wheel_free",{9,0,9});check(plan(b,p)==Fault::wheel_attachment,"orphan wheel");
    b=car(); auto next=b.next_id; check(erase_part(b,2)&&b.next_id==next&&plan(b,p)==Fault::wheel_attachment,"motor removal leaves orphan wheels");
    std::cout<<"legacy domain checks passed\n";
}
