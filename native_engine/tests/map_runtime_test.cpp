#include "play_session.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace maps=cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto map=maps::proving_ground();check(maps::valid(map),"official map");
    auto bytes=maps::encode(map);maps::Definition decoded;
    check(bytes&&maps::decode(*bytes,decoded)&&maps::encode(decoded)==bytes,"map roundtrip");
    auto invalid=map;invalid.objects.push_back(map.objects.front());check(!maps::valid(invalid),"duplicate ID");
    invalid=map;invalid.goals[0].body=999999;check(!maps::valid(invalid),"missing goal body");
    invalid=map;invalid.bridges[0].segments=33;check(!maps::valid(invalid),"bridge cap");
    check(!maps::decode("{\"format\":\"cv-map\",\"version\":1}",decoded)&&maps::encode(decoded)==bytes,"atomic invalid import");
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design design;design.blocks=demo->vehicle().design();
    auto session=cv::play::Session::from_map(map,design);check(bool(session),"load official map");
    check(session->vehicle().world().body_count()==13,"vehicle plus props and deck");
    check(session->vehicle().world().ropes().size()==18&&session->vehicle().world().pins().size()==9,"two side cables");
    check(session->ground().sample({0,0,22}).height==-2,"valley");
    for(int i=0;i<120;++i)check(bool(session->advance(8333334ns,{})),"map simulation");
    for(const auto& [id,b]:session->vehicle().world().bodies()){(void)id;check(finite(b.pose().center),"finite map bodies");}
    maps::Definition simple;simple.goals={{0, demo->vehicle().body().pose().center,3,3,100,0.025}};
    maps::Mission m(simple);
    for(int i=0;i<3;++i)m.tick(demo->vehicle(),1.0/120);
    check(m.result()==maps::Result::success&&m.completed()==1,"dwell success");
    simple.goals[0].center={100,0,100};simple.time_limit=0.015;
    maps::Mission timeout(simple);timeout.tick(demo->vehicle(),1.0/120);timeout.tick(demo->vehicle(),1.0/120);
    check(timeout.result()==maps::Result::timeout,"mission timeout");
    std::cout<<"map and mission checks passed\n";
}
