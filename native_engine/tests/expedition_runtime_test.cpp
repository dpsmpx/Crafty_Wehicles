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
// Rules are exercised on each official checkpoint with a real vehicle and
// real winch constraints, but independent placements are intentional test
// fixtures. Only drive_route below measures continuous driving.
void goal_rules(const Case& c,const Definition& map,const cv::frame::Design& design){
    if(map.goals.empty())return;
    Mission mission(map);
    constexpr double dt=1.0/120;
    for(std::size_t index=0;index<map.goals.size();++index){
        const auto& g=map.goals[index];
        auto vehicle=Vehicle::create_hybrid(design,g.body?g.center+Vec3{0,0.5,5}:g.center);
        require(vehicle.has_value(),c,"checkpoint vehicle fixture");
        if(g.body){
            const auto object=std::find_if(map.objects.begin(),map.objects.end(),[&](const auto& o){return o.prop.id==g.body;});
            require(object!=map.objects.end(),c,"cargo checkpoint body");
            auto prop=object->prop;prop.center=g.center;
            require(vehicle->add_prop(prop),c,"cargo fixture");
            const auto winch=vehicle->first_winch();
            require(winch.has_value(),c,"cargo fixture winch");
            if(g.condition==CargoCondition::attached){
                mission.tick(*vehicle,dt);
                require(mission.completed()==index&&mission.hold()==0,c,"unattached cargo cannot progress");
            }
            if(g.condition!=CargoCondition::any){
                require(vehicle->winch_attach(*winch,g.body)&&vehicle->cargo_attached(g.body)&&!vehicle->cargo_free(g.body),c,"physical cargo attachment");
                if(g.condition==CargoCondition::released){
                    mission.tick(*vehicle,dt);
                    require(mission.completed()==index&&mission.hold()==0,c,"attached cargo cannot be delivered");
                    require(vehicle->winch_release(*winch)&&vehicle->cargo_free(g.body),c,"physical cargo release");
                }
            }
        }
        const auto status=mission.goal_status(*vehicle);
        require(status&&status->inside&&status->condition&&status->speed<=g.max_speed,c,"checkpoint eligibility");
        mission.tick(*vehicle,dt,false);
        require(mission.completed()==index&&mission.hold()==0,c,"progress guard");
        const auto needed=std::max(1u,static_cast<unsigned>(std::ceil(g.dwell*120-1e-9)));
        for(unsigned tick=1;tick<needed;++tick){
            mission.tick(*vehicle,dt);
            require(mission.completed()==index,c,"no early dwell completion");
        }
        mission.tick(*vehicle,dt);
        require(mission.completed()==index+1,c,"ordered checkpoint completion");
    }
    require(mission.result()==Result::success&&mission.medal()==Medal::gold&&mission.career_record().has_value(),c,"checkpoint rule completion");
    const auto receipt=mission.career_record();
    auto last=Vehicle::create_hybrid(design,map.spawn);
    require(last.has_value()&&mission.tick(*last,dt)==Result::success&&mission.career_record()==receipt,c,"terminal result frozen");
    std::cout<<"EXPEDITION_RULES map="<<c.key<<" goals="<<mission.total()<<" seconds="<<mission.elapsed()<<'\n';
}
void target_rules(const Case& c,const Definition& map){
    if(map.targets.empty())return;
    cv::play::Training training(map);
    constexpr double dt=1.0/120;
    unsigned score=0;
    for(const auto& target:map.targets){
        const PulseTrace hit{{},{},target.body,true,target.health/2,0.12};
        const PulseTrace miss{{},{},target.body,false,target.health,0.12};
        training.tick(dt,true,{miss,hit});
        require(training.targets().at(target.body).health==target.health/2&&training.score()==score,c,"partial target damage");
        training.tick(dt,true,{hit,hit});
        score+=target.points;
        require(training.targets().at(target.body).health==0&&training.score()==score,c,"score once per target");
    }
    require(training.result()==cv::play::TrainingResult::complete&&training.completed()==map.targets.size()&&
        score==1000&&training.hits()==2*map.targets.size()&&training.attempts()==4*map.targets.size()&&training.career_record(),c,"all target scoring rules");
    const auto record=training.career_record();
    training.tick(dt,true,{});
    require(training.career_record()==record,c,"terminal training receipt frozen");
}
void drive_route(const Case& c,const Definition& map){
    const bool river=std::string_view(c.key)=="river_valley";
    const bool forest=std::string_view(c.key)=="forest_patrol";
    if(!river&&!forest)return;
    const auto design=cv::engineering::preset("offroad");
    require(design.has_value(),c,"continuous drive preset");
    auto session=Session::from_map(map,*design);
    require(session.has_value(),c,"continuous drive admission");
    const double finish=river?40:88;
    bool wet=false;
    unsigned ticks=0;
    // Real driver input only: no repositioning, injected mission progress
    // or synthetic hit events. Forest checks the route component, not combat.
    for(unsigned frame=0;frame<5400;++frame){
        const auto p=session->vehicle().body().pose().center;
        const double velocity=session->vehicle().body().velocity().z;
        const bool brake=p.z>=finish-2;
        const double throttle=brake?0:std::clamp((finish+0.5-p.z)*0.45-velocity*0.25,0.0,0.65);
        const auto next=session->advance(std::chrono::nanoseconds(33333334),{throttle,0,brake});
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cab_operational(),c,"continuous drive physics");
        ticks+=next->ticks;
        const auto at=session->vehicle().body().pose().center;
        require(finite(at)&&std::abs(at.x)<10,c,"continuous route corridor");
        wet=wet||session->ground().water_at(at).has_value();
        if(river&&at.z>=finish-2&&std::abs(session->vehicle().body().velocity().z)<0.5)break;
        if(forest&&session->mission()->result()==Result::success)break;
    }
    if(river)require(wet&&session->vehicle().body().pose().center.z>=finish-2,c,"continuous ford traversal");
    if(forest)require(session->mission()->result()==Result::success&&session->mission()->completed()==map.goals.size()&&
        session->combined()&&session->combined()->result()==Result::running&&!session->combined()->career_record(),c,"continuous patrol route without fake combat credit");
    std::cout<<"EXPEDITION_DRIVE map="<<c.key<<" ticks="<<ticks<<" z="<<session->vehicle().body().pose().center.z<<'\n';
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
    goal_rules(c,*map,*design);
    target_rules(c,*map);
    drive_route(c,*map);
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
