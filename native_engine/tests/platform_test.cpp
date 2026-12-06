#include "workbench.h"
#include "arena.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace maps=cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    constexpr double dt=1.0/120;
    World w;
    check(w.add_platform(1000,{0,0.5,0},{3,0.5,3},{},{{2,0,0},8}),"platform");
    check(!w.add_platform(1001,{0,0,0},{1,1,1},{},{{10,0,0},2}),"speed bound");
    check(!w.body(1000)&&w.kinematic_velocity(1000).has_value(),"infinite mass obstacle");
    check(!w.set_kinematic_velocity(1000,{1,0,0}),"path owns velocity");
    const auto path=w.platform_path_bounds(1000);
    check(path&&path->low.x==-3&&path->high.x==5&&!w.platform_path_bounds(999),"complete path envelope");
    check(cv::play::sandbox_platform_ground(Ground{},{0,0,0},{1,0.5,1},{},{4,0,0})==0.0,"level ground");
    auto field=Heightfield::create(3,3,0,0,1,{0,0,0,0,1,0,0,0,0});
    check(bool(field),"terrain fixture");
    Ground uneven;uneven.field=std::make_shared<Heightfield>(*field);
    check(!cv::play::sandbox_platform_ground(uneven,{-2,0,1},{0.5,0.5,0.5},{},{4,0,0}),"interior terrain peak blocks path");
    check(!cv::play::sandbox_platform_ground(Ground{},{999,0,0},{1,0.5,1},{},{4,0,0}),"path beyond map bounds");
    auto box=Body::box({0,1.5,0},{0.5,0.5,0.5},20);check(box&&w.add_body(1,std::move(*box)),"cargo");
    Ground g;
    for(int i=0;i<480;++i)check(bool(w.step(dt,{0,-9.81,0},&g)),"carry");
    check(std::abs(w.obstacles().at(1000).center.x-2)<1e-8,"trajectory midpoint");
    const auto midpoint_path=w.platform_path_bounds(1000);
    check(midpoint_path&&midpoint_path->low.x==path->low.x&&midpoint_path->high.x==path->high.x,"envelope phase invariant");
    check(w.body(1)->pose().center.x>1&&w.body(1)->pose().center.y>1.2,"friction carries cargo");
    auto hit=dynamic_wheel_contact(w,g,{2,2,2},{0,1,0},0.49,2,{1000});
    check(hit&&hit->dynamic_body==0&&hit->hit.point.y>0.9,"moving wheel support");
    for(int i=0;i<480;++i)check(bool(w.step(dt,{0,-9.81,0},&g)),"return");
    check(std::abs(w.obstacles().at(1000).center.x)<1e-8,"periodic return");
    check(w.remove_obstacle(1000)&&!w.moving_platform(1000)&&!w.platform_path_bounds(1000)&&w.step(dt),"remove path");
    auto map=maps::moving_yard();check(maps::valid(map),"official yard");
    auto bytes=maps::encode(map);maps::Definition decoded;
    check(bytes&&bytes->find("\"version\":3")!=std::string::npos&&maps::decode(*bytes,decoded)&&maps::encode(decoded)==bytes,"v3 roundtrip");
    auto bad=map;bad.objects[0].fixed=true;check(!maps::valid(bad),"fixed plus path");
    bad=map;bad.objects[0].motion->period=0;check(!maps::valid(bad),"zero period");
    auto demo=cv::engineering::preset("rover");check(bool(demo),"rover");
    auto arena=Arena::create(map);check(arena&&arena->spawn(1,*demo,{0,1,0}),"arena");
    auto session=cv::play::Session::from_map(map,*demo);check(bool(session),"session");
    for(int i=0;i<120;++i)check(arena->step()&&session->advance(8333334ns,{}),"shared and solo tick");
    check(norm(arena->world().obstacles().at(1000).center-session->vehicle().world().obstacles().at(1000).center)<1e-8,"same path");
    maps::Editor ed;check(ed.replace(map)&&ed.moving_platform({6,0,0},{{0,2,0},10}),"editor");
    check(ed.undo()&&ed.save()==bytes&&ed.redo(),"undo redo");
    std::cout<<"moving platform checks passed\n";
}
