#pragma once
#include "map_json.h"
#include "expedition_maps.h"
#include <cstdint>
#include <array>
#include <iterator>
#include <mutex>
namespace cv::engineering {
using namespace cv::physics;
// Common garage and scenario recipe.
// Keep the turret alone on the top deck so its ray has full traverse.
inline std::optional<frame::Design> tracked_rover(){
    frame::Design design;
    auto& b=design.blocks;
    const auto add=[&](const char* kind,domain::Cell at){
        return domain::add_part(b,kind,at,0)==domain::Fault::none;
    };
    for(int z=-2;z<=2;++z)for(int x=-1;x<=1;++x){
        const char* kind=x==0&&z==0?"cab":x==0&&z==-1?"motor_heavy":"block";
        if(!add(kind,{x,0,z}))return std::nullopt;
    }
    for(int x:{-2,2})for(int z:{-2,0,2}){
        if(!add("wheel_offroad_drive",{x,0,z}))return std::nullopt;
        b.parts.back().settings["wheel_config"]["ride_height"]=20.0;
    }
    for(auto& p:b.parts)if(p.kind=="cab")
        p.settings["transmission"]={{"steering_mode",std::string("tracked")},{"tire_model",std::string("rotational")}};
    if(!add("turret",{0,1,0}))return std::nullopt;
    frame::Design canonical;
    if(frame::replace(canonical,std::move(design))!=frame::Fault::none)return std::nullopt;
    return canonical;
}

// Built-in recipes use the same validated catalog and blueprint as user cars.
inline std::optional<frame::Design> preset(std::string_view key){
    if(key=="tracked_rover")return tracked_rover();
    if(key=="guided_steering"){
        // Extend the verified two-arm recipe with separate powered knuckles
        // and local motors. Rear steering is opposite to the front axle.
        auto draft=preset("independent_rear");if(!draft)return std::nullopt;
        auto& d=*draft;auto& b=d.blocks;
        for(int x:{-1,1}){
            const auto wheel=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& p){
                return p.anchor==domain::Cell{x*2,0,-4}&&domain::is_wheel(p);
            });
            if(wheel==b.parts.end())return std::nullopt;
            const auto old_id=wheel->id;
            if(!domain::erase_part(b,old_id))return std::nullopt;
            const auto hub=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& p){
                return p.anchor==domain::Cell{x,0,-4}&&p.kind=="suspension_hub";
            });
            if(hub==b.parts.end())return std::nullopt;
            hub->kind="steering_pivot";hub->yaw=2;
            hub->settings["suspension_joint"]={{"angle_deg",20.0},{"joint_strength",150.0}};
            if(domain::add_part(b,"battery_light",{x,1,-4})!=domain::Fault::none||
               domain::add_part(b,"steering_knuckle",{x,0,-5})!=domain::Fault::none||
               domain::add_part(b,"motor_light",{x,0,-6})!=domain::Fault::none||
               domain::add_part(b,"wheel_drive",{x*2,0,-5})!=domain::Fault::none)return std::nullopt;
            b.parts.back().settings["wheel_config"]["steering"]=-100.0;
        }
        // Rotational wheel mode exposes local torque requests even off ground.
        for(auto& p:b.parts)if(p.kind=="cab")p.settings["transmission"]["tire_model"]=std::string("rotational");
        frame::Design canonical;
        if(frame::replace(canonical,std::move(d))!=frame::Fault::none||!Vehicle::create_hybrid(canonical))return std::nullopt;
        return canonical;
    }
    if(key=="independent_rear"){
        // Two separate trailing-arm groups: real pivot, rigid arm and hub,
        // spring and damper between distinct authored face ports.
        auto draft=preset("compact");if(!draft)return std::nullopt;
        auto& d=*draft;auto& b=d.blocks;
        for(auto& p:b.parts)if(domain::is_wheel(p))p.settings.erase("wheel_config");
        const auto add=[&](const char* kind,domain::Cell at,unsigned yaw=0){
            return domain::add_part(b,kind,at,yaw)==domain::Fault::none;
        };
        for(int x:{-1,1}){
            const auto tower=b.next_id;
            if(!add("reinforced_block",{x,1,0}))return std::nullopt;
            if(!add("suspension_hinge",{x,0,-1},2))return std::nullopt;
            b.parts.back().settings["suspension_joint"]={{"angle_deg",20.0},{"joint_strength",150.0}};
            if(!add("suspension_carrier",{x,0,-2}))return std::nullopt;
            const auto arm=b.next_id;
            if(!add("suspension_arm",{x,0,-3})||!add("suspension_hub",{x,0,-4})||
               !add("wheel_free",{x*2,0,-4}))return std::nullopt;
            const auto first=static_cast<frame::Id>(d.nodes.size()+1);
            d.nodes.push_back({first,{x*4,4,-2},frame::Port{tower,{x,1,0},{0,0,-1}}});
            d.nodes.push_back({first+1,{x*4,2,-12},frame::Port{arm,{x,0,-3},{0,1,0}}});
            const double length=norm(frame::position(d.nodes[d.nodes.size()-2].quarter)-frame::position(d.nodes.back().quarter));
            frame::Flex spring;spring.id=static_cast<frame::Id>(d.flex.size()+1);
            spring.a=first;spring.b=first+1;spring.rest=length+0.12;
            spring.stiffness=2600;spring.damping=0;spring.max_force=5000;spring.break_force=12000;
            d.flex.push_back(spring);
            auto damper=spring;damper.id++;damper.kind=frame::FlexKind::damper;
            damper.rest=length;damper.stiffness=0;damper.damping=240;
            d.flex.push_back(damper);
        }
        frame::Design canonical;
        if(frame::replace(canonical,std::move(d))!=frame::Fault::none||!Vehicle::create_hybrid(canonical))return std::nullopt;
        return canonical;
    }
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
}
