#include "play_session.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto s=cv::play::Session::create();check(bool(s),"demo");
    auto f=s->advance(0ns,{});check(f&&f->ticks==0&&s->vehicle().wheels().size()==6,"initial scene");
    check(s->vehicle().world().body_count()==5,"map props");
    auto simple=f->batches.boxes.size();s->spring_style=cv::render::SpringStyle::coil;
    f=s->advance(0ns,{});check(f&&f->batches.boxes.size()==simple+47,"visual spring style");
    s->spring_style=cv::render::SpringStyle::simple;
    for(int i=0;i<180;++i)check(bool(s->advance(16666667ns,{})),"settle");
    double z=s->vehicle().body().pose().center.z;
    for(int i=0;i<90;++i)check(bool(s->advance(16666667ns,{0.6,0,false})),"drive");
    check(s->vehicle().body().pose().center.z>z+0.5,"motion");
    f=s->advance(1s,{});check(f&&f->ticks==8&&f->dropped>=112,"bounded catch-up");
    s->resume();f=s->advance(0ns,{});check(f&&f->ticks==0&&f->alpha==0,"resume phase");
    check(!s->advance(1ms,{NAN,0,false}),"invalid control");
    {
        cv::render::Batches reuse;
        reuse.boxes.reserve(4096);reuse.cylinders.reserve(4096);reuse.box_lod.reserve(4096);
        const auto cap=reuse.boxes.capacity(),cylcap=reuse.cylinders.capacity(),lodcap=reuse.box_lod.capacity();
        s->detailed_models=true;
        auto owned=s->advance(0ns,{},true);
        auto recycled=s->advance(0ns,{},true,&reuse);
        check(owned&&recycled&&owned->replay_scene&&recycled->replay_scene,"owned replay snapshots retained");
        check(owned->batches.boxes==recycled->batches.boxes&&owned->batches.cylinders==recycled->batches.cylinders,"recycled live geometry parity");
        check(recycled->batches.boxes.capacity()==cap&&recycled->batches.cylinders.capacity()==cylcap&&recycled->batches.box_lod.capacity()==lodcap,"live frame capacities reused");
        const auto saved=owned->batches.boxes;
        reuse=std::move(recycled->batches);
        s->detailed_models=false;
        auto next=s->advance(0ns,{},false,&reuse);
        check(next&&!next->replay_scene&&next->batches.box_lod.empty()&&next->batches.boxes.capacity()==cap,"recycled mode change clears metadata");
        check(owned->batches.boxes==saved,"previous owned frame independent");
    }
    check(bool(s->camera.matrix(16.0/9)),"follow camera");
    auto sandbox=cv::play::Session::create();
    check(sandbox&&sandbox->sandbox_enabled()&&sandbox->sandbox_count()==0,"sandbox setup");
    const auto initial=sandbox->vehicle().world().body_count();
    check(sandbox->sandbox_command("sandbox_remove")=="No temporary objects","original props protected");
    check(sandbox->sandbox_command("sandbox_spawn","invalid")=="Invalid sandbox object","invalid kind refused");
    check(sandbox->sandbox_command("sandbox_spawn","crate")=="Temporary object placed"&&sandbox->sandbox_count()==1&&sandbox->vehicle().world().body_count()==initial+1,"live crate");
    check(sandbox->sandbox_command("sandbox_spawn","crate")=="Placement blocked; move vehicle"&&sandbox->sandbox_count()==1,"overlap rejected");
    check(sandbox->advance(0ns,{}).has_value(),"render live object");
    check(sandbox->sandbox_command("sandbox_remove")=="Temporary object removed"&&sandbox->vehicle().world().body_count()==initial&&sandbox->sandbox_count()==0,"remove only temporary crate");
    for(const auto* kind:{"barrel","container","plank","platform"}){
        check(sandbox->sandbox_command("sandbox_spawn",kind)=="Temporary object placed","spawn another prop type");
        check(sandbox->sandbox_command("sandbox_remove")=="Temporary object removed","remove another prop type");
    }
    check(!sandbox->vehicle().world().body(900000)&&sandbox->vehicle().world().body_count()==initial,"removed identity and original world intact");
    auto fixture=cv::play::demo_vehicle();
    check(fixture&&!fixture->remove_free_prop(82)&&!fixture->remove_free_prop(fixture->root_id()),"linked and vehicle bodies protected");
    check(fixture->remove_free_prop(80)&&!fixture->world().body(80),"free prop removed");
    sandbox->enable_draft_trial();
    check(!sandbox->sandbox_enabled()&&sandbox->sandbox_command("sandbox_spawn","crate")=="Sandbox tools unavailable in this mode","draft test protected");
    std::cout<<"play session checks passed\n";
}
