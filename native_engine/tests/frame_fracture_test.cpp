#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace fr=cv::frame;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
fr::Design design(){
    fr::Design d;
    auto add=[&](const char* kind,dm::Cell p){auto id=d.blocks.next_id;check(dm::add_part(d.blocks,kind,p)==dm::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0});auto motor=add("motor",{0,1,4});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});
    add("wheel_free",{-1,1,4});add("wheel_free",{1,1,4});
    d.nodes={{1,{0,4,2},fr::Port{cab,{0,1,0},{0,0,1}}},{2,{0,4,14},fr::Port{motor,{0,1,4},{0,0,-1}}},{3,{4,8,8},{}}};
    d.beams={{1,1,2,fr::Material::aluminum,fr::Section::standard},{2,1,3,fr::Material::aluminum,fr::Section::light},{3,2,3,fr::Material::aluminum,fr::Section::light}};
    return d;
}
int main(){
    const auto d=design();
    auto body=fr::make_body(d,{0,4,0});check(bool(body),"body");
    check(body->reset({body->pose().center,rotation_delta({0,1,0},0.3)},{3,2,1},{5,40,9}),"moving");
    auto damage=Damage::create(d.blocks);check(bool(damage),"damage");
    fr::FrameDamage broken;broken.nodes.insert(1);
    auto pieces=fr::split(d,{1,2,3,4,5,6},{1,2,3},*body,*damage,broken);
    check(pieces&&pieces->size()==2,"node separates cab");
    const auto permuted=fr::split(d,{6,5,4,3,2,1},{3,2,1},*body,*damage,broken);
    check(permuted&&permuted->size()==pieces->size(),"hybrid permutation count");
    for(std::size_t k=0;k<pieces->size();++k){
        const auto& lhs=(*pieces)[k];const auto& rhs=(*permuted)[k];
        check(lhs.cluster.parts==rhs.cluster.parts&&lhs.beams==rhs.beams&&lhs.cluster.wheels==rhs.cluster.wheels&&
              lhs.cluster.properties.mass==rhs.cluster.properties.mass&&norm(lhs.body.pose().center-rhs.body.pose().center)==0&&
              norm(lhs.body.angular_momentum()-rhs.body.angular_momentum())==0,"hybrid permutation parity");
    }
    check(!fr::split(d,{1,1},{1},*body,*damage,broken),"duplicate parts rejected");
    double total=0;Vec3 linear{},angular{};
    for(const auto& p:*pieces){
        const double mass=p.cluster.properties.mass;total+=mass;
        const auto v=p.body.velocity();
        linear=linear+v*mass;
        angular=angular+p.body.angular_momentum()+cross(p.body.pose().center-body->pose().center,v*mass);
    }
    check(std::abs(total-1/body->inverse_mass())<1e-6,"mass");
    check(norm(linear-body->velocity()*total)<1e-6&&norm(angular-body->angular_momentum())<1e-5,"momentum");
    check(!fr::split(d,{1,2,3,4,5,6},{1,2,3},*body,*damage,broken,1),"budget");
    auto v=Vehicle::create_hybrid(d);check(bool(v),"vehicle");
    const auto root=v->root_id();
    check(v->break_beam(1)&&v->world().body_count()==2&&v->beam_owner(1)!=root,"beam debris");
    check(v->part_owner(2)==root,"alternate path retains connection");
    check(v->break_node(1)&&v->world().body_count()==3&&v->part_owner(2)!=root,"node split");
    check(v->beam_owner(1)!=v->beam_owner(2),"previous debris not reattached");
    check(v->frame_damage().beams.contains(1)&&v->frame_damage().nodes.contains(1),"persistent failure");
    check(!v->break_node(1)&&!v->break_beam(999),"invalid");
    auto r=v->step(1.0/120,{1,0,false});
    check(r&&r->motor_force==0,"separated motor");
    check(v->hit_part(3,10000)&&v->wheels().size()==3,"detached wheel");
    check(*v->hybrid_design()==d,"immutable source");
    for(int i=0;i<120;++i)check(bool(v->step(1.0/120)),"fragment ticks");
    std::cout<<"hybrid fracture checks passed\n";
}
