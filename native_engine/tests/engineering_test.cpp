#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace en=cv::engineering;
namespace maps=cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    for(auto key:{"rover","tow","carrier","crane"}){
        auto d=en::preset(key);check(bool(d),key);
        auto s=en::inspect(*d);check(s&&s->playable&&s->mass>0&&s->wheels==6&&s->driven==4&&s->steering==2,"diagnostics");
        auto v=Vehicle::create_hybrid(*d);check(bool(v),"preset runtime");
        double mass=0;for(auto id:v->owned_bodies())mass+=1/v->world().body(id)->inverse_mass();
        check(std::abs(s->mass-mass)<1e-6,"mass parity");
        auto bytes=cv::frame::encode_json(*d);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*d,"preset roundtrip");
        if(std::string_view(key)=="crane"){
            check(s->groups==2&&s->mechanisms==3,"crane equipment");
            auto m=v->mechanism_states();check(m.size()==1&&v->mechanism_fraction(m[0].part,0.6),"lift");
            for(int i=0;i<240;++i)check(bool(v->step(1.0/120)),"lift tick");
            check(v->actuator_position(m[0].part).value_or(0)>0.3,"lift travel");
        }
    }
    check(!en::preset("unknown"),"unknown preset");
    check(en::inspect(cv::frame::Design{}).has_value()&&!en::inspect(cv::frame::Design{})->playable,"incomplete diagnostics");
    for(bool lift:{false,true}){
        auto map=en::yard(lift);auto bytes=maps::encode(map);maps::Definition decoded;
        check(bytes&&bytes->find("\"version\":5")!=std::string::npos&&maps::decode(*bytes,decoded)&&maps::encode(decoded)==bytes,"regulated yard v5 roundtrip");
        auto legacy=map;legacy.rules={};auto old=maps::encode(legacy);maps::Definition old_decoded;
        check(old&&old->find("\"version\":2")!=std::string::npos&&maps::decode(*old,old_decoded)&&maps::encode(old_decoded)==old,"legacy yard v2 roundtrip");
        auto invalid=map;invalid.goals[0].body=0;check(!maps::valid(invalid),"cargo required");
        auto d=en::preset(lift?"crane":"tow");check(d&&cv::play::Session::from_map(map,*d),"yard playable");
    }
    auto d=en::preset("tow");auto v=Vehicle::create_hybrid(*d);check(bool(v),"tow");
    check(v->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}}),"cargo");
    maps::Definition map;
    map.goals={{1000,{0,1.8,-5},2,2,100,0,maps::CargoCondition::attached},
               {1000,{0,1.8,-5},2,2,100,0,maps::CargoCondition::released}};
    maps::Mission mission(map);
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==0,"no pickup without cable");
    auto id=v->first_winch();check(id&&v->winch_attach(*id,1000),"attach");
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==1,"pickup");
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==1,"no completion while bound");
    check(v->winch_release(*id)&&mission.tick(*v,1.0/120)==maps::Result::success,"unload");
    auto w=cv::editor::Workbench::create();check(w&&w->command("edit")=="OK EDIT","edit");
    const auto initial=w->design();
    check(w->command("preset","crane")=="OK"&&w->command("design_stats").starts_with("DESIGN STATS\n"),"library");
    check(w->command("undo")=="OK"&&w->design()==initial,"undo preset");
    check(w->command("preset","tow")=="OK"&&w->command("map_delivery")=="Engineering mission selected"&&w->command("play")=="OK PLAY","delivery session");
    auto f=w->advance(8333334ns,{});check(f&&w->mission()&&w->mission()->active_goal(),"active goal render");
    std::cout<<"engineering presets and cargo goals passed\n";
}
