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
    auto route=ConvoySession::create(*draft,true);
    check(route&&route->route()&&route->credits()==100&&route->mission()->total()==6,"service freight route");
    check(route->arena().world().body(1003)!=nullptr&&route->active_cargo()==1000,"two real cargo bodies");
    check(route->command("convoy_follow_one","1")=="Vehicle unavailable","cannot order manual cab");
    check(route->command("convoy_follow_one","2")=="Vehicle follows"&&route->following(2)&&!route->following(3),"individual follow");
    check(route->command("convoy_hold_one","2")=="Vehicle holds"&&!route->following(2),"individual hold");
    check(route->command("convoy_follow_one","3")=="Vehicle follows"&&route->select(3)&&!route->following(3),"manual selection clears follow");
    check(route->command("match_service")=="Stop on the green service pad with damaged attached parts"&&route->credits()==100,"invalid service no charge");
    check(route->select(2)&&route->command("winch_attach",std::to_string(*route->vehicle().first_winch()))=="Cargo attached","active cargo pickup");
    check(route->cargo_owner(1000)==2&&!route->cargo_owner(1003),"separate cargo custody");
    check(route->command("match_service")=="Release cargo before service"&&route->credits()==100,"loaded service blocked");
    check(route->command("convoy_status").starts_with("CONVOY STATUS\n"),"status");
    for(unsigned i=0;i<15;++i)check(route->tick({0,0,true}),"route tick");
    check(route->mission()->completed()==1&&route->active_cargo()==1000,"route initial pickup");
    check(route->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"route rendering");
    auto wb=cv::editor::Workbench::create();
    check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("convoy_start")=="OK PLAY"&&wb->convoy().has_value(),"workbench");
    const auto before=wb->design();
    check(wb->command("convoy_select","2")=="Controlling vehicle 2"&&wb->command("edit")=="OK EDIT"&&!wb->convoy()&&wb->design()==before,"draft preserved");
    check(wb->command("convoy_route")=="OK PLAY"&&wb->convoy()->route(),"route workbench");
    check(wb->command("edit")=="OK EDIT"&&wb->design()==before,"route draft preserved");
    std::cout<<"convoy shared cargo, switching and session checks passed\n";
}
