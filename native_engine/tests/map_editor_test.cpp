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
    auto before=e.save();auto goal=e.design().goals.front();
    goal.radius=4;goal.vertical=2;goal.max_speed=1;goal.dwell=1.5;
    check(e.configure_goal(0,2,goal)&&e.design().goals[2].radius==4,"goal edit and reorder");
    check(e.undo()&&e.save()==before,"atomic goal undo");
    check(e.redo()&&e.design().goals[2].dwell==1.5,"goal redo");
    auto changed=e.save();goal.body=999999;
    check(!e.configure_goal(2,0,goal)&&e.save()==changed,"invalid goal rollback");
    goal.body=0;goal.condition=maps::CargoCondition::attached;
    check(!e.configure_goal(2,0,goal)&&e.save()==changed,"vehicle cannot be cargo");
    auto cargo=e.design().objects.front().prop.id;goal.body=cargo;
    check(e.configure_goal(2,0,goal)&&e.design().goals[0].condition==maps::CargoCondition::attached,"cargo condition edit");
    check(e.undo()&&e.save()==changed,"undo cargo edit");
    auto materialBefore=e.save();
    check(e.paint({-15,0,-15},Surface::mud,1),"surface paint clipped edge");
    check(e.design().terrain.materials[0]==Surface::mud&&e.design().terrain.materials[1]==Surface::mud,"paint cells");
    check(!e.paint({-100,0,0},Surface::ice)&&!e.paint({-15,0,-15},Surface::ice,4),"invalid brush rejected");
    check(e.undo()&&e.save()==materialBefore&&e.redo(),"paint undo redo");
    auto p=maps::preview(e.design());check(!p.scene.instances.empty()&&!p.scene.ropes.empty(),"physical map preview");
    auto w=cv::editor::Workbench::create();check(bool(w),"workbench");
    auto rev=w->terrain_revision();
    check(w->command("edit")=="OK EDIT"&&w->terrain_revision()>rev,"editor ground revision");
    check(w->command("map_edit")=="OK MAP"&&w->map_editing(),"map edit mode");
    check(w->ground().sample({0,0,22}).height==-2,"map terrain");
    auto frame=w->advance(0ns,{});check(frame&&frame->ticks==0&&!frame->batches.boxes.empty(),"map preview");
    check(w->command("map_export").starts_with("MAP JSON\n"),"map export");
    auto goals=w->command("map_goals_get");check(goals.starts_with("MAP GOALS\n"),"goal list");
    auto oldRevision=std::to_string(w->terrain_revision());
    auto payload="[\""+oldRevision+"\",1,2,0,0,0,10,3,3,100,0,0]";
    check(w->command("map_goal_set",payload)=="Goal settings saved","goal command");
    check(w->command("map_goal_set",payload)=="Map changed; reopen goal settings","stale goal edit refused");
    check(w->command("undo")=="OK","restore map");
    check(w->command("map_paint_config","[3,3]")=="Surface brush ready","surface config");
    check(w->command("map_paint_config","[5,3]")=="Invalid surface brush","invalid surface config");
    check(w->command("map_exit")=="OK EDIT"&&!w->map_editing(),"return vehicle");
    check(w->ground().sample({0,0,22}).height==0,"flat editor ground");
    check(w->command("play")=="OK PLAY"&&w->mission()&&w->vehicle().world().body_count()==13,"official play");
    check(w->command("edit")=="OK EDIT"&&w->command("map_demo")=="OK EDIT"&&w->command("play")=="OK PLAY"&&!w->mission(),"return sandbox");
    std::cout<<"map editor checks passed\n";
}
