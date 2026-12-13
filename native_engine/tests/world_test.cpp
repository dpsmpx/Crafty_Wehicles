#include "physics_world.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
Body cube(Vec3 position,Vec3 velocity={}){
    cv::domain::Cluster c;c.properties.mass=12;c.properties.inertia={2,2,2,0,0,0};c.shapes.push_back({1,{0,0,0},12});
    auto b=Body::create(c,position);check(bool(b),"cube");
    check(b->reset({position,{}},velocity),"initial velocity");return std::move(*b);
}
int main(){
    auto a=make_box({0,0,0},{0.5,0.5,0.5}),b=make_box({0.8,0,0},{0.5,0.5,0.5});
    check(a&&b,"boxes");
    auto hit=intersect(*a,*b);check(hit&&near(hit->depth,0.2)&&near(hit->normal.x,1),"SAT face");
    FaceManifoldScratch manifold_scratch;
    const auto& face=face_manifold_into(manifold_scratch,*a,*b,*hit);
    check(face.size()==4,"four face contacts");
    const auto capacity=face.capacity();
    const auto expected=face;
    for(int k=0;k<20;++k){
        const auto& repeated=face_manifold_into(manifold_scratch,*a,*b,*hit);
        check(repeated.size()==expected.size()&&repeated.capacity()==capacity,"manifold storage reused");
        for(std::size_t i=0;i<repeated.size();++i)
            check(norm(repeated[i].point-expected[i].point)<1e-12&&near(repeated[i].depth,expected[i].depth),"manifold order and depth");
    }
    auto cylinder=make_cylinder({0.8,0,0},0.5,0.5);
    check(cylinder&&face_manifold_into(manifold_scratch,*a,*cylinder,*hit).size()==1,"fallback clears old manifold");
    check(face_manifold_into(manifold_scratch,*a,*b,*hit).size()==4,"manifold rebuild after fallback");
    auto rotated=make_box({1.1,0,0},{0.5,0.5,0.5},rotation_delta({0,1,0},std::acos(-1.0)/4));
    check(rotated&&intersect(*a,*rotated),"rotated intersection");
    auto distant=make_box({2,0,0},{0.5,0.5,0.5});check(distant&&!intersect(*a,*distant),"separation");
    check(!make_box({0,0,0},{0,1,1}),"degenerate box");
    constexpr double dt=1.0/120;
    {
        Ground wet;auto field=Heightfield::create(3,3,-10,-10,10,std::vector<double>(9,-5));
        check(bool(field),"wet world field");wet.field=std::make_shared<Heightfield>(*field);
        wet.water={{-8,-8,8,8,0}};
        World pool;
        auto floater=Body::box({-2,-1,0},{0.5,0.5,0.5},500);
        auto sinker=Body::box({2,-1,0},{0.5,0.5,0.5},2000);
        check(floater&&sinker&&pool.add_body(1,std::move(*floater))&&pool.add_body(2,std::move(*sinker)),"water world setup");
        auto initial=pool.step(dt,{0,-9.81,0},&wet);
        check(initial&&initial->ground_reports.at(1).submerged_fraction==1&&initial->ground_reports.at(2).buoyancy_force>0,"world water reports");
        for(int i=0;i<600;++i){
            auto tick=pool.step(dt,{0,-9.81,0},&wet);
            check(tick&&tick->skipped_integrations==0,"wet world integration");
        }
        check(std::abs(pool.body(1)->pose().center.y)<0.2&&pool.body(2)->pose().center.y<-4&&pool.body(2)->pose().center.y>=-4.501,"float and sink to real bed");
    }
    {
        World woodland;
        auto trunk=woodland.add_tree_obstacle(800000,{2,1,0},0.25,1);
        check(trunk&&woodland.tree_obstacle(800000)&&woodland.add_body(1,cube({0,1,0},{4,0,0})),"physical trunk fixture");
        bool collision=false;
        for(int i=0;i<180;++i){auto tick=woodland.step(dt,{});check(bool(tick),"tree collision step");collision|=tick->contacts>0;}
        check(collision&&woodland.body(1)->pose().center.x<1.4,"physical trunk stops moving body");
        check(woodland.remove_obstacle(800000)&&!woodland.tree_obstacle(800000),"clear trunk metadata");
        check(woodland.add_static_cylinder(800000,{2,1,0},0.25,1)&&!woodland.tree_obstacle(800000),"ordinary cylinder not marked as tree");
    }
    World wall;
    check(wall.add_body(1,cube({0,1,0},{4,0,0}))&&wall.add_obstacle(2,{2,1,0},{0.25,2,2}),"wall setup");
    bool touched=false;
    for(int i=0;i<180;++i){auto r=wall.step(dt,{});check(bool(r),"wall step");touched|=r->contacts>0;}
    check(touched&&wall.body(1)->pose().center.x<1.27&&std::abs(wall.body(1)->velocity().x)<0.05,"wall stops body");
    World crash;check(crash.set_material({0,1}),"elastic material");
    check(crash.add_body(1,cube({-1,1,0},{3,0,0}))&&crash.add_body(2,cube({1,1,0},{-3,0,0})),"crash setup");
    bool collided=false;
    for(int i=0;i<120;++i){auto r=crash.step(dt,{});check(bool(r),"crash step");collided|=r->contacts>0;}
    check(collided&&crash.body(1)->velocity().x<-2.9&&crash.body(2)->velocity().x>2.9,"elastic collision");
    check(near(crash.body(1)->velocity().x+crash.body(2)->velocity().x,0),"momentum");
    World sparse;
    for(unsigned i=1;i<=16;++i)check(sparse.add_body(i,cube({double(i)*4,1,0})),"sparse add");
    auto sr=sparse.step(dt,{});check(sr&&sr->broad_pairs==0&&sr->box_tests==0,"broad phase");
    World hitch;
    check(hitch.add_body(1,cube({0,2,0}))&&hitch.add_body(2,cube({0,2,-1})),"hitch bodies");
    check(hitch.pin(1,2,{0,2,-0.5})&&!hitch.pin(1,2,{0,2,-0.5}),"pin");
    for(int i=0;i<240;++i){
        auto* lead=hitch.body(1);check(lead->add_force({0,0,24},lead->pose().center),"pull");
        auto r=hitch.step(dt,{});check(r&&r->contacts==0,"linked collision exclusion");
    }
    const auto& p=hitch.pins()[0];
    check(!p.broken&&norm(hitch.body(1)->point_from_local(p.local_a)-hitch.body(2)->point_from_local(p.local_b))<0.03,"pin anchor");
    check(hitch.body(2)->pose().center.z>0,"trailer pulled");
    World weak;
    check(weak.add_body(1,cube({0,2,0},{0,0,10}))&&weak.add_body(2,cube({0,2,-1}))&&weak.pin(1,2,{0,2,-0.5},0.1),"weak pin");
    auto wr=weak.step(dt,{});check(wr&&wr->broken_pins==1,"break threshold");
    // A pin broken during the solve excludes the pair for that tick only.
    // The following tick must rebuild exclusions and see the overlap.
    World release;
    release.enable_ccd(false);
    check(release.add_body(7,cube({0,2,0}))&&release.add_body(3,cube({0.8,2,0},{-1,0,0}))&&
        release.pin(7,3,{0.4,2,0},0.001),"reversed-ID weak pin");
    auto first_tick=release.step(dt,{});
    check(first_tick&&first_tick->contacts==0&&first_tick->broken_pins==1,"pin excluded until solver break");
    auto second_tick=release.step(dt,{});
    check(second_tick&&second_tick->contacts>0,"broken pin no longer excludes collision");
    // Flexible links never disable collisions, including reversed IDs.
    World flexible;
    flexible.enable_ccd(false);
    check(flexible.add_body(7,cube({0,2,0}))&&flexible.add_body(3,cube({0.8,2,0}))&&
        flexible.rope(7,3,{0,2,0},{0.8,2,0},2)&&
        flexible.spring(3,7,{0.8,2,0},{0,2,0},0.8,100,10,1000,10000),"flex links");
    auto flex_tick=flexible.step(dt,{});
    check(flex_tick&&flex_tick->contacts>0,"flex links retain collision");
    // Releasing and reusing a fixed gripper slot must not leave a stale
    // exclusion. World anchors continue to use a null second endpoint.
    World grip_world;
    grip_world.enable_ccd(false);
    check(grip_world.add_body(9,cube({0,2,0}))&&grip_world.add_body(4,cube({0.8,2,0}))&&
        grip_world.anchor(9,{0,2,0}),"anchored grip fixture");
    auto slot=grip_world.grip(9,4,{0.4,2,0},10000);
    check(bool(slot),"fixed grip");
    auto held=grip_world.step(dt,{});
    check(held&&held->contacts==0,"fixed grip excludes collision");
    check(grip_world.release_grip(*slot),"release grip");
    auto free_tick=grip_world.step(dt,{});
    check(free_tick&&free_tick->contacts>0,"released grip collides");
    check(grip_world.grip(4,9,{0.4,2,0},10000,slot)==slot,"reuse grip slot");
    auto reheld=grip_world.step(dt,{});
    check(reheld&&reheld->contacts==0,"reused grip excludes collision");
    check(!weak.step(1),"invalid tick");
    std::cout<<"world checks passed\n";
}
