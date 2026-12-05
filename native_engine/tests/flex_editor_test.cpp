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
    namespace r=cv::render;
    for(const auto& i:e::preview(saved).instances){
        if(i.key.kind!=r::Kind::flex)continue;
        const auto f=std::find_if(saved.flex.begin(),saved.flex.end(),[&](const auto& f){return f.id==i.key.id;});
        check(f!=saved.flex.end(),"flex identity");
        r::Batches detail;r::append_editor_flex(detail,i,f->kind);
        const auto kind=f->kind;
        check(detail.boxes.size()==(kind==cv::frame::FlexKind::spring?12u:0u),"bounded spring symbol");
        check(detail.cylinders.size()==(kind==cv::frame::FlexKind::spring?2u:kind==cv::frame::FlexKind::rope?1u:3u),"distinct flex symbols");
        for(const auto* items:{&detail.boxes,&detail.cylinders})for(const auto& p:*items){
            for(float x:p.model)check(std::isfinite(x),"finite symbol geometry");
            check(p.color[0]==float(i.color.x)&&p.color[1]==float(i.color.y)&&p.color[2]==float(i.color.z),"preserve selection tint");
        }
        if(kind==cv::frame::FlexKind::rope)check(detail.cylinders.front().material==static_cast<float>(r::Material::cable),"editor cable material");
    }
    r::Batches free;r::append_editor_node(free,{1,2,3},std::nullopt,{1,0.65,0.12});
    check(free.cylinders.size()==3&&free.boxes.empty(),"free node symbol");
    for(const auto n:cv::vehicle::axes){
        r::Batches port;const Vec3 normal{double(n.x),double(n.y),double(n.z)};
        r::append_editor_node(port,{1,2,3},normal,{1,0.65,0.12});
        check(port.cylinders.size()==2&&port.boxes.empty(),"face port symbol");
        for(const auto& p:port.cylinders){
            const Vec3 length_axis{p.model[4],p.model[5],p.model[6]};
            check(dot(length_axis,normal)>0&&norm(cross(length_axis,normal))<1e-7,"port faces outward");
        }
    }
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
    check(wb->load(*bytes)&&wb->command("play")!="OK PLAY"&&wb->editing(),"explicit preview restriction");
    check(wb->command("element_list").find("\n3\t1\tSpring\t1\t2\t0")!=std::string::npos,"list links by typed ID");
    check(wb->command("element_select","[3,1]")=="Selected #1","select spring");
    check(wb->command("editor_inspect").starts_with("INSPECTOR1\nFLEX\t1\t1\t16\tSpring"),"editable flex inspector");
    const auto original=wb->design();
    const auto legacy=wb->advance(std::chrono::nanoseconds(0),{});
    wb->set_detailed_models(true);
    const auto detail=wb->advance(std::chrono::nanoseconds(0),{});
    check(legacy&&detail&&detail->batches.cylinders.size()==legacy->batches.cylinders.size()+10,"workbench detailed nodes and flex");
    check(wb->design()==original,"visual switch keeps design");
    wb->set_detailed_models(false);
    const auto restored=wb->advance(std::chrono::nanoseconds(0),{});
    check(restored&&restored->batches.boxes==legacy->batches.boxes&&restored->batches.cylinders==legacy->batches.cylinders,"editor legacy restored");
    const std::string update="[1,0,1,2,3.125,1234.56789,80,4000,8000,2,1500,100,5000,9000]";
    check(wb->command("flex_profile_checked",update)=="OK","update selected spring");
    check(wb->design().flex.front().rest==2&&wb->design().flex.front().stiffness==1500&&wb->design().flex.front().a==1&&wb->design().flex.front().b==2,"preserve endpoints");
    const auto updated=wb->design();
    check(wb->command("flex_profile_checked",update)=="Selection changed"&&wb->design()==updated,"reject stale original");
    check(wb->command("flex_profile_checked","[1,0,1,2,2,1500,100,5000,9000,2,0,100,5000,9000]")=="Invalid link limits or parameters"&&wb->design()==updated,"invalid update atomic");
    check(wb->command("undo")=="OK"&&wb->design()==original,"undo profile");
    check(wb->command("redo")=="OK"&&wb->design()==updated,"redo profile");
    check(wb->command("element_select","[3,2]")=="Selected #2"&&wb->command("flex_profile_checked",update)=="Selection changed","wrong selection rejected");
    std::cout<<"flex editor checks passed\n";
}
