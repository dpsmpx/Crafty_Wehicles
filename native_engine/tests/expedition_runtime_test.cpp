#include "play_session.h"
#include "engineering_presets.h"
#include "replay_archive.h"
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>

namespace {
using namespace cv::physics;
using namespace cv::maps;
using cv::play::Session;
struct Case {const char* key;const char* preset;bool sandbox;bool freight;bool training;bool combined;};
constexpr Case cases[]{
    {"river_valley","offroad",true,false,false,false},
    {"river_valley_freight","tow",false,true,false,false},
    {"alpine_pass","offroad",true,false,false,false},
    {"alpine_ascent","offroad",false,false,false,false},
    {"desert_basin","offroad",true,false,false,false},
    {"desert_circuit","offroad",false,false,false,false},
    {"quarry_terraces","offroad",true,false,false,false},
    {"quarry_haul","tow",false,true,false,false},
    {"crossing_basin","offroad",true,false,false,false},
    {"crossing_trial","offroad",false,false,false,false},
    {"forest_course","offroad",true,false,false,false},
    {"forest_range","pulse_rover",false,false,true,false},
    {"forest_patrol","pulse_rover",false,false,true,true}
};
void require(bool ok,const Case& c,const char* message){
    if(!ok){std::cerr<<c.key<<": "<<message<<'\n';std::exit(1);}
}
bool finite_pose(const Pose& p){
    return finite(p.center)&&std::isfinite(p.rotation.w)&&std::isfinite(p.rotation.x)&&
        std::isfinite(p.rotation.y)&&std::isfinite(p.rotation.z);
}
void step(Session& session,const Case& c,unsigned ticks_per_frame){
    const std::chrono::nanoseconds elapsed(ticks_per_frame==1?8333334:16666667);
    const DriverInput phases[]={{0,0,true},{0.6,0,false},{0.6,0.2,false},{0,0,true}};
    unsigned total=0;
    for(const auto input:phases){
        for(unsigned i=0;i<30/ticks_per_frame;++i){
            const auto frame=session.advance(elapsed,input,true);
            require(frame&&frame->ticks==ticks_per_frame&&frame->dropped==0&&
                frame->world_metrics.count==ticks_per_frame,c,"fixed cadence and diagnostics");
            total+=frame->ticks;
            require(frame->replay_scene&&!frame->replay_scene->instances.empty(),c,"recordable native scene");
            for(const auto& item:frame->replay_scene->instances)
                require(finite(item.shape.center)&&finite(item.shape.half)&&finite(item.color),c,"finite scene");
            for(const auto& [id,body]:session.vehicle().world().bodies()){
                (void)id;
                require(finite_pose(body.pose())&&finite(body.velocity()),c,"finite physics");
            }
        }
    }
    require(total==120&&session.report().has_value(),c,"one simulated second");
}
void run(const Case& c){
    const auto map=std::string_view(c.key)=="desert_circuit"?cv::engineering::race_trial(c.key):cv::engineering::contract(c.key);
    const auto design=cv::engineering::preset(c.preset);
    require(map&&design&&valid(*map),c,"map and vehicle");
    auto a=Session::from_map(*map,*design),b=Session::from_map(*map,*design);
    require(a&&b,c,"native session admission");
    require(a->sandbox_enabled()==c.sandbox&&a->mission()&&a->mission()->freight()==c.freight&&
        a->training().has_value()==c.training&&a->combined().has_value()==c.combined,c,"mode contract");
    const auto ground_bytes=cv::replay::encode_ground(a->ground());
    require(ground_bytes.has_value(),c,"replay ground encode");
    const auto restored=cv::replay::decode_ground(*ground_bytes);
    require(restored&&restored->field&&restored->field->heights().size()==map->terrain.heights.size()&&
        restored->field->materials()==map->terrain.materials&&restored->water==map->water,c,"replay terrain and water");
    // Replay height samples are explicitly binary32, not the map's binary64.
    for(std::size_t i=0;i<map->terrain.heights.size();++i)
        require(restored->field->heights()[i]==static_cast<double>(static_cast<float>(map->terrain.heights[i])),c,"replay height wire precision");
    require(map->plants.empty()? !restored->vegetation:restored->vegetation&&restored->vegetation->plants()==map->plants,c,"replay vegetation");
    const auto begin=std::chrono::steady_clock::now();
    step(*a,c,1);step(*b,c,2);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    const auto& aw=a->vehicle().world();const auto& bw=b->vehicle().world();
    require(aw.bodies().size()==bw.bodies().size(),c,"body topology at equal ticks");
    for(const auto& [id,body]:aw.bodies()){
        const auto* other=bw.body(id);
        require(other&&norm(body.pose().center-other->pose().center)<1e-8&&
            norm(body.velocity()-other->velocity())<1e-8,c,"render cadence independent physics");
    }
    require(a->mission()->result()==b->mission()->result()&&a->mission()->completed()==b->mission()->completed()&&
        std::abs(a->mission()->elapsed()-b->mission()->elapsed())<1e-8,c,"mission cadence");
    std::cout<<"EXPEDITION_RUNTIME map="<<c.key<<" ticks=240 bodies="<<aw.bodies().size()
             <<" goals="<<map->goals.size()<<" targets="<<map->targets.size()
             <<" elapsed_ms="<<ms<<'\n';
}
}
int main(){
    std::cout<<std::fixed<<std::setprecision(3);
    for(const auto& c:cases)run(c);
}
