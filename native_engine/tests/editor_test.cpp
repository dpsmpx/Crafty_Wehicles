#include "editor.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace e=cv::editor;
namespace f=cv::frame;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    e::Editor ed;
    check(!ed.test_drive(),"empty not driveable");
    check(ed.add_part("cab",{0,1,0})==f::Fault::none,"cab");
    check(ed.add_part("motor",{0,1,4})==f::Fault::none,"motor");
    check(ed.add_port(1,{0,1,0},{0,0,1})==f::Fault::none,"front port");
    check(ed.add_port(2,{0,1,4},{0,0,-1})==f::Fault::none,"rear port");
    check(ed.add_beam(1,2,f::Material::aluminum)==f::Fault::none,"beam");
    auto original=ed.design();
    check(ed.add_part("block",{0,1,2})!=f::Fault::none&&ed.design()==original,"overlap rollback");
    check(ed.add_beam(2,1)==f::Fault::duplicate&&ed.design()==original,"duplicate rollback");
    check(ed.add_node({4,8,8})==f::Fault::none&&ed.add_beam(1,3)==f::Fault::none&&ed.add_beam(2,3)==f::Fault::none,"diagonal");
    auto frame=ed.design();
    check(ed.move_part(1,{0,1,0},1)==f::Fault::port&&ed.design()==frame,"port rotation rejected");
    check(ed.set_beam(1,f::Material::steel,f::Section::heavy)==f::Fault::none,"profile edit");
    check(ed.undo()&&ed.design()==frame&&ed.redo(),"undo redo");
    check(ed.undo()&&ed.erase({e::ObjectKind::part,1})==f::Fault::none,"cascade erase");
    check(ed.design().nodes.size()==2&&ed.design().beams.size()==1&&!ed.can_redo(),"cascade and redo clear");
    check(ed.undo()&&ed.design()==frame,"restore all");
    auto hit=e::pick(ed.design(),{0,3,0},{0,-1,0});
    check(hit&&hit->object==e::Selection{e::ObjectKind::part,1},"part pick");
    auto beam=e::pick(ed.design(),{0,3,2},{0,-1,0});
    check(beam&&beam->object==e::Selection{e::ObjectKind::beam,1},"beam pick");
    check(e::preview(ed.design()).instances.size()==5,"preview");
    auto data=ed.save();e::Editor copy;
    check(data&&copy.load(*data)&&copy.design()==ed.design(),"save import");
    check(!copy.load("bad")&&copy.design()==ed.design(),"bad import rollback");
    check(ed.add_part("wheel_drive",{-1,1,0})==f::Fault::none&&ed.add_part("wheel_drive",{1,1,0})==f::Fault::none&&ed.add_part("wheel_free",{-1,1,4})==f::Fault::none&&ed.add_part("wheel_free",{1,1,4})==f::Fault::none,"wheels");
    auto v=ed.test_drive();check(v&&v->wheels().size()==4,"test drive");
    auto id=ed.design().blocks.next_id;
    check(ed.add_part("block",{5,1,5})==f::Fault::none&&ed.undo()&&ed.add_part("block",{5,1,6})==f::Fault::none,"branch edit");
    check(ed.design().blocks.parts.back().id>id,"no ID reuse on undo branch");
    std::cout<<"editor checks passed\n";
}
