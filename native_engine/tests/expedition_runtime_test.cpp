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
    bool wet=false,stopped=false;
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
        if(river&&at.z>=finish-2&&norm(session->vehicle().body().velocity())<0.5){stopped=true;break;}
        if(forest&&session->mission()->result()==Result::success)break;
    }
    if(river)require(wet&&stopped&&session->vehicle().body().pose().center.z>=finish-2,c,"continuous ford traversal and stop");
    if(forest)require(session->mission()->result()==Result::success&&session->mission()->completed()==map.goals.size()&&
        session->combined()&&session->combined()->result()==Result::running&&!session->combined()->career_record(),c,"continuous patrol route without fake combat credit");
    std::cout<<"EXPEDITION_DRIVE map="<<c.key<<" ticks="<<ticks<<" z="<<session->vehicle().body().pose().center.z<<'\n';
}
// Test-only closed-loop driver; does not change player assistance or AI.
// Forward direction is +Z, positive yaw turns toward +X.
struct RouteDriver {
    double integral=0;
    bool cooling=false,stopping=false;
    unsigned cooling_frames=0;
    DriverInput input(const Vehicle& vehicle,Vec3 target,double desired_speed,bool stop=false){
        const auto& body=vehicle.body();
        const auto delta=target-body.pose().center;
        const auto forward=rotate(body.pose().rotation,{0,0,1});
        const double error=std::atan2(forward.z*delta.x-forward.x*delta.z,
                                      forward.x*delta.x+forward.z*delta.z);
        const double speed=dot(body.velocity(),forward);
        const double steering=std::clamp(error*1.35,-0.8,0.8);
        const double cap=desired_speed*std::clamp(1.0-std::abs(error)*0.45,0.35,1.0);
        stopping=stopping||stop;
        if(stopping){integral=0;return {0,0,true};}
        // Respect existing thermal shutdown: brake on a hot motor and
        // resume after cooling, rather than holding throttle against derating.
        const auto heat=vehicle.thermal().maximum();
        if(heat>=0.95)cooling=true;
        if(heat<=0.55)cooling=false;
        if(cooling){++cooling_frames;integral=0;return {0,0,true};}
        if(speed>cap+0.8){integral=0;return {0,steering,true};}
        // Integrate persistent speed error for climbing/towing, with a
        // bounded accumulator and full legal throttle instead of a 65% cap.
        const double e=cap-speed;
        integral=std::clamp(integral+e/30.0,-0.5,2.0);
        const double throttle=std::clamp(0.18+0.40*e+0.30*integral,0.0,1.0);
        return {throttle,steering,false};
    }
};
void route_diagnostics(const Case& c,const Session& session,const RouteDriver& driver,unsigned ticks,DriverInput input){
    const auto& vehicle=session.vehicle();
    const auto& p=vehicle.body().pose().center;
    const auto& velocity=vehicle.body().velocity();
    const auto forward=rotate(vehicle.body().pose().rotation,{0,0,1});
    const auto up=rotate(vehicle.body().pose().rotation,{0,1,0});
    unsigned grounded=0,sides=0;
    double load=0,side_load=0;
    for(const auto& w:vehicle.wheels()){
        if(w.contact){++grounded;load+=w.load;}
        if(w.side_contact){++sides;side_load+=w.side_load;}
    }
    const auto terrain=session.ground().sample(p);
    std::cout<<"EXPEDITION_DIAG map="<<c.key<<" ticks="<<ticks<<" x="<<p.x<<" y="<<p.y<<" z="<<p.z
             <<" vx="<<velocity.x<<" vy="<<velocity.y<<" vz="<<velocity.z<<" fx="<<forward.x<<" fz="<<forward.z<<" up_y="<<up.y<<" forward_y="<<forward.y
             <<" throttle="<<input.throttle<<" steer="<<input.steer<<" brake="<<input.brake
             <<" heat="<<vehicle.thermal().maximum()<<" cooling_frames="<<driver.cooling_frames
             <<" grounded="<<grounded<<" wheel_load="<<load<<" side_contacts="<<sides<<" side_load="<<side_load
             <<" surface="<<static_cast<unsigned>(terrain.surface)
             <<" grade_y="<<terrain.normal.y<<" motor_force="<<(session.report()?session.report()->motor_force:0)
             <<" checkpoints="<<session.mission()->completed()<<std::endl;
}
void route_sections(const Case& c,const Definition& map,const cv::frame::Design& design){
    const std::string_view key=c.key;
    const bool alpine=key=="alpine_ascent",desert=key=="desert_circuit",
        quarry=key=="quarry_terraces",bridge=key=="crossing_trial";
    if(!alpine&&!desert&&!quarry&&!bridge)return;
    auto session=Session::from_map(map,design);
    require(session.has_value(),c,"route section admission");
    const auto start=session->vehicle().body().pose().center;
    double peak_y=start.y;
    unsigned ticks=0,deck_frames=0,central_deck_frames=0;
    bool complete=false;
    RouteDriver driver;
    // A genuine bridge crossing, the entire gentle quarry ascent, and the
    // opening sections of alpine/desert missions. Keep longer multi-turn
    // routes for a separate controller/physical acceptance pass.
    for(unsigned frame=0;frame<5400;++frame){
        const auto& vehicle=session->vehicle();
        const auto p=vehicle.body().pose().center;
        const double lookahead=p.z+(alpine?8.0:12.0);
        const Vec3 target{alpine?cv::engineering::alpine_lane_x(lookahead):start.x,0,lookahead};
        const double finish=alpine?56.0:quarry?64.0:desert?44.0:36.0;
        const bool stop=p.z>=finish-2;
        const auto input=driver.input(vehicle,target,bridge?3.0:alpine?4.0:5.0,stop);
        auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cab_operational(),c,"route section physics");
        ticks+=next->ticks;
        const auto at=session->vehicle().body().pose().center;
        require(finite(at)&&finite(session->vehicle().body().velocity()),c,"route section finite state");
        peak_y=std::max(peak_y,at.y);
        if(frame%300==0||frame==5399)route_diagnostics(c,*session,driver,ticks,input);
        if(bridge){
            const auto& deck=map.bridges.front();
            bool on_deck=false,on_center=false;
            for(const auto& wheel:session->vehicle().wheels())
                if(wheel.contact&&wheel.support_body>=deck.first_id&&wheel.support_body<deck.first_id+deck.segments){
                    on_deck=true;
                    const auto segment=wheel.support_body-deck.first_id;
                    if(segment>=deck.segments/4&&segment<deck.segments*3/4)on_center=true;
                }
            if(on_deck)++deck_frames;
            if(on_center)++central_deck_frames;
            if(frame%300==0||frame==5399){
                for(unsigned segment:{0u,deck.segments/2,deck.segments-1}){
                    const auto* body=session->vehicle().world().body(deck.first_id+segment);
                    require(body&&finite_pose(body->pose()),c,"finite bridge section");
                    const auto center=body->pose().center;
                    const auto axis=rotate(body->pose().rotation,{0,0,1});
                    std::cout<<"EXPEDITION_DECK map="<<c.key<<" ticks="<<ticks<<" segment="<<segment
                        <<" y="<<center.y<<" z="<<center.z<<" pitch_y="<<axis.y<<std::endl;
                }
            }
            if(std::abs(at.x-start.x)>=5)route_diagnostics(c,*session,driver,ticks,input);
            require(std::abs(at.x-start.x)<5,c,"bridge approach alignment");
            const auto& world=session->vehicle().world();
            require(std::none_of(world.pins().begin(),world.pins().end(),[](const auto& pin){return pin.broken;})&&
                std::none_of(world.ropes().begin(),world.ropes().end(),[](const auto& rope){return rope.broken;}),
                c,"bridge constraints intact during normal passage");
        }else if(alpine)require(std::abs(at.x-cv::engineering::alpine_lane_x(at.z))<18,c,"alpine road corridor");
        else require(std::abs(at.x-start.x)<10,c,"straight road corridor");
        if(at.z>=finish-2&&norm(session->vehicle().body().velocity())<0.5){complete=true;break;}
    }
    std::cout<<"EXPEDITION_SECTION map="<<c.key<<" ticks="<<ticks<<" z="<<session->vehicle().body().pose().center.z
             <<" peak_rise="<<peak_y-start.y<<" deck_frames="<<deck_frames<<" central_deck_frames="<<central_deck_frames
             <<" checkpoints="<<session->mission()->completed()<<std::endl;
    require(complete,c,"route section reached and stopped");
    if(alpine)require(session->mission()->completed()>=5&&peak_y-start.y>10,c,"alpine climb and five checkpoints");
    if(desert)require(session->mission()->completed()>=2,c,"desert opening checkpoints");
    if(quarry)require(peak_y-start.y>10,c,"quarry terrace ascent");
    if(bridge)require(deck_frames>0&&central_deck_frames>0&&session->mission()->completed()>=2,c,"physical bridge center support and crossing");
}
// Staged straight bridge crossing from the opposite bank, in reverse
// gear. The full official-spawn forward mission remains unchanged.
void reverse_bridge(const Case& c,const Definition& map,const cv::frame::Design& design){
    if(std::string_view(c.key)!="crossing_trial")return;
    auto staged=map;staged.spawn={-40,1,24};
    auto session=Session::from_map(staged,design);
    require(bool(session),c,"reverse bridge admission");
    const auto& deck=staged.bridges.front();
    unsigned frames=0,deck_frames=0,central_frames=0;
    bool complete=false;
    for(;frames<5400;++frames){
        const auto& v=session->vehicle();const auto p=v.body().pose().center;
        const double speed=-v.body().velocity().z;
        const bool stop=p.z<=-24;
        const double demand=std::clamp((3.0-speed)*0.35+0.15,0.0,1.0);
        const DriverInput input{stop?0:-demand,0,stop||speed>3.5};
        auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cab_operational(),c,"reverse bridge fixed simulation");
        const auto& current=session->vehicle();const auto at=current.body().pose().center;
        require(finite(at)&&finite(current.body().velocity())&&std::abs(at.x+40)<5,c,"reverse bridge corridor");
        require(rotate(current.body().pose().rotation,{0,1,0}).y>0.5,c,"reverse bridge upright");
        bool support=false,central=false;
        for(const auto& w:current.wheels())if(w.contact&&w.support_body>=deck.first_id&&w.support_body<deck.first_id+deck.segments){
            support=true;const auto segment=w.support_body-deck.first_id;
            central=central||(segment>=deck.segments/4&&segment<deck.segments*3/4);
        }
        if(support)++deck_frames;
        if(central)++central_frames;
        const auto& world=current.world();
        require(std::none_of(world.pins().begin(),world.pins().end(),[](const auto& pin){return pin.broken;})&&
            std::none_of(world.ropes().begin(),world.ropes().end(),[](const auto& rope){return rope.broken;}),c,"reverse bridge intact constraints");
        if(at.z<=-24&&norm(current.body().velocity())<0.5){complete=true;break;}
    }
    std::cout<<"EXPEDITION_REVERSE_BRIDGE frames="<<frames<<" z="<<session->vehicle().body().pose().center.z
             <<" deck_frames="<<deck_frames<<" central_frames="<<central_frames<<std::endl;
    require(complete&&deck_frames>0&&central_frames>0,c,"reverse bridge actual deck traversal and stop");
}
void freight_leg(const Case& c,const Definition& map,const cv::frame::Design& design){
    if(std::string_view(c.key)!="quarry_haul")return;
    // Pickup staging fixture on the real terrain: start ahead of the actual
    // crate so the rear winch can attach. This is not the original-spawn run.
    auto staged=map;
    const auto& pickup=map.goals.front();
    staged.spawn={pickup.center.x,pickup.center.y+0.5,pickup.center.z+5};
    auto session=Session::from_map(staged,design);
    require(session.has_value(),c,"freight staging admission");
    require(session->winch_command("winch_attach")=="Cargo attached",c,"real pickup command");
    unsigned ticks=0;
    RouteDriver driver;
    // Let the attached cargo settle and fulfill the pickup dwell before towing.
    for(unsigned frame=0;frame<15;++frame){
        const auto next=session->advance(std::chrono::nanoseconds(33333334),{0,0,true});
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cargo_attached(pickup.body),c,"pickup dwell physics");
        ticks+=next->ticks;
    }
    require(session->mission()->completed()==1,c,"pickup dwell completed before transport");
    const double finish=pickup.center.z+25;
    bool complete=false;
    double farthest=pickup.center.z;
    for(unsigned frame=0;frame<3600;++frame){
        const auto& v=session->vehicle();
        const auto* cargo=v.world().body(pickup.body);
        require(cargo&&v.cargo_attached(pickup.body)&&v.cab_operational(),c,"cargo retained while towing");
        const auto p=v.body().pose().center;
        const auto input=driver.input(v,{staged.spawn.x,0,finish+8},2.5,p.z>=finish-1);
        const auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0,c,"tow physics");
        ticks+=next->ticks;
        cargo=session->vehicle().world().body(pickup.body);
        require(cargo&&finite(cargo->pose().center)&&finite(cargo->velocity()),c,"finite cargo");
        farthest=std::max(farthest,cargo->pose().center.z);
        if(frame%300==0||frame==3599)route_diagnostics(c,*session,driver,ticks,input);
        if(session->vehicle().body().pose().center.z>=finish-1&&
            norm(session->vehicle().body().velocity())<0.5&&norm(cargo->velocity())<0.5){
            complete=true;break;
        }
    }
    std::cout<<"EXPEDITION_TOW map="<<c.key<<" ticks="<<ticks<<" cargo_distance="<<farthest-pickup.center.z
             <<" checkpoints="<<session->mission()->completed()<<std::endl;
    require(complete&&farthest-pickup.center.z>12&&session->mission()->completed()==1,c,"physical tow and no premature delivery");
    require(session->winch_command("winch_release")=="Cargo released"&&session->vehicle().cargo_free(pickup.body),c,"physical dropoff command");
    require(!session->mission()->career_record(),c,"partial transport not credited");
}
// Full objectives are separate CTest cases so a failed longer run never
// hides the verified section baselines. All start at the official spawn.
void full_route(const Case& c,const Definition& map,const cv::frame::Design& design){
    const std::string_view key=c.key;
    const bool alpine=key=="alpine_ascent",desert=key=="desert_circuit",crossing=key=="crossing_trial";
    require(alpine||desert||crossing,c,"full route type");
    auto session=Session::from_map(map,design);
    require(session.has_value(),c,"full route admission");
    RouteDriver driver;
    unsigned ticks=0,deck_frames=0,central_frames=0;
    bool ford=false;
    const auto budget=static_cast<unsigned>(map.time_limit*30);
    std::size_t previous=0;
    for(unsigned frame=0;frame<budget&&session->mission()->result()==Result::running;++frame){
        const auto& v=session->vehicle();
        const auto p=v.body().pose().center;
        const auto* goal=session->mission()->active_goal();
        require(goal&&goal->body==0,c,"ordered full route objective");
        const auto index=session->mission()->completed();
        const bool last=index+1==map.goals.size();
        const double distance=std::hypot(p.x-goal->center.x,p.z-goal->center.z);
        Vec3 target=goal->center;
        bool stop=false;
        double speed=desert?5.0:crossing?3.0:4.0;
        if(alpine){
            const double lookahead=p.z+8;
            target={cv::engineering::alpine_lane_x(lookahead),0,lookahead};
            stop=last&&p.z>=goal->center.z-2&&distance<goal->radius-0.5;
        }else if(crossing&&last){
            // Brake inside the final dwell circle, not at a fixed world Z.
            stop=distance<goal->radius-2;
            speed=std::min(speed,std::max(1.0,distance*0.4));
        }
        // On the first straight bridge leg keep the original centerline
        // controller, including across the dynamic deck, until turning east.
        if(crossing&&index<=2)target={-40,0,p.z+12};
        const auto input=driver.input(v,target,speed,stop);
        auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cab_operational(),c,"full route fixed simulation");
        ticks+=next->ticks;
        const auto at=session->vehicle().body().pose().center;
        require(finite(at)&&finite(session->vehicle().body().velocity()),c,"finite full route");
        if(alpine)require(std::abs(at.x-cv::engineering::alpine_lane_x(at.z))<18,c,"full alpine corridor");
        if(desert)require(cv::engineering::desert_course_distance(at.x,at.z)<18,c,"full desert corridor");
        if(crossing){
            const auto& deck=map.bridges.front();
            bool support=false,central=false;
            for(const auto& wheel:session->vehicle().wheels())if(wheel.contact&&
                wheel.support_body>=deck.first_id&&wheel.support_body<deck.first_id+deck.segments){
                support=true;
                const auto n=wheel.support_body-deck.first_id;
                central=central||(n>=deck.segments/4&&n<deck.segments*3/4);
            }
            if(support)++deck_frames;
            if(central)++central_frames;
            if(std::abs(at.x-40)<8&&session->ground().water_at(at))ford=true;
            const auto& world=session->vehicle().world();
            require(std::none_of(world.pins().begin(),world.pins().end(),[](const auto& pin){return pin.broken;})&&
                std::none_of(world.ropes().begin(),world.ropes().end(),[](const auto& rope){return rope.broken;}),c,"full crossing intact constraints");
        }
        const auto completed=session->mission()->completed();
        require(completed>=previous&&completed<=previous+1,c,"sequential physical checkpoint progress");
        if(completed!=previous||frame%600==0||frame+1==budget)route_diagnostics(c,*session,driver,ticks,input);
        previous=completed;
    }
    const auto& mission=*session->mission();
    std::cout<<"EXPEDITION_FULL map="<<c.key<<" ticks="<<ticks<<" checkpoints="<<mission.completed()
        <<" medal="<<mission.medal_name()<<" deck_frames="<<deck_frames<<" central_frames="<<central_frames<<" ford="<<ford<<std::endl;
    require(mission.result()==Result::success&&mission.completed()==map.goals.size()&&
        mission.career_record()&&mission.medal()!=Medal::none,c,"complete physical mission and career receipt");
    if(alpine||crossing)require(norm(session->vehicle().body().velocity())<=map.goals.back().max_speed,c,"finish speed");
    if(crossing)require(deck_frames>0&&central_frames>0&&ford,c,"bridge and ford both traversed");
    const auto receipt=mission.career_record();
    auto next=session->advance(std::chrono::nanoseconds(33333334),{0,0,true});
    require(next&&next->ticks==4&&session->mission()->career_record()==receipt,c,"full route terminal receipt frozen");
}
// Real shots on the original forest geometry, with independent firing
// positions, not a claim of continuous patrol or full-range completion.
// A front low-mounted pulse is a legitimate player-built blueprint.
void forest_live_fire(const Case& c,const Definition& map){
    auto design=cv::engineering::preset("offroad");
    require(design.has_value(),c,"live fire blueprint");
    require(cv::domain::add_part(design->blocks,"pulse",{0,0,2},0)==cv::domain::Fault::none,c,"low pulse mounting");
    unsigned destroyed=0,shots=0;
    for(const auto& target:map.targets){
        const auto object=std::find_if(map.objects.begin(),map.objects.end(),[&](const auto& o){return o.prop.id==target.body;});
        require(object!=map.objects.end(),c,"live target geometry");
        auto staged=map;
        const auto center=object->prop.center;
        auto ground=cv::maps::ground(staged);
        require(ground.has_value(),c,"live fire terrain");
        staged.spawn={center.x,ground->sample({center.x,0,center.z-8}).height+1,center.z-8};
        auto session=Session::from_map(staged,*design);
        require(session&&session->training(),c,"live fire staging admission");
        for(unsigned frame=0;frame<30;++frame){
            auto next=session->advance(std::chrono::nanoseconds(33333334),{0,0,true});
            require(next&&next->ticks==4,c,"settle firing position");
        }
        require(session->weapon_command("weapon_select","1")=="Pulse group 1",c,"live fire group");
        for(unsigned tick=0;tick<3600&&session->training()->targets().at(target.body).health>0;++tick){
            const auto previews=session->vehicle().ready_pulse_previews(session->ground());
            const bool clear=std::any_of(previews.begin(),previews.end(),[&](const auto& p){
                return p.first==1&&p.second.blocked&&p.second.target==target.body;
            });
            if(clear)require(session->weapon_command("weapon_selected","")=="Pulse requested",c,"real pulse request");
            else if(tick%120==0)session->weapon_command("weapon_reload_selected","");
            auto next=session->advance(std::chrono::nanoseconds(8333334),{0,0,true});
            require(next&&next->ticks==1&&next->dropped==0&&session->vehicle().cab_operational(),c,"live shot simulation");
        }
        const auto& training=*session->training();
        std::cout<<"EXPEDITION_LIVE_FIRE target="<<target.body<<" hits="<<training.hits()
            <<" attempts="<<training.attempts()<<" health="<<training.targets().at(target.body).health
            <<" score="<<training.score()<<std::endl;
        require(training.targets().at(target.body).health==0&&training.completed()==1&&training.score()==target.points&&
            training.hits()>0&&training.attempts()>=training.hits()&&!training.career_record(),c,"real shot target and no premature completion");
        ++destroyed;shots+=static_cast<unsigned>(training.attempts());
    }
    require(destroyed==map.targets.size()&&destroyed==8,c,"eight real firing fixtures");
    std::cout<<"EXPEDITION_LIVE_FIRE_TOTAL targets="<<destroyed<<" shots="<<shots<<std::endl;
}
// Full delivery from actual official spawn, using real commands only.
void full_freight(const Case& c,const Definition& map,const cv::frame::Design& design){
    const bool river=std::string_view(c.key)=="river_valley_freight";
    auto session=Session::from_map(map,design);
    require(session&&session->mission()&&session->mission()->freight(),c,"full freight admission");
    const auto id=map.goals.front().body;
    const auto lane=map.spawn.x;
    require(session->winch_command("winch_attach")=="Cargo attached",c,"official pickup");
    RouteDriver driver,parking;
    unsigned ticks=0,wet_frames=0;
    bool released=false;
    std::size_t previous=0;
    const auto budget=static_cast<unsigned>(map.time_limit*30);
    for(unsigned frame=0;frame<budget&&session->mission()->result()==Result::running;++frame){
        const auto& v=session->vehicle();
        const auto* cargo=v.world().body(id);
        const auto* goal=session->mission()->active_goal();
        require(cargo&&goal&&v.cab_operational(),c,"freight bodies");
        const auto cp=cargo->pose().center,p=v.body().pose().center;
        const auto index=session->mission()->completed();
        if(!released)require(v.cargo_attached(id),c,"cargo retained until delivery");
        DriverInput input{0,0,true};
        if(index==0){
            // Wait for real pickup dwell.
        }else if(!goal->body){
            require(released&&v.cargo_free(id),c,"park only after unload");
            const auto distance=std::hypot(p.x-goal->center.x,p.z-goal->center.z);
            input=parking.input(v,goal->center,std::clamp(distance*0.4,0.7,2.5),distance<goal->radius-2);
        }else{
            const bool destination=goal->condition==CargoCondition::released||(!river&&index==1);
            const double remaining=goal->center.z-cp.z;
            const double distance=std::hypot(cp.x-goal->center.x,remaining);
            const bool stop=destination&&remaining<=1.5&&distance<goal->radius-1;
            if(!released)input=driver.input(v,{lane,0,p.z+12},destination?std::clamp(remaining*0.25,1.0,3.2):3.2,stop);
            if(goal->condition==CargoCondition::released&&stop&&!released&&
                norm(cargo->velocity())<0.4&&norm(v.body().velocity())<0.4){
                require(session->winch_command("winch_release")=="Cargo released",c,"real unload");
                released=true;input={0,0,true};
            }
        }
        auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0,c,"freight fixed simulation");
        ticks+=next->ticks;
        cargo=session->vehicle().world().body(id);
        require(cargo&&finite(cargo->pose().center)&&finite(cargo->velocity()),c,"finite cargo");
        if(!released){
            require(std::abs(cargo->pose().center.x-lane)<10&&std::abs(session->vehicle().body().pose().center.x-lane)<10,c,"haul corridor");
            if(session->ground().water_at(cargo->pose().center))++wet_frames;
        }else require(session->vehicle().cargo_free(id),c,"cargo stays released");
        const auto completed=session->mission()->completed();
        require(completed>=previous&&completed<=previous+1,c,"ordered freight progress");
        if(completed!=previous||frame%600==0||frame+1==budget){
            route_diagnostics(c,*session,driver,ticks,input);
            std::cout<<"EXPEDITION_CARGO map="<<c.key<<" ticks="<<ticks<<" x="<<cargo->pose().center.x<<" z="<<cargo->pose().center.z<<" speed="<<norm(cargo->velocity())<<" released="<<released<<std::endl;
        }
        previous=completed;
    }
    const auto& mission=*session->mission();
    std::cout<<"EXPEDITION_FULL_FREIGHT map="<<c.key<<" ticks="<<ticks<<" checkpoints="<<mission.completed()<<" released="<<released<<" wet_frames="<<wet_frames<<" medal="<<mission.medal_name()<<std::endl;
    require(mission.result()==Result::success&&mission.completed()==map.goals.size()&&released&&session->vehicle().cargo_free(id)&&mission.career_record()&&mission.medal()!=Medal::none,c,"complete physical delivery");
    if(river)require(wet_frames>0,c,"cargo crossed water");
    const auto receipt=mission.career_record();
    auto next=session->advance(std::chrono::nanoseconds(33333334),{0,0,true});
    require(next&&next->ticks==4&&session->mission()->career_record()==receipt,c,"freight receipt frozen");
}
// Official player-selectable patrol blueprint, original spawn, one session.
void full_patrol(const Case& c,const Definition& map){
    const auto design=cv::engineering::preset("patrol_rover");
    require(design.has_value(),c,"patrol template");
    auto session=Session::from_map(map,*design);
    require(session&&session->combined()&&session->training(),c,"patrol session admission");
    const auto states=session->vehicle().weapon_states();
    require(states.size()==2&&states[0].group==1&&states[1].group==2&&
        states[0].available&&states[1].available,c,"independent lateral groups");
    const auto budget=static_cast<unsigned>(map.time_limit*30);
    unsigned ticks=0;
    RouteDriver driver;
    std::size_t row=0;
    const auto rows=map.targets.size()/2;
    require(rows==4&&map.goals.size()==5,c,"patrol row layout");
    // Use real guide geometry to compute the longitudinal error at the
    // target plane even when the pulse is cooling or out of charges.
    // The test driver moves the vehicle; it never changes weapon angles
    // or inserts target damage.
    for(unsigned frame=0;frame<budget&&session->combined()->result()==Result::running;++frame){
        const auto& v=session->vehicle();
        const auto p=v.body().pose().center;
        DriverInput input{0,0,true};
        if(row<rows){
            const auto& left=map.targets[row*2];const auto& right=map.targets[row*2+1];
            const auto& targets=session->training()->targets();
            if(targets.at(left.body).health==0&&targets.at(right.body).health==0){
                ++row;driver=RouteDriver{};continue;
            }
            const auto& active=targets.at(left.body).health>0?left:right;
            const unsigned group=active.body==left.body?1:2;
            const auto object=std::find_if(map.objects.begin(),map.objects.end(),[&](const auto& o){return o.prop.id==active.body;});
            require(object!=map.objects.end(),c,"patrol target geometry");
            const auto guides=v.pulse_guides(group);
            require(guides.size()==1,c,"patrol module intact");
            const auto direction=(guides.front().second-guides.front().first)/1.4;
            require(std::abs(direction.x)>0.75,c,"lateral module alignment");
            const auto origin=guides.front().first-direction*0.6;
            const auto center=object->prop.center;
            const double along=(center.x-origin.x)/direction.x;
            const double error=center.z-(origin.z+direction.z*along);
            const auto previews=v.ready_pulse_previews(session->ground());
            const bool clear=std::any_of(previews.begin(),previews.end(),[&](const auto& hit){
                return hit.first==group&&hit.second.blocked&&hit.second.target==active.body;
            });
            const auto speed=norm(v.body().velocity());
            if(clear&&speed<0.25){
                require(session->weapon_command("weapon_group",std::to_string(group))=="Pulse requested",c,"patrol real shot request");
            }else if(std::abs(error)<0.12||clear){
                // Stop within the actual ray window and wait for cooldown.
            }else if(error<0){
                input={-std::clamp((-error)*0.12,0.07,0.20),0,speed>0.7};
                driver.integral=0;
            }else{
                const auto cap=std::clamp(error*0.45,0.15,4.0);
                input=driver.input(v,{0,0,p.z+12},cap);
                if(error<1.5){
                    // Near a narrow firing window use a low-gain approach
                    // without an accumulated high-speed integral.
                    driver.integral=0;
                    input.throttle=std::clamp(error*0.16,0.05,0.23);
                    input.brake=speed>std::max(0.25,error*0.4);
                    if(input.brake)input.throttle=0;
                }
            }
            if(frame%30==0)for(const auto& w:v.weapon_states())if(w.available&&w.loaded==0&&w.reserve>0)
                session->weapon_command("weapon_reload",std::to_string(w.part));
            if(frame%300==0)std::cout<<"EXPEDITION_AIM ticks="<<ticks<<" group="<<group<<" target="<<active.body
                <<" error="<<error<<" clear="<<clear<<" ray_y="<<origin.y+direction.y*along<<" target_y="<<center.y<<std::endl;
        }else input=driver.input(v,{0,0,p.z+12},4.0,p.z>=map.goals.back().center.z-2);
        auto next=session->advance(std::chrono::nanoseconds(33333334),input);
        require(next&&next->ticks==4&&next->dropped==0&&session->vehicle().cab_operational(),c,"patrol fixed simulation");
        ticks+=next->ticks;
        const auto at=session->vehicle().body().pose().center;
        require(finite(at)&&finite(session->vehicle().body().velocity())&&std::abs(at.x)<10,c,"patrol corridor");
        if(frame%300==0||frame+1==budget)std::cout<<"EXPEDITION_PATROL ticks="<<ticks<<" row="<<row
            <<" x="<<at.x<<" z="<<at.z<<" hits="<<session->training()->hits()
            <<" attempts="<<session->training()->attempts()<<" targets="<<session->training()->completed()
            <<" goals="<<session->mission()->completed()<<std::endl;
    }
    const auto& combined=*session->combined();const auto& training=*session->training();
    std::cout<<"EXPEDITION_FULL_PATROL ticks="<<ticks<<" targets="<<training.completed()<<" score="<<training.score()
        <<" attempts="<<training.attempts()<<" hits="<<training.hits()<<" goals="<<session->mission()->completed()<<std::endl;
    require(combined.result()==Result::success&&combined.career_record()&&training.completed()==map.targets.size()&&
        training.score()==1000&&session->mission()->completed()==map.goals.size(),c,"full route and actual combat");
    require(norm(session->vehicle().body().velocity())<=map.goals.back().max_speed,c,"patrol finish speed");
    const auto receipt=combined.career_record();
    auto next=session->advance(std::chrono::nanoseconds(33333334),{0,0,true});
    require(next&&next->ticks==4&&session->combined()->career_record()==receipt,c,"patrol receipt frozen");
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
    route_sections(c,*map,*design);
    reverse_bridge(c,*map,*design);
    freight_leg(c,*map,*design);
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
int main(int argc,char** argv){
    std::cout<<std::fixed<<std::setprecision(3);
    if(argc==1){for(const auto& c:cases)run(c);return 0;}
    if(argc==2)for(const auto& c:cases)if(std::string_view(argv[1])==c.key){run(c);return 0;}
    if(argc==3){
        const std::string_view mode=argv[1],key=argv[2];
        for(const auto& c:cases)if(key==c.key){
            const auto map=key=="desert_circuit"?cv::engineering::race_trial(key):cv::engineering::contract(key);
            const auto design=cv::engineering::preset(c.preset);
            require(map&&design,c,"extended case admission");
            if(mode=="full"&&(key=="alpine_ascent"||key=="desert_circuit"||key=="crossing_trial")){
                full_route(c,*map,*design);return 0;
            }
            if(mode=="live_fire"&&key=="forest_range"){forest_live_fire(c,*map);return 0;}
            if(mode=="freight"&&(key=="river_valley_freight"||key=="quarry_haul")){full_freight(c,*map,*design);return 0;}
            if(mode=="patrol"&&key=="forest_patrol"){full_patrol(c,*map);return 0;}
        }
    }
    std::cerr<<"unknown expedition case\n";return 1;
}
