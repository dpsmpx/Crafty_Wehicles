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
    check(sandbox->sandbox_command("sandbox_spawn","crate:")=="Invalid placement direction","empty direction");
    check(sandbox->sandbox_command("sandbox_spawn","crate:left:back")=="Invalid placement direction","invalid compound direction");
    check(sandbox->sandbox_command("sandbox_spawn","invalid:left")=="Invalid sandbox object","invalid directed kind");
    check(sandbox->sandbox_command("sandbox_clear","extra")=="Invalid sandbox command","clear rejects payload");
    const auto origin=sandbox->vehicle().body().pose().center;
    auto forward=rotate(sandbox->vehicle().body().pose().rotation,{0,0,1});
    forward.y=0;forward=forward/norm(forward);
    const Vec3 right{forward.z,0,-forward.x};
    const std::array<const char*,4> directed{"crate:front","crate:back","crate:left","crate:right"};
    const std::array<Vec3,4> offsets{forward,forward*(-1),right*(-1),right};
    BodyId next_id=900005;
    for(std::size_t i=0;i<directed.size();++i,++next_id){
        check(sandbox->sandbox_command("sandbox_spawn",directed[i])=="Temporary object placed","directed spawn");
        const auto* prop=sandbox->vehicle().world().body(next_id);
        check(prop!=nullptr,"directed prop identity");
        auto delta=prop->pose().center-origin;delta.y=0;
        check(norm(delta-offsets[i]*10.0)<1e-6,"vehicle-relative placement");
    }
    check(sandbox->sandbox_count()==4,"four directions coexist");
    check(sandbox->sandbox_command("sandbox_spawn","crate:left")=="Placement blocked; move vehicle","directed overlap");
    check(sandbox->sandbox_command("sandbox_remove")=="Temporary object removed","directed last removal");
    check(sandbox->sandbox_command("sandbox_spawn","platform:right")=="Temporary object placed","mixed fixed and dynamic objects");
    const auto fixed_id=next_id;
    check(!sandbox->vehicle().world().id_available(fixed_id),"fixed object allocated");
    check(sandbox->sandbox_command("sandbox_clear")=="Temporary objects cleared"&&sandbox->sandbox_count()==0,"clear mixed temporary objects");
    check(sandbox->vehicle().world().body_count()==initial&&sandbox->vehicle().world().body(82)&&sandbox->vehicle().world().id_available(fixed_id),"clear preserves original linked prop and removes fixed object");
    check(sandbox->sandbox_command("sandbox_clear")=="No temporary objects","repeat clear harmless");
    for(const auto* bad:{"crate:front:4:0","crate:front:31:0","crate:front:10:360","crate:front:10:14","crate:front:010:0","crate:front:-5:0","crate:front:10:0:1","crate:front:10:"})
        check(sandbox->sandbox_command("sandbox_spawn",bad)=="Invalid placement distance or rotation","invalid placement options");
    check(sandbox->sandbox_command("sandbox_spawn","crate:unknown:10:0")=="Invalid placement direction","unknown extended direction");
    check(sandbox->sandbox_count()==0,"invalid requests allocate nothing");
    const auto diagonal=(forward+right)/std::sqrt(2.0);
    check(sandbox->sandbox_command("sandbox_spawn","plank:front_right:15:90")=="Temporary object placed","extended diagonal plank");
    const auto* rotated=sandbox->vehicle().world().body(fixed_id+1);
    check(rotated!=nullptr,"extended plank identity");
    auto diagonal_delta=rotated->pose().center-origin;diagonal_delta.y=0;
    check(norm(diagonal_delta-diagonal*15.0)<1e-6,"diagonal distance normalized");
    check(norm(rotate(rotated->pose().rotation,{0,0,1})-right)<1e-6,"vehicle relative yaw");
    check(sandbox->sandbox_command("sandbox_spawn","platform:front_right:15:45")=="Placement blocked; move vehicle","rotated overlap");
    check(sandbox->sandbox_command("sandbox_spawn","platform:back_left:30:45")=="Temporary object placed","rotated fixed platform at maximum distance");
    check(sandbox->sandbox_command("sandbox_spawn","crate:back_right:5:0")=="Temporary object placed","minimum distance diagonal");
    check(sandbox->sandbox_command("sandbox_clear")=="Temporary objects cleared"&&sandbox->sandbox_count()==0,"extended cleanup");
    auto fixture=cv::play::demo_vehicle();
    check(fixture&&!fixture->remove_free_prop(82)&&!fixture->remove_free_prop(fixture->root_id()),"linked and vehicle bodies protected");
    check(fixture->remove_free_prop(80)&&!fixture->world().body(80),"free prop removed");
    sandbox->enable_draft_trial();
    check(!sandbox->sandbox_enabled()&&sandbox->sandbox_command("sandbox_spawn","crate")=="Sandbox tools unavailable in this mode","draft test protected");
    check(sandbox->sandbox_command("sandbox_clear")=="Sandbox tools unavailable in this mode","draft clear protected");
    std::cout<<"play session checks passed\n";
}
