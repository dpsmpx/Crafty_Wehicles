#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
namespace dm=cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    World w;Ground ground;
    check(proximity(w,ground,{0,2,0},{0,0,1})==0,"empty sensor");
    check(w.add_obstacle(100,{0,2,4},{0.5,0.5,0.5}),"wall");
    check(std::abs(proximity(w,ground,{0,2,0},{0,0,1})-0.5625)<1e-8,"distance normalization");
    check(std::abs(proximity(w,ground,{0,2,0},{0,-1,0})-0.75)<0.001,"terrain sensor");
    auto demo=cv::play::Session::create();check(bool(demo),"demo");
    cv::frame::Design d;d.blocks=demo->vehicle().design();
    auto sensor=d.blocks.next_id;
    check(dm::add_part(d.blocks,"sensor_distance",{0,2,1})==dm::Fault::none,"sensor");
    check(dm::add_part(d.blocks,"battery",{0,2,0})==dm::Fault::none,"battery");
    auto input=d.blocks.next_id;
    check(dm::add_part(d.blocks,"logic_input",{1,2,0})==dm::Fault::none,"input");
    cv::editor::Editor editor;check(editor.set_design(d)==cv::frame::Fault::none,"editor");
    check(editor.logic_config(sensor).has_value()&&!editor.logic_config(1),"logic capability");
    check(editor.set_logic(sensor,0,0,2,0.5)==cv::frame::Fault::none,"sensor output");
    check(editor.set_logic(input,1,0,3,0.5)==cv::frame::Fault::none,"manual input");
    const auto saved=editor.save();
    check(saved&&editor.set_logic(sensor,17,0,2,0.5)!=cv::frame::Fault::none&&editor.save()==saved,"invalid rollback");
    auto wb=cv::editor::Workbench::create();check(wb&&wb->command("edit")=="OK EDIT"&&wb->load(*saved),"graph fixture");
    const auto graph=wb->command("logic_graph");
    check(graph.starts_with("LOGIC GRAPH1")&&graph.find("\n"+std::to_string(sensor)+"\tDistance sensor\t4\t1\t0\t0\t2\t0.5")!=std::string::npos,"sensor produces signal");
    check(graph.find("\n"+std::to_string(input)+"\tInput controller\t12\t1\t1\t0\t3\t0.5")!=std::string::npos,"manual input is not signal consumer");
    check(wb->save()==saved,"graph read only");
    check(wb->command("logic_graph_edit",std::to_string(input)).starts_with("LOGIC CONFIG\n"+std::to_string(input)+"\t"),"open logic by stable ID");
    check(wb->command("logic_graph_edit","100000000")=="Selection changed"&&wb->save()==saved,"missing graph component");
    check(editor.undo()&&editor.redo()&&editor.save()==saved,"history");
    cv::editor::Editor restored;check(restored.load(*saved)&&restored.design()==editor.design(),"settings roundtrip");
    auto v=restored.test_drive();check(bool(v),"runtime");
    check(v->add_obstacle(1000,{0,3,5},{0.5,0.5,0.5}),"sensor target");
    check(v->logic().set_manual(1,0.75)&&v->step(1.0/120),"signal tick");
    check(v->logic().read(2)>0.5&&v->logic().read(3)==0.75&&v->sensor_values().contains(sensor),"live outputs");
    check(v->hit_part(sensor,10000)&&v->step(1.0/120)&&!v->sensor_values().contains(sensor)&&v->logic().read(2)==0,"destroyed sensor");
    auto session=cv::play::Session::create();check(bool(session),"session");
    check(session->logic_command("logic_list","").starts_with("LOGIC CHANNELS\n"),"list");
    check(session->logic_command("logic_manual","[1,0.5]")=="Input updated"&&session->vehicle().logic().manual(1)==0.5,"manual command");
    check(session->logic_command("logic_manual","[17,1]")=="Invalid channel","bad channel");
    check(session->logic_command("logic_drive","true")=="Logic driving enabled"&&session->vehicle().logic().drive_enabled(),"opt in driving");
    // Automatic winch uses existing logic inputs; equal signals hold cable.
    auto wd=demo->vehicle().design();
    auto winch=wd.next_id;check(dm::add_part(wd,"winch",{0,1,-1})==dm::Fault::none,"winch");
    check(dm::add_part(wd,"battery",{0,2,-1})==dm::Fault::none,"winch power");
    auto control=wd.next_id;check(dm::add_part(wd,"logic_input",{1,2,-1})==dm::Fault::none,"controller");
    for(auto& p:wd.parts){
        if(p.id==winch)p.settings["logic"]={{"a",2.0}};
        if(p.id==control)p.settings["logic"]={{"a",1.0},{"out",2.0}};
    }
    auto tow=Vehicle::create(wd);check(bool(tow),"automatic winch");
    tow->collision_damage(false);
    check(tow->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}})&&tow->winch_attach(winch),"attach");
    const auto before=tow->winch_state(winch)->length;
    check(!tow->winch_target(winch,1),"logic owns spool");
    check(tow->logic().set_manual(1,1),"reel signal");
    for(int i=0;i<60;++i)check(bool(tow->step(1.0/120)),"reel tick");
    const auto after=tow->winch_state(winch)->length;
    check(after<before-0.1,"automatic shortening");
    check(tow->logic().set_manual(1,0)&&tow->step(1.0/120),"stop signal");
    check(std::abs(tow->winch_state(winch)->length-after)<1e-9,"automatic hold");
    std::cout<<"logic authoring and sensors checks passed\n";
}
