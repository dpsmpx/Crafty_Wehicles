#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::play;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto draft=cv::engineering::preset("rover");check(bool(draft),"draft");
    auto c=ConvoySession::create(*draft);check(c&&c->arena().vehicles().size()==3&&c->selected()==1&&!c->cargo_owner(),"convoy");
    const auto count=c->arena().world().body_count();
    check(c->command("convoy_select","4")=="Vehicle unavailable"&&c->selected()==1,"invalid switch");
    check(c->command("convoy_select","2")=="Controlling vehicle 2"&&c->vehicle().first_winch(),"tow switch");
    const auto id=*c->vehicle().first_winch();
    check(c->command("winch_attach",std::to_string(id))=="Cargo attached"&&c->cargo_owner()==2,"shared physical attachment");
    for(unsigned i=0;i<15;++i)check(c->tick({0,0,true}),"pickup tick");
    check(c->mission()->completed()==1&&c->arena().world().body_count()==count,"pickup objective");
    check(c->select(1)&&c->cargo_owner()==2,"switch keeps cargo");
    check(c->command("convoy_follow")=="Unselected vehicles follow"&&c->following(),"follow");
    check(c->tick({0,0,true})&&c->cargo_owner()==2,"follower holds attached load");
    check(c->command("convoy_hold")=="Unselected vehicles hold"&&!c->following(),"hold");
    check(c->select(2)&&c->command("winch_release",std::to_string(id))=="Cargo released"&&!c->cargo_owner()&&
          c->vehicle().cargo_free(ConvoySession::cargo_id),"release shared cargo");
    check(c->select(3)&&c->vehicle().gripper_ids().size()==1,"carrier switch");
    auto frame=c->advance(std::chrono::nanoseconds(8333334),{});check(frame&&frame->ticks==1,"convoy render");
    auto fresh=ConvoySession::create(*draft);check(fresh&&fresh->mission()->completed()==0&&!fresh->cargo_owner(),"restart");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("convoy_start")=="OK PLAY"&&wb->convoy().has_value(),"workbench");
    const auto before=wb->design();
    check(wb->command("convoy_select","2")=="Controlling vehicle 2"&&wb->command("edit")=="OK EDIT"&&!wb->convoy()&&wb->design()==before,"draft preserved");
    std::cout<<"convoy shared cargo, switching and session checks passed\n";
}
