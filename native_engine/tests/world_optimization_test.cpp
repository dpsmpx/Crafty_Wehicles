#include "physics_world.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body box(Vec3 p,Vec3 half,Vec3 speed={}){
    auto b=Body::box(p,half,10);check(bool(b),"body");check(b->reset({p,{}},speed),"reset");return std::move(*b);
}
int main(){
    constexpr double dt=1.0/120;
    auto a=make_box({0,2,0},{0.1,0.1,0.1}),b=make_box({1,2,0},{0.05,1,1});
    auto h=sweep(*a,*b,{2,0,0},{});
    check(h&&std::abs(h->fraction-0.425)<1e-8&&h->normal.x>0.99,"linear TOI");
    check(!sweep(*a,*b,{-2,0,0},{})&&!sweep(*a,*b,{0,0,2},{}),"misses");
    auto barrel=make_cylinder({0,2,0},0.1,0.2);check(barrel&&sweep(*barrel,*b,{2,0,0},{}),"prism sweep");
    World fast;check(fast.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&fast.add_obstacle(2,{1,2,0},{0.05,1,1}),"thin wall");
    auto r=fast.step(dt,{});
    check(r&&r->ccd_contacts==1&&fast.body(1)->pose().center.x<0.86&&std::abs(fast.body(1)->velocity().x)<1e-7,"no tunneling");
    check(!r->impacts.empty()&&r->impacts[0].impulse>0,"continuous impact report");
    World discrete;discrete.enable_ccd(false);
    check(discrete.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0}))&&discrete.add_obstacle(2,{1,2,0},{0.05,1,1})&&discrete.step(dt,{})&&discrete.body(1)->pose().center.x>1.5,"discrete baseline");
    World pair;check(pair.set_material({0,1}),"elastic");
    check(pair.add_body(1,box({-1,2,0},{0.1,0.1,0.1},{240,0,0}))&&pair.add_body(2,box({1,2,0},{0.1,0.1,0.1},{-240,0,0})),"fast pair");
    r=pair.step(dt,{});check(r&&r->ccd_contacts==1&&pair.body(1)->velocity().x<-239&&pair.body(2)->velocity().x>239,"dynamic CCD");
    // Offset support must use the true overlapping face, not the midpoint
    // of two independent support centers (which can lie outside the overlap).
    auto platform=make_box({0,0,0},{2,0.5,2});
    auto load=make_box({1.7,0.99,0.2},{0.5,0.5,0.5});
    auto overlap=intersect(*platform,*load);check(bool(overlap),"support overlap");
    auto manifold=face_manifold(*platform,*load,*overlap);
    check(manifold.size()==4,"four support points");
    for(const auto& p:manifold)
        check(p.point.x>=1.2-1e-8&&p.point.x<=2+1e-8&&std::abs(p.point.y-0.495)<1e-8&&p.normal.y>0.99,"clipped overlap");
    auto reverse=intersect(*load,*platform);
    check(reverse&&face_manifold(*load,*platform,*reverse).size()==4,"reverse manifold");
    auto yawed=make_box({1.7,0.99,0.2},{0.5,0.5,0.5},rotation_delta({0,1,0},0.3));
    auto rotated_hit=intersect(*platform,*yawed);
    check(rotated_hit&&face_manifold(*platform,*yawed,*rotated_hit).size()>=3,"rotated support");
    World support;check(support.add_obstacle(2,{0,0,0},{2,0.5,2})&&support.add_body(1,box({0.7,0.99,0.2},{0.5,0.5,0.5})),"platform load");
    auto sr=support.step(dt,{0,-9.81,0});
    check(sr&&sr->contacts==4,"world uses support manifold");
    for(int i=0;i<240;++i)check(bool(support.step(dt,{0,-9.81,0})),"support tick");
    check(std::abs(support.body(1)->pose().center.y-1)<0.06&&norm(support.body(1)->velocity())<0.2,"supported load remains stable");
    // Prescribed translation contributes relative surface velocity without
    // changing platform motion in response to a dynamic load.
    World lift;
    check(!lift.add_kinematic_box(2,{0,0,0},{2,0.5,2},{4,0,0}),"kinematic speed bound");
    check(lift.add_kinematic_box(2,{0,0,0},{2,0.5,2},{0,0.5,0})&&lift.add_body(1,box({0,0.99,0},{0.5,0.5,0.5})),"lift load");
    for(int i=0;i<240;++i)check(bool(lift.step(dt)),"lift tick");
    check(std::abs(lift.obstacles().at(2).center.y-1)<1e-8&&std::abs(lift.body(1)->pose().center.y-2)<0.08,"lift carries load");
    check(!lift.set_kinematic_velocity(2,{0,4,0})&&!lift.set_kinematic_velocity(1,{})&&lift.set_kinematic_velocity(2,{}),"stop validation");
    for(int i=0;i<120;++i)check(bool(lift.step(dt)),"stopped lift");
    check(norm(lift.body(1)->velocity())<0.2,"load settles on stopped lift");
    check(lift.remove_obstacle(2)&&!lift.kinematic_velocity(2)&&!lift.remove_obstacle(2)&&lift.id_available(2),"remove platform");
    for(int i=0;i<60;++i)check(bool(lift.step(dt)),"fall after removal");
    check(lift.body(1)->pose().center.y<1.5,"removed support falls");
    World conveyor;
    check(conveyor.add_kinematic_box(2,{0,0,0},{4,0.5,4},{1,0,0})&&conveyor.add_body(1,box({0,0.99,0},{0.5,0.5,0.5})),"conveyor");
    for(int i=0;i<240;++i)check(bool(conveyor.step(dt)),"conveyor tick");
    check(conveyor.body(1)->pose().center.x>1&&std::abs(conveyor.body(1)->velocity().x-1)<0.2,"friction carries load");
    World moving_wall;
    check(moving_wall.add_kinematic_box(2,{1,2,0},{0.05,1,1},{-3,0,0})&&moving_wall.add_body(1,box({0,2,0},{0.1,0.1,0.1},{240,0,0})),"moving wall");
    r=moving_wall.step(dt,{});
    check(r&&r->ccd_contacts==1&&std::abs(moving_wall.body(1)->velocity().x+3)<1e-6&&moving_wall.body(1)->pose().center.x<0.826,"relative CCD against moving wall");
    Ground g;World resting;
    for(BodyId id=1;id<=32;++id)check(resting.add_body(id,box({double(id)*3,0.5,0},{0.5,0.5,0.5})),"resting props");
    for(int i=0;i<240;++i)check(bool(resting.step(dt,{0,-9.81,0},&g)),"settle");
    r=resting.step(dt,{0,-9.81,0},&g);
    check(r&&r->sleeping==32&&r->skipped_integrations==32&&r->ground_reports.empty(),"sleep savings");
    check(resting.body(1)->add_impulse({20,0,0},resting.body(1)->pose().center)&&!resting.body(1)->sleeping(),"external wake");
    r=resting.step(dt,{0,-9.81,0},&g);check(r&&r->sleeping==31,"isolated wake");
    auto* victim=resting.body(2);check(victim->sleeping(),"sleeping victim");
    check(resting.add_body(100,box({3.5,0.5,0},{0.2,0.2,0.2},{400,0,0})),"incoming body");
    r=resting.step(dt,{0,-9.81,0},&g);check(r&&!victim->sleeping()&&victim->velocity().x>0,"collision wakes");
    Ground lower;lower.height=-2;
    r=resting.step(dt,{0,-9.81,0},&lower);check(r&&r->sleeping==0&&resting.body(3)->velocity().y<0,"support removed");
    World attached;check(attached.add_body(1,box({0,0.5,0},{0.5,0.5,0.5}))&&attached.anchor(1,{0,0.5,0}),"anchored");
    for(int i=0;i<240;++i)check(bool(attached.step(dt,{0,-9.81,0},&g)),"linked tick");
    check(!attached.body(1)->sleeping(),"no linked sleep");
    World stress;
    for(BodyId id=1;id<=64;++id)check(stress.add_body(id,box({double(id%8)*3,0.5,double(id/8)*3},{0.5,0.5,0.5})),"64 bodies");
    for(int i=0;i<240;++i)check(bool(stress.step(dt,{0,-9.81,0},&g)),"stress");
    r=stress.step(dt,{0,-9.81,0},&g);check(r&&r->skipped_integrations==64&&r->box_tests==0&&r->sweep_tests==0,"bounded sparse workload");
    stress.enable_sleep(false);check(!stress.body(1)->sleeping(),"disable sleep");
    std::cout<<"sleep and translational CCD checks passed\n";
}
