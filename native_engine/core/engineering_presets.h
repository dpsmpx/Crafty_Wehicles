#pragma once
#include "map_json.h"
#include "expedition_maps.h"
#include <cstdint>
#include <array>
#include <iterator>
#include <mutex>
namespace cv::engineering {
using namespace cv::physics;
// Built-in recipes use the same validated catalog and blueprint as user cars.
inline std::optional<frame::Design> preset(std::string_view key){
    if(key=="sprung_bogie"){
        // Optional compliant rear module; ordinary cars retain their
        // original wheel suspension. Eight axial springs and two tensile
        // travel restraints connect two real mass-bearing rigid groups.
        // Upper/lower anchors provide pitch leverage rather than leaving
        // all the rear endpoints on one transverse line.
        // This is a compliant experimental bogie, not a guided live axle.
        auto draft=preset("compact");if(!draft)return std::nullopt;
        auto& d=*draft;auto& b=d.blocks;
        const auto add=[&](const char* kind,domain::Cell at){return domain::add_part(b,kind,at)==domain::Fault::none;};
        if(!add("block",{-1,1,0})||!add("block",{1,1,0}))return std::nullopt;
        const auto axle=b.next_id;
        if(!add("paired_axle",{0,0,-3}))return std::nullopt;
        const auto rear_motor=b.next_id;
        if(!add("motor",{0,1,-3}))return std::nullopt;
        for(int x:{-2,2}){
            if(!add("wheel_drive",{x,0,-3}))return std::nullopt;
            b.parts.back().settings["wheel_config"]["ride_height"]=15.0;
        }
        // Face anchors on the rear of the main chassis and front of the
        // crossmember; actual quarter-grid coordinates and port cells.
        for(int x:{-1,1}){
            auto p=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& part){return part.anchor==domain::Cell{x,1,0};});
            if(p==b.parts.end())return std::nullopt;
            const auto id=static_cast<frame::Id>(d.nodes.size()+1);
            d.nodes.push_back({id,{x*4,4,-2},frame::Port{p->id,{x,1,0},{0,0,-1}}});
            d.nodes.push_back({id+1,{x*4,0,-10},frame::Port{axle,{x,0,-3},{0,0,1}}});
        }
        // Non-collinear attachment geometry, with unchanged collision
        // bodies, power, mass and wheel dimensions.
        for(int x:{-1,1}){
            const auto p=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& part){return part.anchor==domain::Cell{x,0,0};});
            if(p==b.parts.end())return std::nullopt;
            const auto id=static_cast<frame::Id>(d.nodes.size()+1);
            d.nodes.push_back({id,{x*4,0,-2},frame::Port{p->id,{x,0,0},{0,0,-1}}});
        }
        d.nodes.push_back({7,{0,4,-10},frame::Port{rear_motor,{0,1,-3},{0,0,1}}});
        const auto connect=[&](frame::Id from,frame::Id to,bool restraint){
            const auto length=norm(frame::position(d.nodes[from-1].quarter)-frame::position(d.nodes[to-1].quarter));
            frame::Flex link;
            link.id=static_cast<frame::Id>(d.flex.size()+1);link.a=from;link.b=to;
            link.kind=frame::FlexKind::spring;link.rest=length;
            link.stiffness=1800;link.damping=180;link.max_force=3500;link.break_force=9000;
            d.flex.push_back(link);
            if(restraint){
                link.id=static_cast<frame::Id>(d.flex.size()+1);link.kind=frame::FlexKind::rope;
                link.rest=length+0.25;link.stiffness=link.damping=0;
                d.flex.push_back(link);
            }
        };
        for(frame::Id from:{1u,3u})for(frame::Id to:{2u,4u})connect(from,to,to==from+1);
        connect(5,2,false);connect(6,4,false);
        connect(5,7,false);connect(6,7,false);
        frame::Design canonical;
        if(frame::replace(canonical,std::move(d))!=frame::Fault::none||!Vehicle::create_hybrid(canonical))return std::nullopt;
        return canonical;
    }
    if(key!="rover"&&key!="tow"&&key!="carrier"&&key!="crane"&&key!="pulse_rover"&&key!="orb_rover"&&key!="armed_tow"&&key!="compact"&&key!="offroad"&&key!="electric"&&key!="heavy_hauler"&&key!="patrol_rover")return std::nullopt;
    frame::Design d;auto& b=d.blocks;
    const auto add=[&](const char* kind,domain::Cell at,unsigned yaw=0){
        return domain::add_part(b,kind,at,yaw)==domain::Fault::none;
    };
    const int rear=key=="compact"?0:key=="heavy_hauler"?-2:-1;
    // Package the standard offroad motor inside the center of the chassis.
    // Swap it with an existing structural block: same occupied cells, mass,
    // power and wheelbase, but lower and more central center of gravity.
    // Other recipes have equipment layouts that must remain unchanged.
    const bool low_motor=key=="offroad";
    for(int x=-1;x<=1;++x)for(int z=rear;z<=1;++z){
        if(!add(low_motor&&x==0&&z==0?"motor_heavy":"block",{x,0,z}))return std::nullopt;
    }
    const char* motor=key=="compact"?"motor_light":key=="electric"?"electric_motor":key=="rover"?"motor":"motor_heavy";
    if(!add("cab",{0,1,0})||!add(low_motor?"block":motor,{0,1,1}))return std::nullopt;
    const bool offroad=key=="offroad"||key=="heavy_hauler"||key=="patrol_rover";
    for(int x:{-2,2}){
        for(int z=rear;z<1;++z)if(!add(offroad?"wheel_offroad_drive":"wheel_drive",{x,0,z}))return std::nullopt;
        if(!add(offroad?"wheel_offroad_steer":"wheel_steer",{x,0,1}))return std::nullopt;
    }
    // Extra hub drop raises the center of gravity relative to tire contact.
    // The +40 cm offroad recipe lost all wheel support in two full-route
    // baselines. Use a moderate factory setting; custom builds keep 0–60 cm.
    // Cargo/crane presets retain the smaller drop for attachment reach.
    const bool cargo=key=="crane"||key=="carrier"||key=="tow"||key=="armed_tow";
    const double ride_height=cargo?15.0:offroad?20.0:30.0;
    for(auto& p:b.parts)if(domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=ride_height;
    if(key=="electric"){
        // Direct electric face adjacency, not conduction through the chassis.
        if(!add("battery_large",{-1,1,1})||!add("generator_heavy",{1,1,1})||
           !add("radiator",{1,1,0}))return std::nullopt;
    }
    if(key=="heavy_hauler"){
        if(!add("winch",{0,1,-2},2)||!add("battery_large",{0,1,-1})||
           !add("generator_heavy",{1,1,-1})||!add("radiator",{1,1,0})||
           !add("armor",{-1,1,-1}))return std::nullopt;
    }
    if(key=="tow"||key=="carrier"||key=="armed_tow"){
        if(!add(key=="carrier"?"gripper":"winch",{0,1,-1},2)||!add("battery_large",{0,2,-1}))return std::nullopt;
    }
    if(key=="pulse_rover"||key=="orb_rover"||key=="armed_tow"){
        if(!add(key=="orb_rover"?"heavy_pulse":"pulse",{0,2,1})||!add("turret",{-1,1,0})||!add("armor",{1,1,0}))return std::nullopt;
        for(auto& p:b.parts)if(p.kind=="turret")p.settings["weapon_config"]={{"group",2.0},{"powered",false}};
    }
    if(key=="patrol_rover"){
        // Independent left/right arcade pulse groups, low front mounting
        // leaves both side firing lanes clear of chassis and wheel modules.
        for(int side:{-1,1}){
            const auto basis=std::find_if(domain::bases.begin(),domain::bases.end(),[&](auto b){
                return b.z.x==side&&b.z.y==0&&b.z.z==0&&b.y.y==1;
            });
            if(basis==domain::bases.end()||!add("pulse",{side,0,2},
                static_cast<unsigned>(basis-domain::bases.begin())))return std::nullopt;
            b.parts.back().settings["weapon_config"]={{"group",side<0?1.0:2.0},{"powered",false}};
        }
    }
    if(key=="crane"){
        const auto orientation=[](domain::Cell axis){
            const auto it=std::find_if(domain::bases.begin(),domain::bases.end(),[&](auto r){return r.z==axis;});
            return static_cast<unsigned>(it-domain::bases.begin());
        };
        if(!add("piston_long",{-1,1,0},orientation({0,1,0}))||
           !add("actuator_head",{-1,2,0},orientation({0,-1,0}))||
           !add("gripper",{-1,2,1})||!add("battery_large",{-2,2,0})||
           !add("battery_large",{-1,1,-1})||!add("winch",{1,1,-1},2)||
           !add("armor",{1,1,0}))return std::nullopt;
    }
    // Canonicalize settings after building the whole recipe.
    domain::Blueprint canonical;if(domain::replace(canonical,b)!=domain::Fault::none)return std::nullopt;b=std::move(canonical);
    // Fail closed on any future catalog/attachment rule change.
    if(!Vehicle::create_hybrid(d))return std::nullopt;
    return d;
}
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
// Non-security local record identity. Preserve original precedence and
// canonical bytes; dimensions are an exact integer prefilter, never a proof
// of identity. The bounded index retains only size/hash per immutable recipe.
enum class CareerRecipeKind {bridge,delivery,crane,pulse,contract,challenge,race};
struct CareerRecipe {std::string_view key;CareerRecipeKind kind;unsigned nx,nz;};
inline constexpr CareerRecipe career_recipes[]{
    {"bridge",CareerRecipeKind::bridge,9,33},
    {"delivery",CareerRecipeKind::delivery,17,25},
    {"crane",CareerRecipeKind::crane,17,25},
    {"pulse",CareerRecipeKind::pulse,17,25},
    {"mixed_surface",CareerRecipeKind::contract,25,33},
    {"parking",CareerRecipeKind::contract,25,33},
    {"ridge_crossing",CareerRecipeKind::contract,25,33},
    {"switchback_yard",CareerRecipeKind::contract,25,33},
    {"two_cargo",CareerRecipeKind::contract,25,33},
    {"hill_haul",CareerRecipeKind::contract,25,33},
    {"recovery",CareerRecipeKind::contract,25,33},
    {"bridge_freight",CareerRecipeKind::contract,17,33},
    {"high_transfer",CareerRecipeKind::contract,25,33},
    {"combined_patrol",CareerRecipeKind::contract,17,25},
    {"combined_freight",CareerRecipeKind::contract,17,25},
    {"boulder_yard",CareerRecipeKind::contract,33,33},
    {"rock_pass",CareerRecipeKind::contract,65,65},
    {"woodland_trail",CareerRecipeKind::contract,33,33},
    {"forest_expedition",CareerRecipeKind::contract,33,33},
    {"water_proving_ground",CareerRecipeKind::contract,65,65},
    {"highland_basin",CareerRecipeKind::contract,33,33},
    {"ridge_expedition",CareerRecipeKind::contract,33,33},
    {"ravine_freight",CareerRecipeKind::contract,33,33},
    {"quarry_range",CareerRecipeKind::contract,33,33},
    {"combined_outpost",CareerRecipeKind::contract,33,33},
    {"river_valley",CareerRecipeKind::contract,65,65},
    {"river_valley_freight",CareerRecipeKind::contract,65,65},
    {"alpine_pass",CareerRecipeKind::contract,65,65},
    {"alpine_ascent",CareerRecipeKind::contract,65,65},
    {"desert_basin",CareerRecipeKind::contract,65,65},
    {"quarry_terraces",CareerRecipeKind::contract,65,65},
    {"quarry_haul",CareerRecipeKind::contract,65,65},
    {"crossing_basin",CareerRecipeKind::contract,65,65},
    {"crossing_trial",CareerRecipeKind::contract,65,65},
    {"forest_course",CareerRecipeKind::contract,65,65},
    {"forest_range",CareerRecipeKind::contract,65,65},
    {"forest_patrol",CareerRecipeKind::contract,65,65},
    {"engineering",CareerRecipeKind::challenge,9,33},
    {"freight",CareerRecipeKind::challenge,17,25},
    {"training",CareerRecipeKind::challenge,17,25},
    {"engineering_precision",CareerRecipeKind::challenge,25,33},
    {"freight_precision",CareerRecipeKind::challenge,17,25},
    {"training_precision",CareerRecipeKind::challenge,17,25},
    {"sprint",CareerRecipeKind::race,25,33},
    {"slalom",CareerRecipeKind::race,25,33},
    {"endurance",CareerRecipeKind::race,25,33},
    {"dune_rally",CareerRecipeKind::race,33,33},
    {"desert_circuit",CareerRecipeKind::race,65,65},
};
inline std::optional<maps::Definition> career_recipe_map(const CareerRecipe& r){
    switch(r.kind){
        case CareerRecipeKind::bridge:return maps::proving_ground();
        case CareerRecipeKind::delivery:return yard(false);
        case CareerRecipeKind::crane:return yard(true);
        case CareerRecipeKind::pulse:return pulse_yard();
        case CareerRecipeKind::contract:return contract(r.key);
        case CareerRecipeKind::challenge:return career_challenge(r.key);
        case CareerRecipeKind::race:return race_trial(r.key);
    }
    return std::nullopt;
}
inline std::string career_recipe_label(const CareerRecipe& r){
    return (r.kind==CareerRecipeKind::challenge?"challenge_":r.kind==CareerRecipeKind::race?"race_":"")+std::string(r.key);
}
inline std::uint64_t career_hash(std::string_view bytes){
    std::uint64_t hash=14695981039346656037ull;
    for(unsigned char c:bytes){hash^=c;hash*=1099511628211ull;}
    return hash;
}
inline std::string career_identity(std::string_view key,std::uint64_t hash){
    const char* hex="0123456789abcdef";
    std::string suffix(16,'0');
    for(std::size_t i=16;i>0;--i){suffix[i-1]=hex[hash&15u];hash>>=4;}
    return std::string(key)+"_"+suffix;
}
struct CareerLookupWork {std::size_t index_builds{},exact_compares{},recipe_builds{};};
struct CareerFingerprint {
    std::once_flag ready;
    std::size_t size{};
    std::uint64_t hash{};
    bool valid{};
};
inline std::string career_map_id(const maps::Definition& map,CareerLookupWork* work=nullptr){
    if(work)*work={};
    const auto bytes=maps::encode(map);if(!bytes)return {};
    const auto hash=career_hash(*bytes);
    static std::array<CareerFingerprint,std::size(career_recipes)> index{};
    for(std::size_t i=0;i<std::size(career_recipes);++i){
        const auto& recipe=career_recipes[i];
        if(recipe.nx!=map.terrain.nx||recipe.nz!=map.terrain.nz)continue;
        auto& entry=index[i];
        // Reuse temporary canonical bytes if this call initializes the slot.
        // On a warm hit regenerate just the candidate for exact comparison.
        std::optional<std::string> candidate_bytes;
        const auto generate=[&]{
            if(work)++work->recipe_builds;
            if(auto candidate=career_recipe_map(recipe))candidate_bytes=maps::encode(*candidate);
        };
        std::call_once(entry.ready,[&]{
            if(work)++work->index_builds;
            generate();
            if(candidate_bytes){
                entry.size=candidate_bytes->size();
                entry.hash=career_hash(*candidate_bytes);
                entry.valid=true;
            }
        });
        if(!entry.valid||entry.size!=bytes->size()||entry.hash!=hash)continue;
        if(!candidate_bytes)generate();
        if(work)++work->exact_compares;
        // A hash collision can never give a custom map an official label.
        if(candidate_bytes&&*candidate_bytes==*bytes)return career_identity(career_recipe_label(recipe),hash);
    }
    return career_identity("custom",hash);
}
// Advisory recommendations only for exact official expedition identities.
// Custom maps (including modified official maps) never inherit this advice.
struct ExpeditionAdvice {std::string_view preset,hint;};
inline ExpeditionAdvice expedition_advice(std::string_view identity){
    const auto suffix=identity.rfind('_');
    if(suffix==std::string_view::npos||identity.size()-suffix-1!=16)return {};
    const auto key=identity.substr(0,suffix);
    if(key=="river_valley_freight"||key=="quarry_haul")
        return {"tow","Attach the rear winch at the loading bay; stop before unloading."};
    if(key=="forest_range"||key=="forest_patrol")
        return {"patrol_rover","Use the separate left and right pulse groups; stop beside targets."};
    if(key=="crossing_trial"||key=="crossing_basin")
        return {"offroad","Use the graded bridge approaches and the shallow marked ford."};
    if(key=="alpine_ascent"||key=="alpine_pass")
        return {"offroad","Follow the gravel serpentine; allow the motor to cool on long climbs."};
    if(key=="race_desert_circuit"||key=="desert_basin")
        return {"offroad","Follow the gravel circuit and brake before tight turns."};
    if(key=="river_valley"||key=="quarry_terraces"||key=="forest_course")
        return {"offroad","Explore the clear driving corridors and vary speed with terrain."};
    return {};
}
struct Lesson {
    std::string_view key,preset_key;
    maps::Definition map;
};
inline std::optional<Lesson> lesson(std::string_view key){
    maps::Definition d;
    if(key=="drive"){
        auto& t=d.terrain;t.nx=t.nz=17;t.x=t.z=-16;t.spacing=2;
        t.heights.assign(17*17,0);t.materials.assign(16*16,Surface::asphalt);
        d.goals={{0,{0,1,4},2,3,100,0},{0,{0,1,9},2.5,3,0.8,0.5}};
        d.time_limit=120;
        return Lesson{"drive","rover",std::move(d)};
    }
    if(key=="reverse"||key=="steering"){
        auto& t=d.terrain;t.nx=t.nz=25;t.x=t.z=-24;t.spacing=2;
        t.heights.assign(25*25,0);t.materials.assign(24*24,Surface::asphalt);
        d.time_limit=180;
        if(key=="reverse"){
            // Behind the starting cab, then back to the original position.
            d.goals={{0,{0,1,-5},1.8,2,2,0},
                     {0,{0,1,-10},1.8,2,0.5,1},
                     {0,{0,1,0},2,2,0.5,1}};
            return Lesson{"reverse","rover",std::move(d)};
        }
        // Physical barriers plus offset targets teach steering and braking.
        d.objects={{{1000,PropKind::container,{0,1,7},{2,1,0.75},100,{}},true},
                   {{1001,PropKind::container,{0,1,15},{2,1,0.75},100,{}},true}};
        d.goals={{0,{-5,1,7},2.5,2,3,0},
                 {0,{5,1,15},2.5,2,3,0},
                 {0,{0,1,21},2,2,0.5,1}};
        return Lesson{"steering","rover",std::move(d)};
    }
    if(key=="cargo")return Lesson{"cargo","tow",yard(false)};
    if(key=="target"){
        d=pulse_yard();d.targets={{1002,25,100}};d.time_limit=120;
        return Lesson{"target","pulse_rover",std::move(d)};
    }
    return std::nullopt;
}
// Linear static spring model on a level plane: same unloaded contact height,
// small chassis tilt, all wheels loaded, rigid single body. Balance vertical
// force and both horizontal moments. Reject lifted wheels rather than clamp
// negative reactions and silently violate equilibrium.
struct StaticWheel {double kg{};};
struct StaticAxle {double z{},kg{};std::size_t wheels{};};
// Preserve input order for per-wheel guidance and reuse the exact same
// equilibrium solution in the axle totals.
inline std::optional<std::vector<StaticWheel>> static_wheels(const std::vector<WheelState>& wheels,Vec3 center,double mass){
    if(wheels.size()<3||!finite(center)||!std::isfinite(mass)||mass<=0)return std::nullopt;
    const auto& first=wheels.front();
    const double height=first.mount.y-first.rest-first.radius;
    double sum=0,x=0,z=0;
    for(const auto& w:wheels){
        if(w.owner!=first.owner||!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.radius)||
           !std::isfinite(w.spring)||w.spring<=0||std::abs(w.mount.y-w.rest-w.radius-height)>1e-6)return std::nullopt;
        sum+=w.spring;x+=w.spring*w.mount.x;z+=w.spring*w.mount.z;
    }
    if(!std::isfinite(sum)||sum<=0)return std::nullopt;
    x/=sum;z/=sum;
    double xx=0,xz=0,zz=0;
    for(const auto& w:wheels){
        const double dx=w.mount.x-x,dz=w.mount.z-z,k=w.spring/sum;
        xx+=k*dx*dx;xz+=k*dx*dz;zz+=k*dz*dz;
    }
    const double det=xx*zz-xz*xz;
    if(!std::isfinite(det)||det<=1e-10)return std::nullopt;
    const double cx=center.x-x,cz=center.z-z;
    const double ax=(zz*cx-xz*cz)/det,az=(xx*cz-xz*cx)/det;
    std::vector<StaticWheel> out;out.reserve(wheels.size());
    for(const auto& w:wheels){
        const double fraction=(w.spring/sum)*(1+ax*(w.mount.x-x)+az*(w.mount.z-z));
        if(!std::isfinite(fraction)||fraction < -1e-10)return std::nullopt;
        out.push_back({mass*std::max(0.0,fraction)});
    }
    return out;
}
inline std::optional<std::vector<StaticAxle>> static_axles(const std::vector<WheelState>& wheels,Vec3 center,double mass){
    const auto loads=static_wheels(wheels,center,mass);if(!loads)return std::nullopt;
    std::map<double,StaticAxle> grouped;
    for(std::size_t i=0;i<wheels.size();++i){
        auto& row=grouped[wheels[i].mount.z];row.z=wheels[i].mount.z;row.kg+=(*loads)[i].kg;++row.wheels;
    }
    std::vector<StaticAxle> out;for(const auto& [key,row]:grouped){(void)key;out.push_back(row);}
    return out;
}
struct SuspensionAdvice {
    PartId id{};
    double kg{},sag{},travel{},spring_percent{},damping_percent{},target_sag{};
    bool limited{},bottomed{},force_limited{};
};
// First-pass advisory only. Existing load distribution is held fixed;
// changing stiffness redistributes loads, so recompute after edits.
// Target sag is 30% of compression travel, damping ratio matches the
// existing road/offroad default. No automatic changes to a blueprint.
inline std::optional<SuspensionAdvice> suspension_advice(const WheelState& w,double kg){
    if(!std::isfinite(kg)||kg<=0||!std::isfinite(w.mass_share)||w.mass_share<=0||
       !std::isfinite(w.spring)||w.spring<=0||!std::isfinite(w.travel)||w.travel<=0||
       !std::isfinite(w.max_force)||w.max_force<=0)return std::nullopt;
    const double base=w.mass_share*(w.offroad?92.0:120.0);
    const double force=kg*9.81,target=w.travel*0.30;
    const double desired_spring=100*force/(target*base);
    const double spring=std::round(std::clamp(desired_spring,60.0,150.0));
    // c = 2*zeta*sqrt(k*m); runtime uses equal nominal mass share.
    // Ratio to that runtime baseline equals sqrt(actual / nominal mass).
    const double desired_damping=100*std::sqrt(kg/w.mass_share);
    const double damping=std::round(std::clamp(desired_damping,70.0,150.0));
    return SuspensionAdvice{w.id,kg,force/w.spring,w.travel,spring,damping,force/(base*spring/100),
        desired_spring<60||desired_spring>150||desired_damping<70||desired_damping>150,
        force/w.spring>=w.travel,force>=w.max_force};
}
// Geometry-only envelope on a horizontal plane, not a road-performance
// prediction. Wheel centers are projected vertically in design space.
// Restrict to a rigid vehicle with coplanar nominal tire contacts.
struct ClearanceEnvelope {
    double rest{},compressed{},extended{},approach{},departure{},breakover{};
};
inline std::optional<ClearanceEnvelope> clearance_envelope(const std::vector<WheelState>& wheels,
                                                          const std::vector<Aabb>& solids){
    if(wheels.size()<2||solids.empty())return std::nullopt;
    const auto& first=wheels.front();
    const double plane=first.mount.y-first.rest-first.radius;
    double front=first.mount.z,rear=front,bump=0,droop=1e30;
    std::vector<double> axles;axles.reserve(wheels.size());
    for(const auto& w:wheels){
        if(w.owner!=first.owner||!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.radius)||
           !std::isfinite(w.travel)||w.radius<=0||w.travel<0||w.rest<w.travel||
           std::abs(w.mount.y-w.rest-w.radius-plane)>1e-6)return std::nullopt;
        front=std::max(front,w.mount.z);rear=std::min(rear,w.mount.z);
        bump=std::max(bump,w.travel);droop=std::min(droop,w.travel);
        axles.push_back(w.mount.z);
    }
    if(front-rear<1e-6)return std::nullopt;
    std::sort(axles.begin(),axles.end());axles.erase(std::unique(axles.begin(),axles.end()),axles.end());
    ClearanceEnvelope out{1e30,0,0,90,90,180};
    const double degrees=180/std::acos(-1.0);
    for(const auto& box:solids){
        if(!finite(box.low)||!finite(box.high)||box.low.x>box.high.x||box.low.y>box.high.y||box.low.z>box.high.z)return std::nullopt;
        const double h=box.low.y-plane;
        out.rest=std::min(out.rest,h);
        // Ground intercept uses the axle projection, not the tire tangent;
        // AABB corners are conservative for rotated beams.
        if(box.high.z>front)out.approach=std::min(out.approach,std::atan2(std::max(0.0,h),box.high.z-front)*degrees);
        if(box.low.z<rear)out.departure=std::min(out.departure,std::atan2(std::max(0.0,h),rear-box.low.z)*degrees);
        // Symmetric triangular crest between consecutive axle projections.
        // For each solid interval use the point nearest the gap midpoint;
        // it has the largest possible crest height for a given slope.
        for(std::size_t k=1;k<axles.size();++k){
            const double lo=std::max(box.low.z,axles[k-1]),hi=std::min(box.high.z,axles[k]);
            if(hi<=lo)continue;
            const double z=std::clamp((axles[k-1]+axles[k])*0.5,lo,hi);
            const double run=std::min(z-axles[k-1],axles[k]-z);
            if(run>1e-6)out.breakover=std::min(out.breakover,2*std::atan2(std::max(0.0,h),run)*degrees);
        }
    }
    out.compressed=out.rest-bump;out.extended=out.rest+droop;
    return out;
}
// Neutral-steering tire prism translated from full bump to full droop.
// Uses the same tire shape and convex sweep as runtime contact. No extra
// rigid bodies, no per-tick cost. Solid geometry is in design space.
// Report only interference (including a hit during the stroke), not
// mechanical linkage clearance or an all-steering-angle guarantee.
inline std::optional<bool> wheel_stroke_blocked(const WheelState& w,const std::vector<Box>& solids,double angle=0){
    if(!finite(w.mount)||!std::isfinite(w.rest)||!std::isfinite(w.travel)||w.travel<0||w.rest<w.travel)return std::nullopt;
    if(!std::isfinite(angle)||std::abs(angle)>0.72+1e-9)return std::nullopt;
    auto first=tire_shape(w.mount-Vec3{0,w.rest-w.travel,0},{0,1,0},{std::sin(angle),0,std::cos(angle)},w.radius);
    if(!first)return std::nullopt;
    const Vec3 delta{0,-2*w.travel,0};
    auto last=*first;last.center=last.center+delta;
    const auto area=unite(bounds(*first),bounds(last));
    for(const auto& solid:solids){
        if(!overlaps(area,bounds(solid)))continue;
        if(intersect_narrow(*first,solid)||intersect_narrow(last,solid))return true;
        if(w.travel>0&&sweep(*first,solid,delta,{}))return true;
    }
    return false;
}
// Nine evenly spaced steering poses, including both locks and center.
// Every pose is swept through the full compression/extension stroke.
// This is sampled steering, not proof of continuous rotational clearance.
inline std::optional<bool> sampled_steering_stroke_blocked(const WheelState& w,const std::vector<Box>& solids,double limit){
    if(!std::isfinite(limit)||limit<0||limit>0.72+1e-9)return std::nullopt;
    if(limit==0)return wheel_stroke_blocked(w,solids);
    for(int k=-4;k<=4;++k){
        const auto blocked=wheel_stroke_blocked(w,solids,limit*double(k)/4);
        if(!blocked)return std::nullopt;
        if(*blocked)return true;
    }
    return false;
}
// A conservative enclosing box for every steering angle and stroke.
// A clear box certifies clearance; overlap alone is inconclusive.
// No change to the actual tire or collision model.
inline std::optional<bool> steering_envelope_clear(const WheelState& w,const std::vector<Box>& solids,double limit){
    if(!finite(w.mount)||!std::isfinite(w.radius)||w.radius<=0||w.radius>2||
       !std::isfinite(w.rest)||!std::isfinite(w.travel)||w.travel<0||w.rest<w.travel||
       !std::isfinite(limit)||limit<0||limit>0.72+1e-9)return std::nullopt;
    const double width=tire_half_width;
    const double x=width+w.radius*std::sin(limit);
    const double z=std::hypot(w.radius,width);
    const Box envelope{w.mount-Vec3{0,w.rest,0},{x,w.radius+w.travel,z}};
    for(const auto& solid:solids)if(overlaps(bounds(envelope),bounds(solid))&&intersect_narrow(envelope,solid))return false;
    return true;
}
// Unloaded design-space axial force; rope restraint and damper forces
// require motion/constraint state and cannot be inferred as static loads.
struct FlexGeometry {
    frame::Id id{};
    frame::FlexKind kind=frame::FlexKind::spring;
    double length{},rest{},extension{},spring_force{};
    bool force_limited{},rupture_risk{},rope_taut{};
};
inline std::optional<FlexGeometry> flex_geometry(const frame::Flex& f,Vec3 a,Vec3 b){
    if(!frame::valid_flex(f)||!finite(a)||!finite(b))return std::nullopt;
    const auto length=norm(b-a);
    if(!std::isfinite(length)||length<1e-8)return std::nullopt;
    const double extension=length-f.rest;
    const double force=f.kind==frame::FlexKind::spring?f.stiffness*extension:0;
    if(!std::isfinite(force))return std::nullopt;
    return FlexGeometry{f.id,f.kind,length,f.rest,extension,force,
        std::abs(force)>=f.max_force,std::abs(force)>=f.break_force,
        f.kind==frame::FlexKind::rope&&extension>=0};
}
// Geometry observation, not a certificate of constraint rank or stability.
inline bool spread_flex_anchors(const std::vector<Vec3>& points){
    if(points.size()<3||!std::all_of(points.begin(),points.end(),[](auto p){return finite(p);}))return false;
    const auto origin=points.front();
    auto direction=Vec3{};
    for(const auto& p:points)if(norm(p-origin)>norm(direction))direction=p-origin;
    const auto span=norm(direction);
    if(span<1e-6)return false;
    for(const auto& p:points)if(norm(cross(direction,p-origin))/span>1e-6)return true;
    return false;
}
struct Diagnostics {
    std::size_t parts{},beams{},nodes{},links{},wheels{},driven{},steering{},groups{},mechanisms{};
    double mass{},motor_power{},storage{},generation{},beam_cost{};
    Vec3 center{},low{},high{};
    bool playable{},support_valid{};
    double support_margin{},track{},wheelbase{};
    std::vector<std::pair<double,double>> support_hull;
    std::optional<std::vector<StaticAxle>> axle_estimate;
    std::optional<ClearanceEnvelope> clearance;
    std::vector<SuspensionAdvice> suspension;
    std::vector<FlexGeometry> flex_geometry_rows;
    std::optional<std::size_t> narrow_flex_groups;
    std::optional<std::vector<PartId>> blocked_wheel_strokes,blocked_steering_strokes,uncertified_steering_strokes;
    std::size_t heat_modules{},radiators{},heat_without_radiator{};
    double radiator_draw{};
};
inline std::optional<Diagnostics> inspect(const frame::Design& d){
    frame::Index ix;if(frame::inspect(d,ix)!=frame::Fault::none)return std::nullopt;
    Diagnostics s;s.parts=d.blocks.parts.size();s.beams=d.beams.size();s.nodes=d.nodes.size();s.links=d.flex.size();
    bool first=true;
    std::vector<std::pair<double,double>> wheels;
    std::vector<Aabb> solids;
    std::vector<Box> stroke_solids;
    const auto add=[&](Vec3 center,Vec3 half,double mass){
        s.center=s.center+center*mass;s.mass+=mass;
        const auto lo=center-half,hi=center+half;
        if(first){s.low=lo;s.high=hi;first=false;}
        else{
            s.low={std::min(s.low.x,lo.x),std::min(s.low.y,lo.y),std::min(s.low.z,lo.z)};
            s.high={std::max(s.high.x,hi.x),std::max(s.high.y,hi.y),std::max(s.high.z,hi.z)};
        }
    };
    for(const auto& p:d.blocks.parts){
        const auto& spec=*domain::find_spec(p.kind);auto cells=domain::footprint(spec,p.anchor,p.yaw);
        for(auto c:cells){
            const Vec3 point{double(c.x),double(c.y),double(c.z)},half{0.5,0.5,0.5};
            add(point,half,spec.mass/double(cells.size()));
            if(!spec.has(domain::Flag::wheel)){
                solids.push_back({point-half,point+half});
                stroke_solids.push_back({point,half});
            }
        }
        if(spec.has(domain::Flag::wheel))wheels.emplace_back(p.anchor.x,p.anchor.z);
        s.wheels+=spec.has(domain::Flag::wheel);s.driven+=spec.has(domain::Flag::drive);s.steering+=spec.has(domain::Flag::steer);
        s.motor_power+=spec.power;s.storage+=spec.capacity;s.generation+=spec.generation;
    }
    for(const auto& b:ix.geometry){
        auto aabb=bounds(Box{b.shape.center,b.shape.half,b.shape.axes});
        add(b.shape.center,(aabb.high-aabb.low)*0.5,b.shape.mass);s.beam_cost+=b.cost;
        solids.push_back(aabb);
        stroke_solids.push_back({b.shape.center,b.shape.half,b.shape.axes});
    }
    for(const auto& f:d.flex){
        const auto row=flex_geometry(f,frame::position(d.nodes[ix.nodes.at(f.a)].quarter),
                                      frame::position(d.nodes[ix.nodes.at(f.b)].quarter));
        if(row)s.flex_geometry_rows.push_back(*row);
    }
    if(s.mass>0)s.center=s.center/s.mass;
    if(!wheels.empty()){
        std::sort(wheels.begin(),wheels.end());wheels.erase(std::unique(wheels.begin(),wheels.end()),wheels.end());
        s.track=wheels.back().first-wheels.front().first;
        auto mm=std::minmax_element(wheels.begin(),wheels.end(),[](auto a,auto b){return a.second<b.second;});
        s.wheelbase=mm.second->second-mm.first->second;
        using Point=std::pair<double,double>;
        const auto cross2=[](Point a,Point b,Point c){return (b.first-a.first)*(c.second-a.second)-(b.second-a.second)*(c.first-a.first);};
        std::vector<Point> hull;
        for(auto p:wheels){while(hull.size()>=2&&cross2(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();hull.push_back(p);}
        const auto lower=hull.size();
        for(auto it=wheels.rbegin()+1;it!=wheels.rend();++it){while(hull.size()>lower&&cross2(hull[hull.size()-2],hull.back(),*it)<=0)hull.pop_back();hull.push_back(*it);}
        if(hull.size()>3){
            hull.pop_back();s.support_hull=hull;s.support_valid=true;s.support_margin=1e30;
            for(std::size_t i=0;i<hull.size();++i){
                auto a=hull[i],b=hull[(i+1)%hull.size()];
                s.support_margin=std::min(s.support_margin,cross2(a,b,{s.center.x,s.center.z})/std::hypot(b.first-a.first,b.second-a.second));
            }
        }
    }
    if(auto v=Vehicle::create_hybrid(d)){
        s.playable=true;s.groups=v->owned_bodies().size();s.mechanisms=v->mechanism_states().size()+v->winch_ids().size()+v->gripper_ids().size();
        if(!d.flex.empty()){
            frame::MultiAssembly assembly;
            if(frame::compile_multi(d,assembly)==frame::Fault::none){
                std::map<std::size_t,std::vector<Vec3>> anchors;
                for(const auto& f:d.flex)for(auto id:{f.a,f.b})
                    anchors[assembly.nodes.at(id)].push_back(frame::position(d.nodes[ix.nodes.at(id)].quarter));
                s.narrow_flex_groups=0;
                for(const auto& [group,points]:anchors)
                    if(!assembly.plan.clusters.at(group).wheels.empty()&&!spread_flex_anchors(points))++*s.narrow_flex_groups;
            }
        }
        if(s.groups==1){
            s.axle_estimate=static_axles(v->wheels(),s.center,s.mass);
            s.clearance=clearance_envelope(v->wheels(),solids);
            s.blocked_wheel_strokes.emplace();s.blocked_steering_strokes.emplace();s.uncertified_steering_strokes.emplace();
            for(const auto& w:v->wheels()){
                const auto blocked=wheel_stroke_blocked(w,stroke_solids);
                if(!blocked){s.blocked_wheel_strokes.reset();s.blocked_steering_strokes.reset();s.uncertified_steering_strokes.reset();break;}
                if(*blocked)s.blocked_wheel_strokes->push_back(w.id);
                const auto limit=v->wheel_steering_limit(w);
                if(limit>0&&s.blocked_steering_strokes){
                    const auto envelope=steering_envelope_clear(w,stroke_solids,limit);
                    if(envelope&&*envelope)continue;
                    const auto turning=sampled_steering_stroke_blocked(w,stroke_solids,limit);
                    if(!turning){s.blocked_steering_strokes.reset();s.uncertified_steering_strokes.reset();}
                    else if(*turning)s.blocked_steering_strokes->push_back(w.id);
                    else if(s.uncertified_steering_strokes)s.uncertified_steering_strokes->push_back(w.id);
                }
            }
            if(auto loads=static_wheels(v->wheels(),s.center,s.mass)){
                for(std::size_t i=0;i<loads->size();++i){
                    auto advice=suspension_advice(v->wheels()[i],(*loads)[i].kg);
                    if(!advice){s.suspension.clear();break;}
                    s.suspension.push_back(*advice);
                }
            }
        }
        std::set<BodyId> radiator_groups;
        for(const auto& part:d.blocks.parts)if(part.kind=="radiator"){
            ++s.radiators;s.radiator_draw+=domain::find_spec(part.kind)->draw;
            if(auto owner=v->part_owner(part.id))radiator_groups.insert(*owner);
        }
        for(const auto& [id,state]:v->thermal().modules()){
            (void)state;++s.heat_modules;
            const auto owner=v->part_owner(id);
            if(!owner||!radiator_groups.contains(*owner))++s.heat_without_radiator;
        }
    }
    return s;
}
}
