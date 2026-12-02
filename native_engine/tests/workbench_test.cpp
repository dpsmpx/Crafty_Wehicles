#include "workbench.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace e=cv::editor;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto w=e::Workbench::create();check(bool(w),"workbench");
    const auto initial=w->design();
    auto f=w->advance(16666667ns,{});check(f&&f->ticks==2,"play ticks");
    check(w->command("edit")=="OK EDIT"&&w->editing(),"enter editor");
    const auto pose=w->vehicle().body().pose().center;
    f=w->advance(1s,{1,1,false});check(f&&f->ticks==0&&norm(w->vehicle().body().pose().center-pose)<1e-10,"simulation paused");
    auto ray=e::screen_ray(w->camera(),0.5,0.5,2);
    check(ray&&norm(cross(ray->direction,w->camera().target-ray->origin))<1e-7,"center ray");
    check(!e::screen_ray(w->camera(),-0.1,0.5,2),"invalid ray");
    check(w->command("clear")=="OK"&&w->design().blocks.parts.empty(),"clear");
    check(w->command("play")!="OK PLAY"&&w->editing(),"invalid play preserves editor");
    check(w->command("part","block")=="Place block","tool");
    check(w->tap(0.5,0.5,2)=="OK"&&w->design().blocks.parts.size()==1,"grid placement");
    check(w->command("undo")=="OK"&&w->design().blocks.parts.empty(),"undo placement");
    check(w->command("undo")=="OK"&&w->design()==initial,"restore demo");
    const auto bytes=w->save();check(bool(bytes),"save");
    check(!w->load("invalid")&&w->design()==initial,"invalid import");
    check(w->command("clear")=="OK"&&w->load(*bytes)&&w->design()==initial,"load");
    check(w->command("play")=="OK PLAY"&&!w->editing()&&w->vehicle().world().body_count()==5,"fresh test drive");
    check(w->command("clear")=="Open EDIT first","cannot edit running session");
    for(const auto name:{"sprint","slalom","endurance"}){
        auto map=cv::engineering::race_trial(name);
        check(map&&cv::maps::valid(*map)&&map->goals.size()>=3,"valid time trial");
        const auto key=cv::engineering::career_map_id(*map);
        check(key.starts_with(std::string("race_")+name+"_"),"official race identity");
        auto bytes=cv::maps::encode(*map);cv::maps::Definition decoded;
        check(bytes&&cv::maps::decode(*bytes,decoded)&&cv::engineering::career_map_id(decoded)==key,"roundtrip map identity");
        auto modified=*map;modified.time_limit+=1;
        check(cv::engineering::career_map_id(modified).starts_with("custom_")&&cv::engineering::career_map_id(modified)!=key,"changed race not official");
        auto run=cv::play::Session::from_map(*map,initial);
        check(bool(run)&&run->mission()&&run->mission()->total()==map->goals.size(),"time trial admission");
        for(int i=0;i<60;++i)check(bool(run->advance(8333334ns,{})),"time trial physics");
        check(run->mission()->completed()==0,"no stationary gate credit");
    }
    check(!cv::engineering::race_trial("unknown"),"unknown race rejected");
    check(w->command("edit")=="OK EDIT","editor for race");
    check(w->command("map_race_trial","sprint")=="Time trial selected; choose PLAY","race selection");
    check(w->command("play")=="OK PLAY","race play");
    check(w->command("mission_record")=="No completed objective to record","no premature record");
    std::cout<<"workbench checks passed\n";
}
