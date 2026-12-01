#include "net_protocol.h"
#include "play_session.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
namespace n=cv::net;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design d;d.blocks=demo->vehicle().design();
    auto arena=Arena::create();check(bool(arena),"arena");n::Host h(std::move(*arena),55);
    check(h.join(1,d,{-5,1,0})&&h.join(2,d,{5,1,0}),"two peers");
    auto s=h.snapshot();n::Replica replica(55);check(s&&replica.receive(*s),"initial snapshot");
    check(replica.current()->scene.instances.size()==34,"two vehicles without duplicate shapes");
    auto packet=n::encode(n::Input{55,1,0,{0.8,0.2,false}});
    check(packet&&h.receive(1,*packet)&&!h.receive(1,*packet)&&!h.receive(3,*packet),"command and replay");
    auto bad=*packet;bad.push_back(0);check(!h.receive(2,bad),"oversized input");
    bad=*packet;bad.back()=2;check(!h.receive(2,bad),"bad boolean");
    check(!n::encode(n::Input{55,1,0,{2,0,false}}),"range");
    auto future=n::encode(n::Input{55,2,1,{1,0,false}});check(future&&!h.receive(1,*future),"future rejected");
    for(int i=0;i<240;++i){
        if(i%20==0){auto cmd=n::encode(n::Input{55,std::uint64_t(i+2),h.tick(),{0.6,0,false}});check(cmd&&h.receive(1,*cmd),"fresh input");}
        check(h.step().has_value(),"host tick");
    }
    check(!h.receive(2,*packet),"stale input");
    auto next=h.snapshot();check(next&&replica.receive(*next)&&!replica.receive(*s),"ordered snapshots");
    check(replica.scene(0.5).instances.size()==34,"interpolation");
    auto truncated=*next;truncated.pop_back();check(!n::decode_snapshot(truncated),"truncated snapshot");
    auto wrong=*next;wrong[5]=56;check(!replica.receive(wrong),"wrong epoch");
    check(h.leave(2)&&h.step().has_value(),"disconnect");
    auto removed=h.snapshot();check(removed&&replica.receive(*removed)&&replica.scene().instances.size()==17,"removed replica");
    std::cout<<"network protocol checks passed\n";
}
