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
    cv::play::Training t(one);
    PulseTrace miss{{},{},0,false,25,0.12},hit{{},{},1000,true,25,0.12};
    t.tick(1.0/120,true,{miss,hit});
    check(t.hits()==1&&t.attempts()==2&&t.score()==0&&t.targets().at(1000).health==25,"partial score");
    t.tick(1.0/120,true,{hit,hit});
    check(t.completed()==1&&t.score()==100&&t.hits()==2&&t.result()==cv::play::TrainingResult::complete,"no duplicate points");
    t.tick(1.0/120,true,{hit});check(t.score()==100&&t.attempts()==4,"terminal state");
    one.time_limit=0.01;cv::play::Training timed(one);
    timed.tick(1.0/120,true,{});timed.tick(1.0/120,true,{hit});
    check(timed.result()==cv::play::TrainingResult::timeout&&timed.hits()==0,"timeout");
    cv::play::Training failed(one);failed.tick(1.0/120,false,{hit});check(failed.result()==cv::play::TrainingResult::failed,"cab loss");
    auto draft=cv::engineering::preset("pulse_rover");check(bool(draft),"preset");
    map.targets={{1002,25,100}};auto s=cv::play::Session::from_map(map,*draft);
    check(s&&s->training()&&s->weapon_command("weapon_select","2")=="Pulse group 2"&&s->selected_group()==2,"group selection");
    check(s->weapon_command("weapon_select","5")=="Invalid group"&&s->selected_group()==2,"group guard");
    check(s->weapon_command("weapon_select","1")=="Pulse group 1"&&s->weapon_command("weapon_selected","")=="Pulse requested","activate");
    auto frame=s->advance(8333334ns,{});check(frame&&s->report()&&s->report()->pulse_events.size()==1,"authoritative pulse event");
    check(s->training()->score()==100&&s->training()->completed()==1,"session target hit");
    for(int i=0;i<30;++i)check(bool(s->advance(8333334ns,{})),"render trace aging");
    check(s->training()->attempts()==1&&s->training()->score()==100,"visual traces do not rescore");
    auto fresh=cv::play::Session::from_map(map,*draft);check(fresh&&fresh->training()->score()==0&&fresh->training()->completed()==0,"restart reset");
    std::cout<<"training map, scoring and session event checks passed\n";
}
