#include "lan_session.h"
#include "server_admin.h"
#include "convoy_session.h"
#include "match_journal.h"
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <thread>
namespace {
volatile std::sig_atomic_t stopped=0;
void stop(int){stopped=1;}
bool number(std::string_view text,std::uint64_t& value){
    auto r=std::from_chars(text.data(),text.data()+text.size(),value);
    return r.ec==std::errc{}&&r.ptr==text.data()+text.size();
}
std::optional<cv::maps::Definition> load_map(const std::string& path){
    std::ifstream in(path,std::ios::binary);if(!in)return std::nullopt;
    std::string bytes;std::array<char,4096> chunk{};
    while(in){
        in.read(chunk.data(),static_cast<std::streamsize>(chunk.size()));
        const auto n=static_cast<std::size_t>(in.gcount());
        if(n>cv::json::max_bytes-bytes.size())return std::nullopt;
        bytes.append(chunk.data(),n);
    }
    cv::maps::Definition d;
    if(in.bad()||!cv::maps::decode(bytes,d))return std::nullopt;
    return d;
}
}
int main(int argc,char** argv){
    std::string bind="127.0.0.1",map_path,history_path,admin_path;
    std::uint64_t port=27851,limit=0,capacity=8,grace=30;
    bool cooperative=false,discover=false,highland=false;
    auto competition=cv::net::Competition::none;
    for(int i=1;i<argc;++i){
        std::string_view option=argv[i];
        if(option=="--help"){
            std::cout<<"Crafty Vehicles LAN server\nUsage: cv_lan_server [--bind IPv4] [--port 0..65535] [--map file.json] [--coop | --duel | --teams | --service-duel | --race | --capture | --slalom] [--highland (duel/teams/capture only)] [--discover] [--players 1..8] [--grace-seconds 0..30] [--history file.jsonl] [--admin-file path] [--ticks count]\n"
                <<"Admin file: epoch serial build-allow ID / build-deny ID (0 = all), build-clear; sandbox only.\n"
                <<"History: up to four 1 MiB append-only segments (base, .1, .2, .3); archive offline when full. No automatic deletion.\n"
                <<"Default bind is loopback. Explicit LAN bind is for trusted peers only; TLS 1.3; open rooms lack authentication, set CV_ROOM_CODE to a random 64-hex key.\n";
            return 0;
        }
        if(option=="--coop"){cooperative=true;continue;}
        if(option=="--duel"||option=="--teams"||option=="--service-duel"||option=="--race"||option=="--capture"||option=="--slalom"){
            if(competition!=cv::net::Competition::none){std::cerr<<"Choose one match mode\n";return 2;}
            competition=option=="--duel"?cv::net::Competition::duel:option=="--teams"?cv::net::Competition::teams:option=="--race"?cv::net::Competition::race:option=="--capture"?cv::net::Competition::capture:option=="--slalom"?cv::net::Competition::slalom:cv::net::Competition::service_duel;continue;
        }
        if(option=="--highland"){highland=true;continue;}
        if(option=="--discover"){discover=true;continue;}
        if(i+1>=argc){std::cerr<<"Missing option argument\n";return 2;}
        const std::string_view value=argv[++i];
        if(option=="--bind")bind=value;
        else if(option=="--map")map_path=value;
        else if(option=="--history")history_path=value;
        else if(option=="--admin-file")admin_path=value;
        else if(option=="--grace-seconds"){
            if(!number(value,grace)||grace>30){std::cerr<<"Invalid grace period\n";return 2;}
        }
        else if(option=="--port"){
            if(!number(value,port)||port>65535){std::cerr<<"Invalid port\n";return 2;}
        }else if(option=="--players"){
            if(!number(value,capacity)||capacity<1||capacity>8){std::cerr<<"Invalid player limit\n";return 2;}
        }else if(option=="--ticks"){
            if(!number(value,limit)||limit==0||limit>72000000){std::cerr<<"Invalid tick limit\n";return 2;}
        }else{std::cerr<<"Unknown option\n";return 2;}
    }
    if(highland){
        if(cooperative||!map_path.empty()||(competition!=cv::net::Competition::duel&&competition!=cv::net::Competition::teams&&competition!=cv::net::Competition::capture)){
            std::cerr<<"Highland requires built-in duel, teams or capture\n";return 2;
        }
        if(competition==cv::net::Competition::capture)competition=cv::net::Competition::highland_capture;
    }
    if(competition!=cv::net::Competition::none){if(cooperative||!map_path.empty()){std::cerr<<"Match requires built-in arena and no co-op\n";return 2;}capacity=cv::net::match_capacity(competition);}
    auto map=map_path.empty()?std::optional<cv::maps::Definition>(highland?cv::play::highland_battlefield():cooperative?cv::play::convoy_yard():cv::play::match_yard()):load_map(map_path);
    if(!map){std::cerr<<"Invalid map\n";return 2;}
    cv::net::MatchJournal journal;
    if(!history_path.empty()){
        if(!admin_path.empty())for(unsigned i=0;i<cv::net::MatchJournal::segments;++i){
            const auto part=cv::net::MatchJournal::segment(history_path,i);
            std::error_code ec;
            const bool alias=std::filesystem::equivalent(part,admin_path,ec);
            if(alias||std::filesystem::absolute(part).lexically_normal()==std::filesystem::absolute(admin_path).lexically_normal()){
                std::cerr<<"History segments and admin file must differ\n";return 2;
            }
        }
        if(!journal.open(history_path)){std::cerr<<"Cannot open bounded history journal; preserve/export existing segments before repair\n";return 2;}
    }
    cv::net::LocalAdmin admin;bool admin_stop=false;std::uint32_t written_round=0;
    std::string room_code;
#ifdef _WIN32
    char* value=nullptr;std::size_t length=0;
    if(_dupenv_s(&value,&length,"CV_ROOM_CODE")==0&&value){room_code=value;std::free(value);}
#else
    if(const char* value=std::getenv("CV_ROOM_CODE"))room_code=value;
#endif
    if(!cv::net::valid_room_code(room_code)){std::cerr<<"Invalid CV_ROOM_CODE (64 hex characters)\n";return 2;}
    cv::net::SocketRuntime runtime;if(!runtime.ready()){std::cerr<<"Socket runtime unavailable\n";return 1;}
    std::random_device random;const auto epoch=(std::uint64_t(random())<<32)^std::uint64_t(random());
    auto server=cv::net::LanHost::create(*map,epoch?epoch:1,bind,static_cast<std::uint16_t>(port),cooperative,static_cast<unsigned>(capacity),!map_path.empty(),competition,grace*120,room_code,highland);
    if(!server||!server->port()){std::cerr<<"Could not open LAN listener or invalid cooperative cargo contract\n";return 1;}
    server->enable_dedicated_build_admin();
    if(discover&&!server->enable_discovery(bind))std::cerr<<"UDP discovery unavailable; direct TCP connection remains available\n";
    std::signal(SIGINT,stop);std::signal(SIGTERM,stop);
    std::cout<<"Listening on "<<bind<<":"<<*server->port()<<(highland?" | Highland battlefield":"")<<" | 120 Hz | epoch "<<server->epoch()<<" | trusted LAN only | discovery "<<(server->discovery_endpoint()?"on":"off")<<std::endl;
    cv::core::FixedStep clock;
    auto last=std::chrono::steady_clock::now();
    std::uint64_t reported=0,over_budget_ticks=0;
    double lifetime_max_ms=0;
    auto admin_due=last;
    while(!stopped&&!admin_stop&&(!limit||server->host().tick()<limit)){
        const auto now=std::chrono::steady_clock::now();
        if(!admin_path.empty()&&now>=admin_due){
            admin_due=now+std::chrono::milliseconds(250);
            std::ifstream in(admin_path,std::ios::binary);
            if(in){
                std::array<char,257> data{};in.read(data.data(),static_cast<std::streamsize>(data.size()));
                if(!in.bad()&&in.gcount()<=256){
                    auto command=cv::net::parse_admin(std::string_view(data.data(),static_cast<std::size_t>(in.gcount())));
                    if(command)if(auto applied=admin.apply(*server,*command,admin_stop)){
                        std::cout<<"Admin "<<command->serial<<" | "<<(*applied?"ok":"refused")<<" | players "<<server->host().arena().vehicles().size()
                                 <<" | reserved "<<server->reserved()<<" | locked "<<server->admission_locked()<<" | round "<<server->round()<<std::endl;
                    }
                }
            }
        }
        if(admin_stop)break;
        const auto n=clock.advance(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last));last=now;
        for(unsigned i=0;i<n&&!stopped&&(!limit||server->host().tick()<limit);++i){
            const auto tick_begin=std::chrono::steady_clock::now();
            if(!server->tick()){std::cerr<<"Host simulation failed\n";return 1;}
            if(journal.enabled())for(const auto& record:server->history())if(record.round>written_round){
                if(!journal.append(record)){std::cerr<<"History journal full or write failed; stopping server, export/archive segments before restart\n";return 1;}
                written_round=record.round;
            }
            const double tick_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-tick_begin).count();
            lifetime_max_ms=std::max(lifetime_max_ms,tick_ms);if(tick_ms>1000.0/120.0)++over_budget_ticks;
        }
        if(server->host().tick()-reported>=120){
            reported=server->host().tick();
            std::cout<<"tick "<<reported<<" | players "<<server->host().arena().vehicles().size()<<"/"<<server->capacity()
                     <<" | connections "<<server->connections()<<" | dropped "<<clock.dropped_ticks()<<" | lifetime tick max "<<lifetime_max_ms<<" ms | over budget "<<over_budget_ticks;
            std::cout<<" | peak TX "<<server->peak_pending()<<" B | superseded snapshots "<<server->replaced_snapshots()<<" | slow disconnects "<<server->slow_disconnects();
            std::cout<<" | keyframes "<<server->keyframes()<<" | deltas "<<server->deltas()<<" | full "<<server->full_frames()<<" | state "<<server->state_bytes()<<"/"<<server->full_equivalent_bytes()<<" B | resync "<<server->resyncs()<<" | throttled "<<server->throttled_peers()<<" | state skips "<<server->adaptive_skips()<<" | deferrals "<<server->deferred_frames();
            std::cout<<" | TLS wire TX/RX "<<server->wire_tx()<<"/"<<server->wire_rx()<<" B | code "<<server->code_required()<<" | refused "<<server->refused_joins()<<" | socket rejects "<<server->refused_sockets()<<" | reserved "<<server->reserved()<<" | locked "<<server->admission_locked()<<" | history "<<server->history().size();
            if(competition!=cv::net::Competition::none)std::cout<<" | "<<cv::net::competition_name(competition)<<" phase "<<static_cast<unsigned>(server->match_phase())<<" | elapsed "<<server->match_elapsed();
            if(cv::net::is_race(competition))for(const auto& member:server->match_members())std::cout<<" | #"<<member.id<<" gates "<<member.checkpoints<<"/"<<cv::net::gate_count(competition)<<" finish "<<member.finish_tick;
            if(cv::net::is_capture(competition)){const auto& score=server->capture_state();std::cout<<" | control "<<score.first<<":"<<score.second<<" / "<<cv::net::capture_target<<" | occupancy "<<score.occupancy;}
            if(server->cargo())std::cout<<" | cargo "<<server->cargo()->completed()<<"/"<<server->cargo()->total()<<" | result "<<static_cast<unsigned>(server->cargo()->result());
            std::cout<<" | journal "<<journal.bytes()<<" B | segments "<<journal.segment_count()<<"\n"<<server->diagnostic_text()<<std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::cout<<"Stopped at tick "<<server->host().tick()<<'\n';return 0;
}
