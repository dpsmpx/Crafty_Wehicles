#include "lan_session.h"
#include "engineering_presets.h"
#include <thread>
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::net;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    FrameWriter writer;FrameReader reader;Bytes a{1,2,3},b{4,5};
    check(writer.push(a)&&writer.push(b),"frame queue");
    while(writer.pending()){
        const auto part=writer.front().first(1);
        check(reader.feed(part)&&writer.consume(1),"partial stream");
    }
    check(reader.pop()==a&&reader.pop()==b&&!reader.pop(),"frame reassembly");
    Bytes malformed{0,0,0,0};check(!reader.feed(malformed)&&reader.failed(),"zero length rejected");
    SocketRuntime sockets;check(sockets.ready(),"socket runtime");
    auto draft=cv::engineering::preset("rover");check(bool(draft),"draft");
    cv::maps::Definition map;
    auto server=LanHost::create(map,42);check(server&&server->port(),"loopback listener");
    auto client=LanClient::connect("127.0.0.1",*server->port(),*draft);
    auto second=LanClient::connect("127.0.0.1",*server->port(),*draft);
    check(client&&second,"two clients");
    for(int i=0;i<200;++i){
        check(client->poll()&&second->poll()&&server->tick(),"handshake pump");
        if(client->replica()&&client->replica()->current()&&second->replica()&&second->replica()->current())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->greeting()&&second->greeting()&&client->greeting()->epoch==42&&
          client->greeting()->player!=second->greeting()->player&&server->host().arena().vehicles().size()==2,"connection-bound IDs");
    check(client->replica()&&client->replica()->current()&&client->replica()->current()->scene.instances.size()==34,"real snapshot");
    for(int i=0;i<120;++i){
        if(i%6==0)check(client->input({0.7,0,false})&&second->input({0,0,true}),"drive frames");
        check(client->poll()&&second->poll()&&server->tick(),"shared host tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto id=client->greeting()->player;
    check(server->host().arena().vehicle(id)->body().pose().center.z>-12,"authoritative motion");
    second->close();
    for(int i=0;i<100&&server->host().arena().vehicles().size()!=1;++i){
        check(client->poll()&&server->tick(),"disconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(server->host().arena().vehicles().size()==1&&server->host().arena().vehicle(id),"disconnect cleanup");
    auto replacement=LanClient::connect("127.0.0.1",*server->port(),*draft);check(bool(replacement),"reconnect");
    for(int i=0;i<200&&!replacement->greeting();++i){
        check(replacement->poll()&&client->poll()&&server->tick(),"reconnect pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(replacement->greeting()&&replacement->greeting()->player!=second->greeting()->player,"new connection ID");
    std::cout<<"bounded TCP frames and actual loopback LAN session passed\n";
}
