#include "arena.h"
#include "play_session.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design d;d.blocks=demo->vehicle().design();
    auto a=Arena::create();check(bool(a),"arena");
    check(a->spawn(1,d,{0,1,0})&&a->spawn(2,d,{0,1,8}),"two cars");
    check(!a->spawn(3,d,{0,1,0})&&a->world().body_count()==2,"overlap rejected");
    check(&a->vehicle(1)->world()==&a->vehicle(2)->world(),"shared world");
    const auto id=a->vehicle(2)->root_id();
    check(a->owner(id)==2,"stable ownership");
    check(!a->step({{3,{1,0,false}}}),"unknown input rejected");
    bool touched=false;
    for(int i=0;i<1200;++i){
        auto r=a->step({{1,{0.8,0,false}},{2,{0,0,true}}});check(r&&r->tick==static_cast<unsigned>(i+1),"single world tick");
        touched|=r->world.contacts>0;
    }
    check(touched,"vehicle collision");
    check(a->remove(1)&&a->world().body_count()==a->vehicle(2)->owned_bodies().size(),"remove only owned");
    check(a->step().has_value(),"step after disconnect");
    check(a->spawn(4,d,{15,1,0}),"replacement");
    auto map=cv::maps::proving_ground();auto b=Arena::create(map);
    check(b&&b->spawn(1,d,{0,1,0})&&b->spawn(2,d,{0,1,-7}),"shared map");
    check(b->world().body_count()==14,"two cars plus 12 map objects");
    for(int i=0;i<120;++i)check(b->step().has_value(),"map tick");
    std::cout<<"arena checks passed\n";
}
