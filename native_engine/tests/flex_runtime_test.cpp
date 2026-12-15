#include "workbench.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace fr=cv::frame;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
fr::Design fixture(fr::FlexKind kind){
    auto session=cv::play::Session::create();check(bool(session),"demo");
    fr::Design d;d.blocks=session->vehicle().design();
    auto p=std::find_if(d.blocks.parts.begin(),d.blocks.parts.end(),[](const auto& p){return p.anchor==dm::Cell{0,0,-1};});
    check(p!=d.blocks.parts.end(),"rear block");
    const auto rear=p->id,cargo=d.blocks.next_id;
    check(dm::add_part(d.blocks,"block",{0,0,-4})==dm::Fault::none,"cargo");
    d.nodes={{1,{0,0,-6},fr::Port{rear,{0,0,-1},{0,0,-1}}},{2,{0,0,-14},fr::Port{cargo,{0,0,-4},{0,0,1}}}};
    fr::Flex f;f.id=1;f.a=1;f.b=2;f.kind=kind;f.rest=2;
    f.max_force=10000;f.break_force=100000;
    if(kind!=fr::FlexKind::spring)f.stiffness=0;
    if(kind==fr::FlexKind::rope)f.damping=0;
    d.flex.push_back(f);return d;
}
static void guided_suspension(){
    fr::Design d;auto& b=d.blocks;
    const auto add=[&](const char* kind,dm::Cell at,unsigned yaw=0){
        const auto id=b.next_id;
        check(dm::add_part(b,kind,at,yaw)==dm::Fault::none,"guided part");
        return id;
    };
    add("cab",{0,1,0});const auto motor=add("motor",{0,1,1});
    const auto spare=add("block",{0,1,-1});
    for(int x:{-1,1})for(int z:{-1,1})add("wheel_drive",{x,1,z});
    const auto hinge=add("suspension_hinge",{0,1,2});
    const auto carrier=add("suspension_carrier",{0,1,3},2);
    add("wheel_free",{-1,1,3});add("wheel_free",{1,1,3});
    d.nodes={{1,{0,6,4},fr::Port{motor,{0,1,1},{0,1,0}}},
             {2,{0,6,12},fr::Port{carrier,{0,1,3},{0,1,0}}}};
    fr::Flex spring;spring.id=1;spring.a=1;spring.b=2;spring.rest=1.8;spring.stiffness=1800;
    spring.damping=0;spring.max_force=10000;spring.break_force=100000;
    fr::Flex damper=spring;damper.id=2;damper.kind=fr::FlexKind::damper;damper.stiffness=0;damper.damping=180;
    d.flex={spring,damper};
    fr::MultiAssembly plan;
    check(fr::uses_multi(d)&&fr::compile_multi(d,plan)==fr::Fault::none&&plan.plan.clusters.size()==2&&
          plan.plan.links.size()==1&&plan.plan.owner.at(hinge)!=plan.plan.owner.at(carrier),"guided spring and damper compile");
    auto saved=fr::encode_json(d);fr::Design loaded;
    check(saved&&fr::decode_json(*saved,loaded),"guided save/load");
    for(bool reverse:{false,true}){
        auto v=Vehicle::create_hybrid(loaded,{0,3,0},reverse);
        check(v&&v->world().body_count()==2&&v->world().actuators().size()==1&&v->world().springs().size()==2,"guided runtime");
        check(v->world().actuators().front().force==0&&v->mechanism_states().empty(),"no powered pivot");
        check(v->world().springs()[0].stiffness==1800&&v->world().springs()[1].stiffness==0&&
              v->world().springs()[1].damping==180,"independent spring and damper parameters");
        check(bool(v->step(1.0/120))&&v->world().springs()[0].force!=0,"actual spring force");
        const auto scene=cv::render::capture(*v);
        check(scene.springs.size()==2,"both physical links captured");
        check(v->hit_part(spare,10000),"unrelated fracture");
        const auto& joint=v->world().actuators().front();
        check(!joint.broken&&v->part_owner(hinge)==joint.a&&v->part_owner(carrier)==joint.b,"surviving hinge ports retained");
        check(!v->world().springs()[0].broken&&!v->world().springs()[1].broken,"surviving flex ports retained");
        check(v->hit_part(carrier,10000),"carrier destruction");
        check(v->world().actuators().front().broken&&v->world().springs()[0].broken&&v->world().springs()[1].broken,"destroyed endpoint releases all links");
    }
    auto no_flex=d;no_flex.flex.clear();
    check(fr::uses_multi(no_flex)&&Vehicle::create_hybrid(no_flex).has_value(),"hinge and free ports without flex");
    auto bad=d;bad.blocks.parts[carrier-1].yaw=0;
    check(fr::compile_multi(bad,plan)==fr::Fault::articulation,"reject wrong mating face");
    bad=d;
    check(dm::add_part(bad.blocks,"block",{0,0,2})==dm::Fault::none&&dm::add_part(bad.blocks,"block",{0,0,3})==dm::Fault::none,"rigid bypass fixture");
    check(fr::compile_multi(bad,plan)==fr::Fault::articulation,"reject rigid bypass");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->load(*saved)&&wb->command("play")=="OK PLAY","guided editor test drive");
}
int main(){
    guided_suspension();
    for(auto kind:{fr::FlexKind::spring,fr::FlexKind::rope,fr::FlexKind::damper}){
        auto d=fixture(kind);fr::MultiAssembly plan;
        check(fr::compile_multi(d,plan)==fr::Fault::none&&plan.plan.clusters.size()==2,"two rigid components");
        auto bytes=fr::encode_json(d);fr::Design loaded;check(bytes&&fr::decode_json(*bytes,loaded),"saved links");
        auto v=Vehicle::create_hybrid(loaded);
        check(v&&v->world().body_count()==2&&v->wheels().size()==6,"vehicle runtime");
        const Vec3 origin{12,1,-9};
        auto normal=Vehicle::create_hybrid(loaded,origin),reversed=Vehicle::create_hybrid(loaded,origin,true);
        check(normal&&reversed&&reversed->world().body_count()==2,"mirrored flexible spawn");
        const auto mirror=[&](Vec3 p){const auto d=p-origin;return origin+Vec3{-d.x,d.y,-d.z};};
        const auto compare=[&](const auto& a,const auto& b){
            check(norm(reversed->world().body(b.a)->point_from_local(b.local_a)-mirror(normal->world().body(a.a)->point_from_local(a.local_a)))<1e-9,"mirrored flexible anchor A");
            check(norm(reversed->world().body(b.b)->point_from_local(b.local_b)-mirror(normal->world().body(a.b)->point_from_local(a.local_b)))<1e-9,"mirrored flexible anchor B");
        };
        if(kind==fr::FlexKind::rope)compare(normal->world().ropes().front(),reversed->world().ropes().front());
        else compare(normal->world().springs().front(),reversed->world().springs().front());
        check(bool(reversed->step(1.0/120)),"mirrored flexible physics tick");
        const auto cargo=d.blocks.parts.back().id;
        check(v->part_owner(cargo)&&*v->part_owner(cargo)!=v->root_id(),"separate cargo");
        check(v->world().ropes().size()==(kind==fr::FlexKind::rope?1u:0u),"rope count");
        check(v->world().springs().size()==(kind!=fr::FlexKind::rope?1u:0u),"spring or damper count");
        auto scene=cv::render::capture(*v);check(scene.ropes.size()+scene.springs.size()==1,"visible link");
        for(int i=0;i<240;++i)check(bool(v->step(1.0/120,{0.4,0,false})),"simulate links");
        check(finite(v->body().pose().center),"finite root");
        check(v->hit_part(cargo,10000),"damage connected cargo");
        check(kind==fr::FlexKind::rope?v->world().ropes()[0].broken:v->world().springs()[0].broken,"release broken endpoint");
    }
    auto d=fixture(fr::FlexKind::spring);
   d.nodes[1].port.reset();d.nodes[1].quarter={4,8,-14};
    check(!Vehicle::create_hybrid(d),"reject massless endpoint");
    d=fixture(fr::FlexKind::rope);
    auto rear=d.nodes.front().port->part;
    d.nodes[1]={2,{0,-2,-4},fr::Port{rear,{0,0,-1},{0,-1,0}}};
    check(!Vehicle::create_hybrid(d),"same body link");
    // A surviving rear port retains its rope when an unrelated rigid bond
    // breaks elsewhere. Destruction of the actual port still releases it.
    auto retained=fixture(fr::FlexKind::rope);
    auto rear_port=retained.nodes[0].port->part;
    auto cargo_id=retained.nodes[1].port->part;
    auto r=Vehicle::create_hybrid(retained);check(bool(r),"retention fixture");
    auto cab=std::find_if(retained.blocks.parts.begin(),retained.blocks.parts.end(),[](const auto& p){return p.kind=="cab";});
    check(cab!=retained.blocks.parts.end(),"cab");
    check(r->hit_part(cab->id,10000),"unrelated fracture");
    check(!r->world().ropes()[0].broken&&r->part_owner(rear_port)==r->world().ropes()[0].a,"surviving port");
    check(r->hit_part(cargo_id,10000)&&r->world().ropes()[0].broken,"destroyed endpoint");
    // Remote motor and steering axle belong to their own rigid chassis.
    auto powered=fixture(fr::FlexKind::spring);
    check(dm::add_part(powered.blocks,"motor",{0,1,-4})==dm::Fault::none,"remote motor");
    check(dm::add_part(powered.blocks,"wheel_drive",{-1,0,-4})==dm::Fault::none,"remote drive");
    check(dm::add_part(powered.blocks,"wheel_steer",{1,0,-4})==dm::Fault::none,"remote steer");
    auto remote=Vehicle::create_hybrid(powered);check(bool(remote),"powered group");
    auto step=remote->step(1.0/120,{0.6,1,false});check(step&&step->motor_force>650,"local plus remote power");
    bool steered=false;for(const auto& w:remote->wheels())if(w.owner!=remote->root_id()&&w.steering&&w.angle>0)steered=true;
    check(steered,"remote steering");
    World world;
    auto a=Body::box({0,0,0},{0.5,0.5,0.5},10),b=Body::box({3,0,0},{0.5,0.5,0.5},10);
    check(a&&b&&world.add_body(1,std::move(*a))&&world.add_body(2,std::move(*b)),"force rope bodies");
    auto rope=world.force_rope(1,2,{0,0,0},{3,0,0},2,100,100000);
    check(rope&&world.step(1.0/120,{})&&world.ropes()[*rope].tension_impulse<=100.0/120+1e-8,"force cap");
    auto weak=world.force_rope(1,2,{0,0,0},{3,0,0},2,0.1,0.1);
    check(weak&&world.step(1.0/120,{})&&world.ropes()[*weak].broken,"force based rupture");
    auto wb=cv::editor::Workbench::create();
    auto good=fr::encode_json(fixture(fr::FlexKind::spring));
    check(wb&&good&&wb->command("edit")=="OK EDIT"&&wb->load(*good)&&wb->command("play")=="OK PLAY","editor test drive with links");
    check(wb->vehicle().world().body_count()==6,"test map with two construction bodies");
    // A real optional rear module: validate ownership, link anchors,
    // rendering, settlement and low-speed drive. No new solver constants
    // or tire collisions. Do not equate this with a guided suspension.
    {
        auto d=cv::engineering::preset("sprung_bogie");check(bool(d),"bogie fixture");
        auto v=Vehicle::create_hybrid(*d);check(bool(v)&&v->owned_bodies().size()==2,"bogie bodies");
        check(v->world().springs().size()==8&&v->world().ropes().size()==2,"bogie physical restraints");
        unsigned main_wheels=0,bogie_wheels=0;
        for(const auto& w:v->wheels()){
            check(w.attached&&w.radius==dm::wheel_radius,"bogie hub geometry");
            if(w.owner==v->root_id())++main_wheels;else ++bogie_wheels;
        }
        check(main_wheels==4&&bogie_wheels==2,"bogie independent axle ownership");
        const auto scene=cv::render::capture(*v);
        check(scene.springs.size()==8&&scene.ropes.size()==2&&scene.wheel_mounts.size()==6,"bogie visible joints and hubs");
        constexpr double dt=1.0/120;
        const auto log_state=[&](const char* stage,const VehicleReport& report){
            std::cout<<"BOGIE_STATE stage="<<stage<<" grounded="<<report.grounded<<" motor="<<report.motor_force
                     <<" speed="<<report.speed<<" contacts="<<report.world.contacts<<std::endl;
            for(auto id:v->owned_bodies()){
                const auto* body=v->world().body(id);const auto pose=body->pose();
                const auto ground=report.world.ground_reports.find(id);
                std::cout<<"BOGIE_BODY id="<<id<<" y="<<pose.center.y<<" z="<<pose.center.z
                         <<" up_y="<<rotate(pose.rotation,{0,1,0}).y<<" forward_y="<<rotate(pose.rotation,{0,0,1}).y
                         <<" ground_contacts="<<(ground==report.world.ground_reports.end()?0:ground->second.contacts)<<std::endl;
            }
            for(const auto& w:v->wheels())std::cout<<"BOGIE_WHEEL id="<<w.id<<" owner="<<w.owner<<" contact="<<w.contact
                <<" load="<<w.load<<" request="<<w.drive_request<<" traction="<<w.longitudinal
                <<" length="<<w.suspension_length<<" compression="<<w.compression<<std::endl;
            for(const auto& spring:v->world().springs())std::cout<<"BOGIE_SPRING force="<<spring.force
                <<" broken="<<spring.broken<<std::endl;
        };
        VehicleReport report;
        for(int i=0;i<360;++i){
            auto next=v->step(dt);check(bool(next),"bogie settle tick");report=*next;
        }
        log_state("settled",report);
        const auto start=v->body().pose().center;
        for(int i=0;i<240;++i){
            auto next=v->step(dt,{0.25,0,false});check(bool(next),"bogie drive tick");report=*next;
            if(i==119)log_state("drive-mid",report);
        }
        log_state("drive-end",report);
        for(const auto& spring:v->world().springs())check(!spring.broken&&std::isfinite(spring.force),"bogie intact spring");
        for(const auto& rope:v->world().ropes())check(!rope.broken,"bogie intact restraint");
        for(auto id:v->owned_bodies())check(finite(v->world().body(id)->pose().center),"bogie finite body");
        std::cout<<"SPRUNG_BOGIE distance="<<v->body().pose().center.z-start.z<<" wheels="<<v->wheels().size()<<std::endl;
        check(v->cab_operational()&&v->wheels().size()==6&&v->body().pose().center.z>start.z+0.05,"bogie low speed drive");
        check(report.motor_force>1000&&report.grounded>=4,"bogie powered and supported");
        for(auto id:v->owned_bodies()){
            check(rotate(v->world().body(id)->pose().rotation,{0,1,0}).y>0.8,"bogie upright");
            check(std::any_of(v->wheels().begin(),v->wheels().end(),[&](const auto& w){return w.owner==id&&w.contact&&w.load>0;}),"each bogie group has tire support");
        }
        check(*v->hybrid_design()==*d,"bogie immutable blueprint");
    }
    std::cout<<"flex runtime checks passed\n";
}
