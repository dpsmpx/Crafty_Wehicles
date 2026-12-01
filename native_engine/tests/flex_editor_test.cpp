#include "workbench.h"
#include <cstdlib>
#include <iostream>
namespace f=cv::frame;
namespace e=cv::editor;
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    e::Editor ed;
    check(ed.add_part("block",{0,1,0})==f::Fault::none&&ed.add_part("block",{0,1,4})==f::Fault::none,"blocks");
    check(ed.add_port(1,{0,1,0},{0,0,1})==f::Fault::none&&ed.add_port(2,{0,1,4},{0,0,-1})==f::Fault::none,"ports");
    f::Flex spring;spring.a=1;spring.b=2;spring.rest=3.125;spring.stiffness=1234.56789;
    check(ed.add_flex(spring)==f::Fault::none,"spring");
    auto rope=spring;rope.kind=f::FlexKind::rope;rope.stiffness=rope.damping=0;
    check(ed.add_flex(rope)==f::Fault::none,"rope");
    auto damper=spring;damper.kind=f::FlexKind::damper;damper.stiffness=0;
    check(ed.add_flex(damper)==f::Fault::none,"damper");
    const auto saved=ed.design();auto bytes=ed.save();
    check(bytes&&bytes->find("\"version\":2")!=std::string::npos,"schema 2");
    e::Editor other;check(other.load(*bytes)&&other.design()==saved,"flex roundtrip");
    auto reversed=saved;std::reverse(reversed.flex.begin(),reversed.flex.end());std::swap(reversed.flex[0].a,reversed.flex[0].b);
    check(f::encode_json(reversed)==bytes,"canonical order");
    auto bad=*bytes;auto pos=bad.find("\"version\":2");bad[pos+10]='1';
    check(!other.load(bad)&&other.design()==saved,"no silent downgrade");
    spring.stiffness=-1;check(ed.add_flex(spring)==f::Fault::profile&&ed.design()==saved,"negative stiffness");
    spring.stiffness=100;check(ed.add_flex(spring)==f::Fault::duplicate,"duplicate");
    auto changed=saved.flex.front();changed.rest=2;
    check(ed.set_flex(1,changed)==f::Fault::none&&ed.undo()&&ed.design()==saved,"parameter undo");
    check(e::preview(saved).instances.size()==5,"link preview");
    auto hit=e::pick(saved,{0,3,2},{0,-1,0});check(hit&&hit->object.kind==e::ObjectKind::flex,"link pick");
    check(ed.erase({e::ObjectKind::node,1})==f::Fault::none&&ed.design().flex.empty()&&ed.undo()&&ed.design()==saved,"cascade and restore");
    check(!ed.test_drive(),"explicit runtime guard");
    auto wb=e::Workbench::create();check(bool(wb)&&wb->command("edit")=="OK EDIT","edit");
    auto frame=wb->advance(std::chrono::nanoseconds(0),{});
    check(frame&&wb->command("grid")=="Grid OFF","grid");
    auto off=wb->advance(std::chrono::nanoseconds(0),{});
    check(off&&frame->batches.boxes.size()==off->batches.boxes.size()+66,"grid batches");
    check(wb->command("spring","[1,800,80,4000,8000]")=="Tap two nodes for spring","configured tool");
    check(wb->command("rope","[1,1,0,4000,8000]")=="Invalid link limits or parameters","reject rope stiffness");
    check(wb->load(*bytes)&&wb->command("play")=="Flexible links saved; multi-body compiler not available yet"&&wb->editing(),"explicit preview restriction");
    std::cout<<"flex editor checks passed\n";
}
