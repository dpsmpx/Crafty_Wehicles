#include "workbench.h"
#include <cstdlib>
#include <iostream>
namespace maps=cv::maps;
using namespace cv::physics;
using namespace std::chrono_literals;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    maps::Editor e;auto initial=e.save();check(bool(initial),"map editor");
    check(e.object(PropKind::barrel,{6,0,6},{0.5,0.7,0.5},35,false),"add barrel");
    auto added=e.design().objects.back().prop.id;
    check(e.goal({6,0,8},added,2,1,0.1),"cargo goal");
    check(e.erase({maps::Element::object,added}),"delete cargo");
    check(e.design().goals.size()==3,"cascade goal");
    check(e.undo()&&e.design().goals.size()==4,"undo cascade");
    check(e.redo()&&e.design().goals.size()==3,"redo cascade");
    check(e.height({0,0,0},0.5),"terrain edit");
    check(e.undo(),"undo terrain");
    auto snapshot=e.save();check(snapshot&&!e.import("invalid")&&e.save()==snapshot,"invalid import rollback");
    auto p=maps::preview(e.design());check(!p.scene.instances.empty()&&!p.scene.ropes.empty(),"physical map preview");
    auto w=cv::editor::Workbench::create();check(bool(w),"workbench");
    auto rev=w->terrain_revision();
    check(w->command("edit")=="OK EDIT"&&w->terrain_revision()>rev,"editor ground revision");
    check(w->command("map_edit")=="OK MAP"&&w->map_editing(),"map edit mode");
    check(w->ground().sample({0,0,22}).height==-2,"map terrain");
    auto frame=w->advance(0ns,{});check(frame&&frame->ticks==0&&!frame->batches.boxes.empty(),"map preview");
    check(w->command("map_export").starts_with("MAP JSON\n"),"map export");
    check(w->command("map_exit")=="OK EDIT"&&!w->map_editing(),"return vehicle");
    check(w->ground().sample({0,0,22}).height==0,"flat editor ground");
    check(w->command("play")=="OK PLAY"&&w->mission()&&w->vehicle().world().body_count()==13,"official play");
    check(w->command("edit")=="OK EDIT"&&w->command("map_demo")=="OK EDIT"&&w->command("play")=="OK PLAY"&&!w->mission(),"return sandbox");
    std::cout<<"map editor checks passed\n";
}
