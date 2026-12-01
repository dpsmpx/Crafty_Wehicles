#include "lan_session.h"
#include "engineering_presets.h"
#include "lan_play.h"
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
    LinkTelemetry metric;const auto start=LinkTelemetry::Time{};
    using Ms=std::chrono::milliseconds;
    check(!metric.rtt()&&!metric.snapshot_age(start),"unmeasured telemetry");
    metric.echo(start,start+Ms(20));metric.echo(start,start+Ms(36));
    check(metric.samples()==2&&metric.rtt()&&std::abs(*metric.rtt()-22)<0.001&&
          metric.jitter()&&std::abs(*metric.jitter()-2)<0.001,"deterministic RTT and jitter");
    metric.timeout();check(metric.timeouts()==1,"probe timeout");
    metric.snapshot(6,start);metric.snapshot(12,start+Ms(50));metric.snapshot(24,start+Ms(165));
    check(metric.snapshot_samples()==3&&metric.gap_events()==1&&metric.arrival_variation()&&
          std::abs(*metric.arrival_variation()-1.875)<0.001&&metric.snapshot_age(start+Ms(175))==10,"snapshot arrival metrics");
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
    const double initial_z=server->host().arena().vehicle(client->greeting()->player)->body().pose().center.z;
    for(int i=0;i<120;++i){
        if(i%6==0)check(client->input({0.7,0,false})&&second->input({0,0,true}),"drive frames");
        check(client->poll()&&second->poll()&&server->tick(),"shared host tick");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->telemetry().samples()>0&&client->telemetry().rtt()&&client->telemetry().snapshot_samples()>1,"actual TCP echo and snapshot telemetry");
    const auto id=client->greeting()->player;
    check(server->host().arena().vehicle(id)->body().pose().center.z>initial_z+0.01,"authoritative motion");
    check(client->equipment(EquipmentAction::attach,99999),"valid unavailable command");
    for(int i=0;i<100&&!client->receipt();++i){
        check(client->poll()&&second->poll()&&server->tick(),"receipt pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(client->receipt()&&!client->receipt()->accepted&&client->open()&&client->modules(),"refused command retains connection");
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
    auto hosted=cv::play::LanPlay::host(*draft,0);check(bool(hosted),"play host");
    auto guest=cv::play::LanPlay::join(*draft,"127.0.0.1",hosted->port());check(bool(guest),"play guest");
    for(int i=0;i<200;++i){
        auto host_frame=hosted->advance(std::chrono::nanoseconds(8333334),{}),guest_frame=guest->advance(std::chrono::nanoseconds(8333334),{});
        check(host_frame&&guest_frame&&guest_frame->ticks==0,"host-only physics");
        if(hosted->connected()&&guest->connected()&&guest->shapes()==38)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(hosted->connected()&&guest->connected()&&guest->terrain_ready()&&hosted->player()!=guest->player(),"play handshake");
    check(guest->shapes()>=34,"shared render replica");
    guest->suspend();check(!guest->connected()&&std::string_view(guest->status())=="disconnected","lifecycle close");
    hosted->suspend();check(!hosted->connected(),"host close");
    auto coop_map=cv::play::convoy_yard();
    auto coop=LanHost::create(coop_map,99,"127.0.0.1",0,true);check(coop&&coop->port(),"cooperative room");
    auto co1=LanClient::connect("127.0.0.1",*coop->port(),*draft);
    auto co2=LanClient::connect("127.0.0.1",*coop->port(),*draft);
    check(co1&&co2,"cooperative clients");
    for(int i=0;i<200;++i){
        check(co1->poll()&&co2->poll()&&coop->tick(),"cooperative pump");
        if(co1->cargo()&&co2->cargo())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(co1->cargo()&&co2->cargo()&&co1->cargo()->total==3&&co2->cargo()->total==3&&
        co1->cargo()->completed==0&&co2->cargo()->completed==0,"shared server progress");
    check(!LanHost::create(map,100,"127.0.0.1",0,true),"reject empty cooperative contract");
    check(co1->roster()&&co2->roster()&&co1->roster()->cooperative&&co1->roster()->players==co2->roster()->players,"co-op roster");
    auto custom=cv::play::match_yard();custom.spawn={5,1,5};
    auto limited=LanHost::create(custom,101,"127.0.0.1",0,false,1,true);
    check(limited&&limited->port()&&limited->capacity()==1,"configured room");
    check(!LanHost::create(custom,102,"127.0.0.1",0,false,0,true),"invalid capacity");
    auto first=LanClient::connect("127.0.0.1",*limited->port(),*draft);check(bool(first),"first room participant");
    for(int i=0;i<200;++i){
        check(first->poll()&&limited->tick(),"custom room pump");
        if(first->roster())break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(first->roster()&&first->roster()->capacity==1&&first->roster()->players.size()==1&&
        first->greeting()->map.spawn.x==5,"map and capacity replicated");
    check(std::abs(limited->host().arena().vehicle(first->greeting()->player)->body().pose().center.x-5)<3,"authored spawn used");
    auto excess=LanClient::connect("127.0.0.1",*limited->port(),*draft);check(bool(excess),"extra socket");
    for(int i=0;i<200&&excess->open();++i){
        excess->poll();check(first->poll()&&limited->tick(),"room refusal pump");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(!excess->open()&&!excess->greeting()&&limited->host().arena().vehicles().size()==1,"server enforces capacity");
    auto query=discovery_query(123);check(query.size()==32&&decode_discovery(query,false)&&!decode_discovery(query,true),"fixed discovery request");
    auto reply=discovery_reply(DiscoveryInfo{123,101,*limited->port(),1,1,false});
    check(reply&&reply->size()==query.size()&&decode_discovery(*reply,true)&&!decode_discovery(*reply,false),"equal-size discovery response");
    check(!discovery_reply(DiscoveryInfo{123,101,27851,2,1,false}),"invalid occupancy");
    query[4]=0;check(!decode_discovery(query,false),"wrong protocol");
    reply->push_back(0);check(!decode_discovery(*reply,true),"oversized response");
    check(!limited->discovery_endpoint()&&limited->enable_discovery("127.0.0.1",0)&&limited->discovery_endpoint(),"opt-in discovery socket");
    auto probe=DiscoveryProbe::create(456);check(bool(probe),"discovery probe");
    check(probe->query("127.0.0.1",*limited->discovery_endpoint()),"send actual UDP query");
    for(int i=0;i<60&&probe->rooms().empty();++i){
        check(first->poll()&&limited->tick(),"discovery pump");
        probe->poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(probe->rooms().size()==1&&probe->rooms()[0].ip=="127.0.0.1"&&probe->rooms()[0].info.tcp_port==*limited->port()&&
          probe->rooms()[0].info.players==1&&probe->rooms()[0].info.capacity==1,"actual discovery of full room");
    check(probe->query("127.0.0.1",*limited->discovery_endpoint()),"repeat query");
    for(int i=0;i<10;++i){check(first->poll()&&limited->tick(),"duplicate pump");probe->poll();}
    check(probe->rooms().size()==1,"endpoint deduplication");
    std::cout<<"bounded TCP frames, loopback and LAN play passed\n";
}
