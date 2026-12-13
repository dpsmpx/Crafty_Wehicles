#pragma once
#include "map_json.h"
#include "expedition_maps.h"
#include <cstdint>
#include <array>
#include <iterator>
#include <mutex>
namespace cv::engineering {
using namespace cv::physics;
inline maps::Definition yard(bool lift){
    maps::Definition d;
    auto& t=d.terrain;t.nx=17;t.nz=25;t.x=-16;t.z=-16;t.spacing=2;
    t.heights.assign(t.nx*t.nz,0);t.materials.assign((t.nx-1)*(t.nz-1),Surface::asphalt);
    const Vec3 origin=lift?Vec3{-1,3,2.4}:Vec3{0,0.5,-5};
    const Vec3 destination=lift?Vec3{-1,0.5,12}:Vec3{0,0.5,14};
    d.objects.push_back({{1000,PropKind::crate,origin,{0.5,0.5,0.5},20,{}},false});
    if(lift)d.objects.push_back({{1001,PropKind::platform,{-1,2.25,2.4},{0.6,0.25,0.6},100,{}},true});
    d.objects.push_back({{1002,PropKind::barrel,{6,0.7,6},{0.5,0.7,0.5},35,{}},false});
    d.goals={{1000,origin,2,1.5,2,0.1,maps::CargoCondition::attached},
             {1000,destination,3,3,2,0.25,maps::CargoCondition::attached},
             {1000,destination,3,1,0.5,1.0,maps::CargoCondition::released}};
    d.time_limit=240;d.rules={64,4000,0.6,90,150};return d;
}
inline maps::Definition pulse_yard(){
    maps::Definition d;
    auto& t=d.terrain;t.nx=17;t.nz=25;t.x=-16;t.z=-16;t.spacing=2;
    t.heights.assign(t.nx*t.nz,0);t.materials.assign((t.nx-1)*(t.nz-1),Surface::asphalt);
    for(int i=0;i<5;++i){
        const double x=double((i-2)*4);
        const auto id=static_cast<BodyId>(1000+i);
        d.objects.push_back({{id,PropKind::crate,{x,1.5,10},{0.7,1.5,0.7},20,{}},true});
        d.targets.push_back({id,50,100});
    }
    d.objects.push_back({{1100,PropKind::platform,{5,1.5,6},{1.5,1.5,0.25},100,{}},true});
    d.time_limit=180;return d;
}
// Offline checkpoint time trials use the same physical mission evaluator.
// They are not network gate races and do not grant any multiplayer rewards.
inline std::optional<maps::Definition> race_trial(std::string_view key){
    if(key=="dune_rally"||key=="desert_circuit")return expedition_map(key);
    maps::Definition d;
    auto& t=d.terrain;t.nx=25;t.nz=33;t.x=-24;t.z=-16;t.spacing=2;
    t.heights.assign(t.nx*t.nz,0);t.materials.assign((t.nx-1)*(t.nz-1),Surface::asphalt);
    if(key=="sprint"){
        d.goals={{0,{0,1,7},3,3,100,0},{0,{0,1,17},3,3,100,0},{0,{0,1,30},3,3,100,0}};
        d.time_limit=90;d.rules={64,4000,0.65,20,45};
    }else if(key=="slalom"){
        d.goals={{0,{-5,1,7},3,3,100,0},{0,{5,1,15},3,3,100,0},
                 {0,{-5,1,23},3,3,100,0},{0,{5,1,31},3,3,100,0},{0,{0,1,40},3,3,100,0}};
        d.time_limit=120;d.rules={64,4000,0.7,40,75};
    }else if(key=="endurance"){
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto world_z=t.z+t.spacing*z;
            t.materials[z*(t.nx-1)+x]=world_z<8?Surface::asphalt:world_z<20?Surface::gravel:world_z<32?Surface::mud:Surface::ice;
        }
        d.goals={{0,{0,1,8},3,3,100,0},{0,{-5,1,16},3,3,100,0},{0,{5,1,24},3,3,100,0},
                 {0,{-5,1,32},3,3,100,0},{0,{0,1,43},3,3,100,0}};
        d.time_limit=150;d.rules={48,3500,0.85,50,100};
    }else return std::nullopt;
    if(!maps::valid(d))return std::nullopt;
    return d;
}
// Optional career challenges use the same declarative map and admission
// path as ordinary missions. No changes to part power or PvP budgets.
inline std::optional<maps::Definition> career_challenge(std::string_view key){
    maps::Definition d;
    if(key=="engineering"){
        d=maps::proving_ground();d.time_limit=120;
        d.rules={64,4000,0.85,60,90};
    }else if(key=="freight"){
        d=yard(true);d.time_limit=180;d.rules={64,4000,0.8,75,120};
    }else if(key=="engineering_precision"){
        auto& t=d.terrain;t.nx=25;t.nz=33;t.x=-24;t.z=-16;t.spacing=2;
        t.heights.assign(t.nx*t.nz,0);t.materials.assign((t.nx-1)*(t.nz-1),Surface::asphalt);
        // Three tight approaches and a full stop. Physical barriers delimit the bay.
        d.objects.push_back({{1000,PropKind::container,{-6,1,18},{1,1,3},100,{}},true});
        d.objects.push_back({{1001,PropKind::container,{6,1,18},{1,1,3},100,{}},true});
        d.goals={{0,{-4,1,6},2.5,3,100,0},{0,{4,1,12},2.5,3,100,0},
                 {0,{0,1,20},2.5,3,0.5,2}};
        d.time_limit=150;d.rules={64,4000,0.9,55,100};
    }else if(key=="freight_precision"){
        d=yard(false);
        // A longer, mixed-grip towing approach, then an exact release dwell.
        auto& t=d.terrain;
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto world_z=t.z+t.spacing*z;
            t.materials[z*(t.nx-1)+x]=world_z<0?Surface::asphalt:world_z<12?Surface::gravel:Surface::mud;
        }
        d.goals[1].center={0,0.5,23};d.goals[1].radius=2.5;
        d.goals[2].center={0,0.5,23};d.goals[2].radius=2;d.goals[2].dwell=2;
        d.time_limit=240;d.rules={64,4000,0.85,100,180};
    }else if(key=="training_precision"){
        d=pulse_yard();d.time_limit=150;
        for(auto& target:d.targets){target.health=100;target.points=200;}
        // A second cover panel introduces an alternate firing position.
        d.objects.push_back({{1101,PropKind::platform,{-5,1.5,6},{1.5,1.5,0.25},100,{}},true});
    }else if(key=="racing"){
        return race_trial("endurance");
    }else if(key=="training"){
        d=pulse_yard();d.time_limit=120;
        for(auto& t:d.targets){t.health=75;t.points=150;}
    }else return std::nullopt;
    if(!maps::valid(d))return std::nullopt;
    return d;
}
// Standalone contracts remain editable and use the same validated schema
// and authoritative mission evaluator as user-authored maps.
inline std::optional<maps::Definition> contract(std::string_view key){
    if(key=="forest_course"||key=="forest_range"||key=="forest_patrol"||key=="crossing_basin"||key=="crossing_trial"||key=="quarry_terraces"||key=="quarry_haul"||key=="desert_basin"||key=="alpine_pass"||key=="alpine_ascent"||key=="river_valley"||key=="river_valley_freight"||key=="boulder_yard"||key=="rock_pass"||key=="woodland_trail"||key=="forest_expedition"||key=="water_proving_ground"||key=="highland_basin"||key=="ridge_expedition"||key=="ravine_freight"||key=="quarry_range"||key=="combined_outpost")return expedition_map(key);
    maps::Definition d;
    auto& t=d.terrain;t.nx=25;t.nz=33;t.x=-24;t.z=-16;t.spacing=2;
    t.heights.assign(t.nx*t.nz,0);t.materials.assign((t.nx-1)*(t.nz-1),Surface::asphalt);
    if(key=="mixed_surface"){
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto world_z=t.z+t.spacing*z;
            t.materials[z*(t.nx-1)+x]=world_z<8?Surface::asphalt:world_z<18?Surface::gravel:world_z<28?Surface::mud:world_z<38?Surface::ice:Surface::grass;
        }
        // Broad low rise across the route, no discontinuous height steps.
        for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x){
            const auto world_z=t.z+t.spacing*z;
            t.heights[z*t.nx+x]=std::max(0.0,1.5-std::abs(world_z-14)*0.15);
        }
        d.goals={{0,{0,1,6},4,3,100,0},{0,{0,2.5,14},4,3,100,0},
                 {0,{0,1,24},4,3,100,0},{0,{0,1,34},4,3,100,0},{0,{0,1,44},4,3,1,1}};
        d.time_limit=180;d.rules={64,4000,0.8,70,120};
    }else if(key=="parking"){
        for(int z:{10,18})for(int x:{-6,6})
            d.objects.push_back({{static_cast<BodyId>(1000+d.objects.size()),PropKind::container,{double(x),1,double(z)},{1,1,2},100,{}},true});
        d.goals={{0,{-3,1,6},2.5,3,100,0},{0,{3,1,14},2.5,3,100,0},
                 {0,{0,1,24},2,3,0.5,2}};
        d.time_limit=120;d.rules={48,3500,0.9,45,80};
    }else if(key=="ridge_crossing"){
        // A broad uneven ridge with staggered summits and two different
        // approaches; no fixed vehicle design or artificial traction aid.
        for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x){
            const auto wx=t.x+t.spacing*x,wz=t.z+t.spacing*z;
            const auto first=std::max(0.0,2.4-0.24*std::abs(wz-14)-0.08*std::abs(wx+4));
            const auto second=std::max(0.0,1.8-0.20*std::abs(wz-30)-0.08*std::abs(wx-4));
            t.heights[z*t.nx+x]=std::max(first,second);
        }
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto wz=t.z+t.spacing*z;
            t.materials[z*(t.nx-1)+x]=wz<6?Surface::asphalt:wz<24?Surface::gravel:wz<38?Surface::grass:Surface::asphalt;
        }
        d.goals={{0,{0,1,5},3,2,4,0},{0,{-4,3.4,14},2.5,2,3,0.5},
                 {0,{4,2.8,30},2.5,2,3,0.5},{0,{0,1,44},2.5,2,0.6,2}};
        d.time_limit=180;d.rules={64,4000,0.85,75,125};
    }else if(key=="switchback_yard"){
        // Alternating physical barriers leave a wide passage at opposite
        // ends. Checkpoints require both turns and a return to the start.
        d.objects={{{1000,PropKind::container,{-4,1,12},{8,1,0.75},100,{}},true},
                   {{1001,PropKind::container,{4,1,24},{8,1,0.75},100,{}},true},
                   {{1002,PropKind::container,{-4,1,36},{8,1,0.75},100,{}},true}};
        d.goals={{0,{8,1,12},2.5,2,3,0},{0,{-8,1,24},2.5,2,3,0},
                 {0,{8,1,36},2.5,2,3,0},{0,{0,1,43},2.5,2,0.8,1},
                 {0,{8,1,36},2.5,2,3,0},{0,{-8,1,24},2.5,2,3,0},
                 {0,{8,1,12},2.5,2,3,0},{0,{0,1,0},2,2,0.5,2}};
        d.time_limit=300;d.rules={64,4000,0.9,120,210};
    }else if(key=="two_cargo"){
        const std::array<Vec3,2> origins{{{0,0.5,-5},{10,0.5,4}}};
        const std::array<Vec3,2> destinations{{{-7,0.5,20},{7,0.5,20}}};
        for(unsigned i=0;i<2;++i){
            const BodyId id=1000+i;
            d.objects.push_back({{id,PropKind::crate,origins[i],{0.5,0.5,0.5},20+10.0*i,{}},false});
            d.goals.push_back({id,origins[i],2,1.5,2,0.1,maps::CargoCondition::attached});
            d.goals.push_back({id,destinations[i],3,3,2,0.25,maps::CargoCondition::attached});
            d.goals.push_back({id,destinations[i],3,1,0.5,1,maps::CargoCondition::released});
        }
        d.time_limit=360;d.rules={64,4000,0.7,150,240};
    }else if(key=="hill_haul"){
        // A broad graded freight corridor, with a level loading and unloading area.
        for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x){
            const auto wz=t.z+t.spacing*z;
            t.heights[z*t.nx+x]=std::max(0.0,2.4-std::abs(wz-16)*0.2);
        }
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto wz=t.z+t.spacing*z;
            t.materials[z*(t.nx-1)+x]=wz<6?Surface::asphalt:wz<20?Surface::gravel:wz<30?Surface::mud:Surface::asphalt;
        }
        d.objects.push_back({{1000,PropKind::crate,{0,0.5,-5},{0.5,0.5,0.5},35,{}},false});
        d.goals={{1000,{0,0.5,-5},2,1.5,2,0.1,maps::CargoCondition::attached},
                 {1000,{0,2.9,16},4,3,8,0,maps::CargoCondition::attached},
                 {1000,{0,0.5,38},3,2,2,0.25,maps::CargoCondition::attached},
                 {1000,{0,0.5,38},3,1,0.5,1,maps::CargoCondition::released},
                 {0,{5,1,42},3,3,0.8,1}};
        d.time_limit=300;d.rules={64,4000,0.75,120,200};
    }else if(key=="recovery"){
        // Recover a loose cargo prop from a shallow depression, not a disabled vehicle.
        for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x){
            const auto wx=t.x+t.spacing*x,wz=t.z+t.spacing*z;
            t.heights[z*t.nx+x]=-std::max(0.0,1.5-std::hypot(wx-8,wz-10)*0.25);
        }
        for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
            const auto wx=t.x+t.spacing*x,wz=t.z+t.spacing*z;
            if(std::hypot(wx-8,wz-10)<8)t.materials[z*(t.nx-1)+x]=Surface::mud;
        }
        d.objects.push_back({{1000,PropKind::crate,{8,-1,10},{0.5,0.5,0.5},25,{}},false});
        d.objects.push_back({{1001,PropKind::container,{-4,1,12},{1,1,2},100,{}},true});
        d.goals={{0,{3,1,5},3,3,2,0.5},
                 {1000,{8,-1,10},3,2,2,0.1,maps::CargoCondition::attached},
                 {1000,{-7,0.5,24},3,2,2,0.25,maps::CargoCondition::attached},
                 {1000,{-7,0.5,24},3,1,0.5,1,maps::CargoCondition::released}};
        d.time_limit=300;d.rules={64,4000,0.8,110,200};
    }else if(key=="bridge_freight"){
        d=maps::proving_ground();
        auto& terrain=d.terrain;terrain.nx=17;terrain.x=-16;
        terrain.heights.clear();terrain.materials.clear();
        for(unsigned z=0;z<terrain.nz;++z)for(unsigned x=0;x<terrain.nx;++x){
            const auto wz=terrain.z+terrain.spacing*z;
            terrain.heights.push_back(wz>=16&&wz<=28?-2.0:0);
        }
        terrain.materials.assign((terrain.nx-1)*(terrain.nz-1),Surface::asphalt);
        d.objects.clear();
        d.objects.push_back({{1000,PropKind::crate,{0,0.5,-5},{0.5,0.5,0.5},20,{}},false});
        d.goals={{1000,{0,0.5,-5},2,1.5,2,0.1,maps::CargoCondition::attached},
                 {1000,{0,0.5,22},3,2,5,0,maps::CargoCondition::attached},
                 {1000,{0,0.5,38},3,2,2,0.25,maps::CargoCondition::attached},
                 {1000,{0,0.5,38},3,1,0.5,1,maps::CargoCondition::released}};
        d.time_limit=300;d.rules={48,3500,0.85,120,200};
    }else if(key=="high_transfer"){
        d.objects.push_back({{1000,PropKind::crate,{-1,3,2.4},{0.5,0.5,0.5},20,{}},false});
        d.objects.push_back({{1001,PropKind::platform,{-1,2.25,2.4},{0.6,0.25,0.6},100,{}},true});
        d.objects.push_back({{1002,PropKind::platform,{-1,1.25,20},{2,0.25,2},100,{}},true});
        d.goals={{1000,{-1,3,2.4},2,1.5,2,0.1,maps::CargoCondition::attached},
                 {1000,{-1,2,20},2,1.5,2,0.25,maps::CargoCondition::attached},
                 {1000,{-1,2,20},1.3,0.5,0.5,1,maps::CargoCondition::released},
                 {0,{5,1,24},3,3,0.8,1}};
        d.time_limit=360;d.rules={64,4500,0.75,150,240};
    }else if(key=="combined_patrol"||key=="combined_freight"){
        // Offline course: drive/transport plus physical target exercise.
        // Targets are fixed scenery, not autonomous opponents.
        d=pulse_yard();
        d.targets.resize(3);
        d.targets[0].health=25;d.targets[1].health=25;d.targets[2].health=25;
        d.goals={{0,{0,1,5},3,3,100,0},{0,{5,1,15},3,3,2,0.5},{0,{0,1,24},3,3,0.8,1}};
        d.time_limit=240;d.rules={64,4500,0.75,90,160};
        if(key=="combined_freight"){
            d.objects.push_back({{1200,PropKind::crate,{0,0.5,-5},{0.5,0.5,0.5},20,{}},false});
            d.goals={{1200,{0,0.5,-5},3,2,2,0.1,maps::CargoCondition::attached},
                     {1200,{7,0.5,20},3,2,2,0.25,maps::CargoCondition::attached},
                     {1200,{7,0.5,20},3,1,0.5,1,maps::CargoCondition::released},
                     {0,{0,1,24},3,3,0.8,1}};
            d.time_limit=360;d.rules={64,4500,0.7,150,240};
        }
    }else return std::nullopt;
    if(!maps::valid(d))return std::nullopt;
    return d;
}
}
