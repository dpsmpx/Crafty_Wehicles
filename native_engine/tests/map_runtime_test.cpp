#include "play_session.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace maps=cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto map=maps::proving_ground();check(maps::valid(map),"official map");
    auto bytes=maps::encode(map);maps::Definition decoded;
    check(bytes&&maps::decode(*bytes,decoded)&&maps::encode(decoded)==bytes,"map roundtrip");
    auto invalid=map;invalid.objects.push_back(map.objects.front());check(!maps::valid(invalid),"duplicate ID");
    invalid=map;invalid.goals[0].body=999999;check(!maps::valid(invalid),"missing goal body");
    invalid=map;invalid.bridges[0].segments=33;check(!maps::valid(invalid),"bridge cap");
    check(!maps::decode("{\"format\":\"cv-map\",\"version\":1}",decoded)&&maps::encode(decoded)==bytes,"atomic invalid import");
    {
        auto flooded=map;flooded.water={{-16,16,-8,28,-1},{-8,16,0,28,-0.5}};
        auto wet_bytes=maps::encode(flooded);maps::Definition restored;
        check(wet_bytes&&wet_bytes->find("\"version\":6")!=std::string::npos&&maps::decode(*wet_bytes,restored)&&restored.water==flooded.water&&maps::encode(restored)==wet_bytes,"water map canonical roundtrip");
        auto g=maps::ground(restored);check(g&&g->water_at({-12,0,22})&&g->water_at({-12,0,22})->depth==1,"water map depth");
        auto bad=flooded;bad.water[1].x_min=-9;check(!maps::valid(bad)&&!maps::encode(bad),"overlapping water map rejected");
        auto bad_version=*wet_bytes;bad_version.replace(bad_version.find("\"version\":6"),11,"\"version\":5");
        check(!maps::decode(bad_version,restored)&&maps::encode(restored)==wet_bytes,"legacy tag cannot hide water");
        flooded.water.clear();check(maps::encode(flooded)==bytes,"dry map remains byte identical");
        auto dry_rules=map;dry_rules.rules={};dry_rules.water={{-8,16,0,28,-1}};
        auto optional_rules=maps::encode(dry_rules);
        check(optional_rules&&maps::decode(*optional_rules,restored)&&!restored.rules.enabled(),"v6 without mission rules");
    }
    auto demo=cv::play::Session::create();check(bool(demo),"demo");cv::frame::Design design;design.blocks=demo->vehicle().design();
    auto session=cv::play::Session::from_map(map,design);check(bool(session),"load official map");
    check(session->vehicle().world().body_count()==13,"vehicle plus props and deck");
    check(session->vehicle().world().ropes().size()==18&&session->vehicle().world().pins().size()==9,"two side cables");
    check(session->ground().sample({0,0,22}).height==-2,"valley");
    for(int i=0;i<120;++i)check(bool(session->advance(8333334ns,{})),"map simulation");
    for(const auto& [id,b]:session->vehicle().world().bodies()){(void)id;check(finite(b.pose().center),"finite map bodies");}
    maps::Definition simple;simple.goals={{0, demo->vehicle().body().pose().center,3,3,100,0.025}};
    maps::Mission m(simple);
    for(int i=0;i<3;++i)m.tick(demo->vehicle(),1.0/120);
    check(m.result()==maps::Result::success&&m.completed()==1,"dwell success");
    simple.goals[0].center={100,0,100};simple.time_limit=0.015;
    maps::Mission timeout(simple);timeout.tick(demo->vehicle(),1.0/120);timeout.tick(demo->vehicle(),1.0/120);
    check(timeout.result()==maps::Result::timeout,"mission timeout");
    // Export only immutable placements, preserving a custom base map and its terrain.
    maps::Definition base_map;
    base_map.terrain.materials[0]=Surface::gravel;
    base_map.objects.push_back({{900000,PropKind::crate,{20,0.5,20},{0.5,0.5,0.5},30,{}},false,{}});
    const auto original=maps::encode(base_map);
    auto free=cv::play::Session::from_map(base_map,design);
    check(free&&free->sandbox_enabled(),"free map export setup");
    check(free->sandbox_command("sandbox_export")=="No temporary objects","empty export");
    check(free->sandbox_command("sandbox_export","bad")=="Invalid sandbox command","export payload rejected");
    check(free->sandbox_command("sandbox_spawn","crate:back:12:45")=="Temporary object placed","export crate");
    check(free->sandbox_command("sandbox_spawn","platform_lift:right:15:0")=="Temporary object placed","export lift");
    check(free->sandbox_command("sandbox_spawn","platform:left:15:0")=="Temporary object placed","export fixed");
    check(free->sandbox_command("sandbox_remove")=="Temporary object removed","removed item excluded");
    const auto exported=free->sandbox_command("sandbox_export");
    const std::string prefix="SANDBOX MAP JSON\n";
    check(exported.starts_with(prefix),"export envelope");
    maps::Definition layout;
    check(maps::decode(exported.substr(prefix.size()),layout)&&layout.objects.size()==3,"valid exported map");
    check(layout.objects[0].prop.id==900000&&layout.objects[1].prop.id==900001&&layout.objects[2].prop.id==900002,"original ID collision skipped");
    check(layout.terrain.materials==base_map.terrain.materials&&maps::encode(base_map)==original,"base map preserved");
    check(!layout.objects[1].fixed&&!layout.objects[1].motion&&layout.objects[2].motion&&!layout.objects[2].fixed,"dynamic and kinematic descriptors");
    check(layout.objects[2].motion->travel.y==2&&layout.objects[2].motion->period==8,"lift parameters");
    for(int i=0;i<120;++i)check(bool(free->advance(8333334ns,{})),"advance before re-export");
    check(free->sandbox_command("sandbox_export")==exported,"export independent of physics phase");
    auto restored=cv::play::Session::from_map(layout,design);
    check(restored&&restored->sandbox_enabled()&&restored->vehicle().world().moving_platform(900002)&&restored->sandbox_count()==0,"saved map playable");
    check(restored->sandbox_command("sandbox_clear")=="No temporary objects","saved objects now original");
    check(free->sandbox_command("sandbox_clear")=="Temporary objects cleared"&&free->sandbox_command("sandbox_export")=="No temporary objects","cleanup reflected in export");
    check(session->sandbox_command("sandbox_export")=="Sandbox tools unavailable in this mode","mission export protected");
    auto flat=cv::play::Session::create();check(bool(flat),"default layout");
    check(flat->sandbox_command("sandbox_spawn","crate:back:12:0")=="Temporary object placed","default placement");
    const auto flat_export=flat->sandbox_command("sandbox_export");
    maps::Definition flat_map;
    check(flat_export.starts_with(prefix)&&maps::decode(flat_export.substr(prefix.size()),flat_map)&&flat_map.objects.size()==1,"default export excludes demo fixtures");
    check(cv::play::Session::from_map(flat_map,design).has_value(),"default exported map playable");
    // The complete articulated deck is one temporary layout item.
    auto bridge_session=cv::play::Session::from_map(base_map,design);
    check(bool(bridge_session),"bridge sandbox setup");
    const auto& bw=bridge_session->vehicle().world();
    const auto initial_bodies=bw.body_count(),initial_pins=bw.pins().size(),initial_ropes=bw.ropes().size();
    check(bridge_session->sandbox_command("sandbox_spawn","bridge_short:back:18:0")=="Temporary object placed","live short bridge");
    check(bridge_session->sandbox_count()==1&&bw.body_count()==initial_bodies+4&&bw.pins().size()==initial_pins+5&&bw.ropes().size()==initial_ropes+10,"physical deck joints");
    check(bridge_session->sandbox_command("sandbox_spawn","bridge_long:back:18:0")=="Bridge needs clear level banks","overlapping bridge refused");
    check(bridge_session->sandbox_command("sandbox_spawn","bridge_long:left:20:90")=="Temporary object placed","live rotated long bridge");
    check(bridge_session->sandbox_count()==2&&bw.body_count()==initial_bodies+10,"two live decks");
    const auto bridge_export=bridge_session->sandbox_command("sandbox_export");
    maps::Definition bridge_map;
    check(bridge_export.starts_with(prefix)&&maps::decode(bridge_export.substr(prefix.size()),bridge_map)&&bridge_map.bridges.size()==2&&bridge_map.objects.size()==1,"bridge export");
    check(bridge_map.bridges[0].first_id==900001&&bridge_map.bridges[0].segments==4&&bridge_map.bridges[1].segments==6,"bridge contiguous identities");
    check(std::abs(norm(bridge_map.bridges[1].end-bridge_map.bridges[1].start)-12)<1e-8,"long span");
    check(cv::play::Session::from_map(bridge_map,design).has_value(),"bridge map playable");
    for(int i=0;i<120;++i)check(bool(bridge_session->advance(8333334ns,{})),"live bridge simulation");
    check(bridge_session->sandbox_command("sandbox_export")==bridge_export,"bridge layout immutable");
    check(bridge_session->sandbox_command("sandbox_remove")=="Temporary object removed"&&bw.body_count()==initial_bodies+4,"remove entire long deck");
    check(bridge_session->sandbox_command("sandbox_clear")=="Temporary objects cleared"&&bw.body_count()==initial_bodies&&bw.body(900000),"clear deck preserves base props");
    check(std::all_of(bw.pins().begin(),bw.pins().end(),[](const auto& p){return p.broken;})&&
          std::all_of(bw.ropes().begin(),bw.ropes().end(),[](const auto& r){return r.broken;}),"removed bridge constraints inactive");
    check(bridge_session->advance(8333334ns,{}).has_value(),"tick after bridge removal");
    std::cout<<"map and mission checks passed\n";
}
