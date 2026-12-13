#include "play_session.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace cv::runtime;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto session=cv::play::Session::create();check(bool(session),"demo");
    auto design=session->vehicle().design();
    auto motor=std::find_if(design.parts.begin(),design.parts.end(),[](const auto& p){return p.kind=="motor";});
    check(motor!=design.parts.end(),"motor");
    auto h=Heat::create(design),cooled=h;
    constexpr double dt=1.0/120;
    for(int i=0;i<3600;++i){
        h.begin();h.load(motor->id,1);check(h.tick(dt),"heat tick");
        cooled.begin();cooled.load(motor->id,1);check(cooled.tick(dt,{{motor->id,0.12}}),"cooling");
    }
    check(h.factor(motor->id)==0&&h.overheated()==1&&cooled.factor(motor->id)==1,"thermal cutoff and powered cooling");
    const auto verify_summary=[](const Heat& heat){
        double max=0;std::size_t count=0;
        for(const auto& [id,state]:heat.modules()){(void)id;max=std::max(max,state.temperature);if(state.shutdown)++count;}
        return max==heat.maximum()&&count==heat.overheated();
    };
    check(verify_summary(h)&&verify_summary(cooled),"thermal summary parity");
    const auto before_invalid=h.maximum();
    check(!h.tick(dt,{{motor->id,2}})&&h.maximum()==before_invalid&&verify_summary(h),"invalid cooling preserves state and summary");
    auto copy=h;copy.begin();check(copy.tick(dt)&&verify_summary(copy)&&h.maximum()==before_invalid,"thermal copy independent");
    for(int i=0;i<6000;++i){h.begin();check(h.tick(dt),"cool");}
    check(h.factor(motor->id)==1&&h.overheated()==0&&verify_summary(h),"hysteresis recovery");
    World world;
    auto b=Body::box({0,0,0},{0.5,0.5,0.5},20);
    check(b&&b->reset(b->pose(),{8,0,0})&&world.add_body(1,std::move(*b)),"impact body");
    check(world.add_obstacle(100,{1.0,0,0},{0.5,1,1}),"wall");
    auto r=world.step(dt,{});
    check(r&&!r->impacts.empty()&&r->impacts[0].speed>4&&r->impacts[0].impulse>0,"impact telemetry");
    auto v=Vehicle::create(design);check(bool(v),"damage vehicle");
    auto owner=*v->part_owner(motor->id);
    auto point=v->world().body(owner)->world_point({double(motor->anchor.x),double(motor->anchor.y),double(motor->anchor.z)});
    check(v->hit_at(owner,point,20)&&v->damage().health(motor->id)<1,"localized damage");
    check(v->hit_at(owner,point,1000)&&!v->energy().alive(motor->id),"local destruction");
    auto generator=design;
    auto gen=generator.next_id;check(dm::add_part(generator,"generator",{1,1,1})==dm::Fault::none,"generator");
    auto battery=generator.next_id;check(dm::add_part(generator,"battery",{1,1,0})==dm::Fault::none,"battery");
    auto en=Energy::create(generator);check(en&&en->generation_scale(gen,0),"generator scale");
    auto before=en->charge(battery);check(en->begin(dt)&&en->consume(battery,1)==1&&en->end()&&en->charge(battery)<before,"disabled generation");
    check(dm::find_spec("radiator")!=nullptr,"radiator catalog");
    std::cout<<"impact and thermal checks passed\n";
}
