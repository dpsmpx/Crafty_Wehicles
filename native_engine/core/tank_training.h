#pragma once
#include "bot_navigation.h"
#include "render_links.h"
#include "render_scene.h"

namespace cv::play {
using namespace cv::physics;

// A drill is an offline variant of a duel or free-for-all. The recorded
// competition kind, wire IDs and the player's garage draft stay unchanged.
enum class TankDrill {corner,duel,melee};
inline std::optional<TankDrill> tank_drill(std::string_view key){
    if(key=="corner")return TankDrill::corner;
    if(key=="duel")return TankDrill::duel;
    if(key=="ffa")return TankDrill::melee;
    return std::nullopt;
}
inline const char* tank_title(TankDrill drill){
    switch(drill){
        case TankDrill::corner:return "Tanks / Peek from cover";
        case TankDrill::duel:return "Tanks / Close duel";
        case TankDrill::melee:return "Tanks / Last survivor";
    }
    return "Tank training";
}

// A low, symmetric six-wheel loaner. All pieces are real catalog parts.
// Keep the turret alone on the top deck so its ray has full traverse.
inline std::optional<frame::Design> training_tank(){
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
        if(!add(z==2?"wheel_offroad_steer":"wheel_offroad_drive",{x,0,z}))return std::nullopt;
        b.parts.back().settings["wheel_config"]["ride_height"]=20.0;
    }
    if(!add("turret",{0,1,0}))return std::nullopt;
    frame::Design canonical;
    if(frame::replace(canonical,std::move(design))!=frame::Fault::none)return std::nullopt;
    return canonical;
}

struct TankTraining {
    TankDrill drill;
    PartId turret;
    struct Bot {
        Vec3 bearing{};
        std::uint64_t next_look{};
        PlayerId sighted{};
        std::uint64_t ready_at{};
    };
    std::array<Bot,3> bots{};
    static constexpr double pi=3.14159265358979323846;
    static constexpr unsigned lives=4;
    static constexpr double interval=1.8;
    static constexpr unsigned duration=120;

    static void layout(maps::Definition& map,TankDrill drill){
        const auto cover=[&](unsigned id,double x,double z,double rx,double rz){
            map.objects.push_back({{id,PropKind::platform,{x,1.75,z},{rx,1.75,rz},100,{}},true});
        };
        if(drill==TankDrill::corner)cover(1100,0,-8,1,8);
        else if(drill==TankDrill::melee){
            for(int i=0;i<4;++i)cover(1100+i,(i&1)?10:-10,(i&2)?10:-10,2,2);
        }
    }
    static bool spawn(Arena& arena,const frame::Design& d,TankDrill drill){
        if(drill==TankDrill::corner)
            return arena.spawn(1,d,{-8,1,-7})&&arena.spawn(2,d,{14,1,4},true);
        const double spacing=drill==TankDrill::melee?18.0:8.0;
        if(!arena.spawn(1,d,{0,1,-spacing})||!arena.spawn(2,d,{0,1,spacing},true))return false;
        return drill!=TankDrill::melee||(arena.spawn(3,d,{-18,1,0})&&arena.spawn(4,d,{18,1,0},true));
    }
    // Both camera and NPCs request a horizontal world bearing. Only the
    // authoritative 120 Hz tick may slew the turret (75 degrees/second).
    void turn(Arena& arena,PlayerId id,Vec3 bearing)const{
        const auto* v=arena.vehicle(id);
        if(!v||!v->cab_operational()||!finite(bearing)||std::hypot(bearing.x,bearing.z)<1e-6)return;
        const auto angle=v->turret_angle(turret);
        if(!angle)return;
        const auto local=rotate(conjugate(v->body().pose().rotation),{bearing.x,0,bearing.z});
        const auto error=std::remainder(std::atan2(local.x,local.z)-*angle,2*pi);
        constexpr auto step=75*pi/(180*120);
        arena.aim_weapon(id,turret,std::remainder(*angle+std::clamp(error,-step,step),2*pi));
    }
    void control_bot(Arena& arena,PlayerId id,PlayerId opponent,std::uint64_t tick){
        auto& bot=bots.at(id-2);
        const auto& v=*arena.vehicle(id);
        if(tick>=bot.next_look){
            bot.bearing=arena.vehicle(opponent)->body().pose().center-v.body().pose().center;
            bot.next_look=tick+24;
        }
        turn(arena,id,bot.bearing);
        // Only a real unobstructed shot preview starts the reaction timer.
        // Losing the firing lane or switching target cancels the old lock.
        if(tick%6!=0)return;
        const auto weapon=v.weapon_states().front();
        if(!weapon.loaded&&weapon.reserve&&!weapon.reload)arena.reload_group(id,1);
        const auto preview=v.ready_pulse_previews(arena.ground());
        if(preview.empty()||arena.owner(preview.front().second.target)!=opponent){
            bot.sighted=0;
            return;
        }
        if(bot.sighted!=opponent){
            bot.sighted=opponent;
            bot.ready_at=std::max<std::uint64_t>(180,tick+(drill==TankDrill::corner?96:48));
        }else if(tick>=bot.ready_at){
            arena.fire_group(id,1);
            bot.sighted=0;
        }
    }
    // Reuse the game's instanced boxes. Skirts and barrel are visual only.
    void render(render::Batches& batches,const Arena& arena,double alpha,bool guide)const{
        for(const auto& [id,v]:arena.vehicles()){
            if(!v.cab_operational())continue;
            const auto pose=render::interpolated(v.body(),alpha);
            const auto basis=render::axes(pose.rotation);
            const auto at=[&](Vec3 p){return render::at_design(v.body(),pose,p);};
            const auto hull=id==1?Vec3{0.12,0.44,0.40}:Vec3{0.67,0.22,0.10};
            const Vec3 dark{0.12,0.15,0.17};
            const auto box=[&](Vec3 center,Vec3 half,auto axes,Vec3 tint){
                batches.boxes.push_back(render::pack(render::Instance{{},0,{center,half,axes},tint}));
            };
            for(double x:{-1.91,1.91}){
                box(at({x,0.46,0}),{0.42,0.12,2.52},basis,dark);
                for(double z:{-1.65,0.0,1.65})box(at({x,0.62,z}),{0.44,0.06,0.78},basis,hull);
            }
            const auto top=at({0,1,0});
            const auto aim=render::axes(pose.rotation*rotation_delta({0,1,0},v.turret_angle(turret).value_or(0)));
            box(top-aim[2]*0.1,{0.74,0.36,0.61},aim,hull);
            box(top+aim[2]*1.36,{0.115,0.115,0.95},aim,dark);
            box(top+aim[2]*2.33,{0.16,0.16,0.21},aim,hull);
            box(top+aim[2]*2.55,{0.105,0.105,0.02},aim,dark);
            if(!guide||id!=1)continue;
            // Clip the guide to the first solid surface even while reloading.
            const auto ray=trace_pulse(arena.world(),arena.ground(),top,aim[2],domain::find_spec("turret")->range,0);
            const auto target=arena.owner(ray.target);
            const auto state=v.weapon_states().front();
            const auto tint=(state.cooldown>0||state.reload>0||!state.loaded)?Vec3{1,0.63,0.1}:
                target&&*target!=1?Vec3{0.45,1,0.22}:Vec3{0.2,0.88,1};
            render::append_link(batches,top,ray.end,0.028,tint);
            render::append_link(batches,ray.end,ray.end+Vec3{0,0.45,0},0.055,tint);
        }
    }
};
}
