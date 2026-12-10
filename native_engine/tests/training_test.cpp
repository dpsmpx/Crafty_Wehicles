#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace std::chrono_literals;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto map=cv::engineering::pulse_yard();check(cv::maps::valid(map)&&map.targets.size()==5,"targets");
    auto bytes=cv::maps::encode(map);cv::maps::Definition decoded;
    check(bytes&&bytes->find("\"version\":4")!=std::string::npos&&cv::maps::decode(*bytes,decoded)&&cv::maps::encode(decoded)==bytes,"v4 roundtrip");
    auto bad=map;bad.targets.push_back(bad.targets.front());check(!cv::maps::valid(bad),"duplicate target");
    bad=map;bad.targets[0].body=9999;check(!cv::maps::valid(bad),"missing target");
    bad=map;bad.targets[0].health=0;check(!cv::maps::valid(bad),"invalid health");
    cv::maps::Editor ed;check(ed.replace(map)&&ed.target({12,0,12}),"editor target");
    const auto id=ed.design().targets.back().body;
    check(ed.erase({cv::maps::Element::object,id})&&ed.design().targets.size()==5&&ed.undo()&&ed.design().targets.size()==6,"target cascade and undo");
    cv::maps::Definition one;one.targets={{1000,50,100}};
    cv::play::Training t(one);check(!t.career_record(),"running training not recordable");
    PulseTrace miss{{},{},0,false,25,0.12},hit{{},{},1000,true,25,0.12};
    t.tick(1.0/120,true,{miss,hit});
    check(t.hits()==1&&t.attempts()==2&&t.score()==0&&t.targets().at(1000).health==25,"partial score");
    t.tick(1.0/120,true,{hit,hit});
    check(t.completed()==1&&t.score()==100&&t.hits()==2&&t.result()==cv::play::TrainingResult::complete,"no duplicate points");
    t.tick(1.0/120,true,{hit});check(t.score()==100&&t.attempts()==4,"terminal state");
    check(t.career_record()==std::optional<std::string>("TRAINING\tSUCCESS\t2\t0\t1\t1\t100"),"training career record");
    {
        auto exact=one;exact.time_limit=1.0/120;
        cv::play::Training boundary(exact);
        for(double dt:{0.0,-0.01,0.04,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()})
            boundary.tick(dt,true,{hit});
        check(boundary.elapsed()==0&&boundary.attempts()==0,"invalid training steps inert");
        boundary.tick(1.0/120,true,{hit,hit});
        check(boundary.result()==cv::play::TrainingResult::timeout&&boundary.attempts()==0&&boundary.score()==0,"exact deadline beats simultaneous hit");
        auto accumulation=one;accumulation.time_limit=1;
        cv::play::Training clock(accumulation);
        for(int i=0;i<119;++i)clock.tick(1.0/120,true,{});
        check(clock.result()==cv::play::TrainingResult::running,"clock before deadline");
        clock.tick(1.0/120,true,{hit});
        check(clock.result()==cv::play::TrainingResult::timeout&&clock.attempts()==0,"120 ticks exact deadline");
    }
    one.time_limit=0.01;cv::play::Training timed(one);
    timed.tick(1.0/120,true,{});timed.tick(1.0/120,true,{hit});
    check(timed.result()==cv::play::TrainingResult::timeout&&timed.hits()==0,"timeout");
    cv::play::Training failed(one);failed.tick(1.0/120,false,{hit});check(failed.result()==cv::play::TrainingResult::failed,"cab loss");
    auto draft=cv::engineering::preset("pulse_rover");check(bool(draft),"preset");
    map.targets={{1002,25,100}};auto s=cv::play::Session::from_map(map,*draft);
    check(s&&s->training()&&s->weapon_command("weapon_select","2")=="Pulse group 2"&&s->selected_group()==2,"group selection");
    check(s->weapon_command("weapon_select","5")=="Invalid group"&&s->selected_group()==2,"group guard");
    auto bar_frame=s->advance(0ns,{},true);check(bar_frame&&bar_frame->replay_target_bars.size()==1&&bar_frame->replay_target_bars[0].health==1,"capture live full target bar");
    auto no_bar_frame=s->advance(0ns,{});check(no_bar_frame&&no_bar_frame->replay_target_bars.empty(),"no extra capture outside recording");
    check(s->weapon_command("weapon_select","1")=="Pulse group 1"&&s->weapon_command("weapon_selected","")=="Pulse requested","activate");
    auto frame=s->advance(8333334ns,{},true);check(frame&&frame->replay_target_bars.empty()&&s->report()&&s->report()->pulse_events.size()==1,"authoritative pulse event");
    check(s->training()->score()==100&&s->training()->completed()==1,"session target hit");
    for(int i=0;i<30;++i)check(bool(s->advance(8333334ns,{})),"render trace aging");
    check(s->training()->attempts()==1&&s->training()->score()==100,"visual traces do not rescore");
    // Aggregate result requires both independent physical evaluators.
    auto mixed=map;
    mixed.goals={{0,s->vehicle().body().pose().center,3,3,100,0}};
    mixed.rules={64,4500,0.5,30,60};
    cv::maps::Mission mixedMission(mixed);cv::play::Training mixedTraining(mixed);
    cv::play::CombinedObjective aggregate(mixed);
    mixedMission.tick(s->vehicle(),1.0/120);
    aggregate.tick(1.0/120,true,1,mixedMission,mixedTraining);
    check(aggregate.completed()==1&&!aggregate.career_record()&&aggregate.medal()==cv::maps::Medal::none,"checkpoints alone not combined success");
    mixedTraining.tick(1.0/120,true,{{{},{},1002,true,25,0.12}});
    aggregate.tick(1.0/120,true,1,mixedMission,mixedTraining);
    check(aggregate.result()==cv::maps::Result::success&&aggregate.medal()==cv::maps::Medal::gold&&aggregate.career_record()==std::optional<std::string>("COMBINED\tSUCCESS\t2\t3\t2\t2\t0"),"aggregate success");
    cv::play::CombinedObjective broken(mixed);
    broken.tick(1.0/120,true,0.1,mixedMission,mixedTraining);
    check(broken.result()==cv::maps::Result::failed,"integrity failure after checkpoint success");
    auto limitMap=mixed;limitMap.time_limit=0.01;
    cv::play::CombinedObjective timedCombined(limitMap);
    timedCombined.tick(1.0/120,true,1,mixedMission,cv::play::Training(mixed));
    timedCombined.tick(1.0/120,true,1,mixedMission,mixedTraining);
    check(timedCombined.result()==cv::maps::Result::timeout,"shared deadline");
    for(auto key:{"combined_patrol","combined_freight"}){
        auto course=cv::engineering::contract(key);
        check(course&&cv::maps::valid(*course)&&!course->goals.empty()&&!course->targets.empty(),"mixed course valid");
        auto encoded=cv::maps::encode(*course);cv::maps::Definition copy;
        check(encoded&&cv::maps::decode(*encoded,copy)&&cv::maps::encode(copy)==encoded,"mixed map exchange");
        auto candidate=cv::play::Session::from_map(*course,*draft);
        check(candidate&&candidate->combined()&&candidate->combined()->total()==course->goals.size()+course->targets.size(),"mixed session");
        check(candidate->advance(8333334ns,{}).has_value()&&!candidate->combined()->career_record(),"mixed session tick");
    }
    auto fresh=cv::play::Session::from_map(map,*draft);check(fresh&&fresh->training()->score()==0&&fresh->training()->completed()==0,"restart reset");
    World wall;Ground ground;
    check(wall.add_obstacle(100,{0,2,4},{1,1,0.5}),"packet obstacle");
    PulseOrb orb{{0,2,0},{0,2,0},{0,0,1},10,55};
    check(!advance_orb(orb,wall,ground,1.0/120)&&orb.position.z>0&&orb.position.z<0.2,"packet travels");
    std::optional<PulseTrace> hit_packet;
    for(int i=0;i<80&&!hit_packet;++i)hit_packet=advance_orb(orb,wall,ground,1.0/120);
    check(hit_packet&&hit_packet->target==100&&orb.remaining==0,"packet segment contact");
    PulseOrb expired{{0,5,0},{0,5,0},{0,0,-1},0.1,55};
    auto end=advance_orb(expired,wall,ground,1.0/120);
    check(end&&!end->blocked&&expired.remaining==0,"packet range expiry");
    auto heavy=cv::engineering::preset("orb_rover");check(bool(heavy),"orb rover");
    auto training=cv::play::Session::from_map(map,*heavy);check(bool(training),"orb session");
    check(training->weapon_command("weapon_selected","")=="Pulse requested","orb activation");
    frame=training->advance(8333334ns,{});
    check(frame&&training->report()->pulse_activations==1&&training->report()->pulse_events.empty()&&
          training->vehicle().pulse_orbs().size()==1&&training->training()->score()==0,"no premature score");
    for(int i=0;i<100;++i)check(bool(training->advance(8333334ns,{})),"orb tick");
    check(training->training()->score()==100&&training->training()->attempts()==1&&training->vehicle().pulse_orbs().empty(),"delayed target score");
    auto reset=cv::play::Session::from_map(map,*heavy);
    check(reset&&reset->vehicle().pulse_orbs().empty()&&reset->training()->score()==0,"reset flight");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("lesson_start","target")=="OK PLAY","target lesson start");
    check(wb->command("lesson_record")=="Finish the active lesson first","target unfinished");
    check(wb->command("weapon_selected","")=="Pulse requested","lesson pulse");
    check(bool(wb->advance(8333334ns,{})),"target lesson tick");
    check(wb->lesson_complete()&&wb->command("lesson_record")=="LESSON COMPLETE\ntarget","real target lesson result");
    check(wb->command("training_record")=="Open Game actions > View lesson result","no training career double credit");
    check(wb->command("mission_record")=="Open Game actions > View lesson result","target lesson cannot yield mission credit");
    check(wb->command("lesson_record")=="LESSON COMPLETE\ntarget","lesson result remains available after rejected career commands");
    std::cout<<"training map, scoring, session events and packets passed\n";
}
