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

struct TankTraining {
    TankDrill drill;
    PartId turret;
    std::uint64_t hits{},first_hit{};
    std::string previous{}; // Only the last completed attempt in this retry chain.
    std::shared_ptr<const maps::Definition> scenario{};
    std::array<std::size_t,5> patrol_index{};
    // Only search follows the authored loop. Sight and last known contacts
    // retain priority and never overwrite the patrol cursor.
    Vec3 search_goal(PlayerId id,Vec3 position){
        if(!scenario)return {0,1,0};
        const auto& route=scenario->tanks->patrol;
        if(route.empty()){
            const auto& t=scenario->terrain;
            return {t.x+0.5*(t.nx-1)*t.spacing,1,t.z+0.5*(t.nz-1)*t.spacing};
        }
        auto& i=patrol_index.at(id);
        if(std::hypot(position.x-route[i].x,position.z-route[i].z)<3)i=(i+1)%route.size();
        return route[i];
    }
    static constexpr double pi=3.14159265358979323846;
    static constexpr unsigned lives=4;
    static constexpr double interval=1.8;
    static constexpr unsigned duration=120;

    // Validate the entire roster against the original world before joining
    // any player. Re-sample height so later terrain edits cannot bury a spawn.
    static bool spawn_scenario(Arena& arena,const frame::Design& d,const maps::Definition& map){
        const auto& g=arena.ground();
        const auto area=navigation_area(g,true);
        if(!area.valid()||!map.tanks||map.tanks->rivals.empty())return false;
        const auto clear=[&](Vec3 p){
            if(!area.contains(p)||!nav_terrain_clear(g,p,p))return false;
            const auto y=g.sample(p).height;
            for(double x:{-1.5,1.5})for(double z:{-1.5,1.5}){
                const auto edge=p+Vec3{x,0,z};
                if(!nav_terrain_clear(g,p,edge)||std::abs(g.sample(edge).height-y)>0.5)return false;
            }
            const auto overlaps=[&](const Aabb& b){
                return b.high.y>y+0.05&&b.low.y<y+3&&b.low.x<p.x+2&&b.high.x>p.x-2&&b.low.z<p.z+2&&b.high.z>p.z-2;
            };
            for(const auto& [id,box]:arena.world().obstacles()){(void)id;if(overlaps(bounds(box)))return false;}
            for(const auto& [id,body]:arena.world().bodies()){(void)id;if(overlaps(collider(body).bounds))return false;}
            return true;
        };
        std::vector<Vec3> starts{map.spawn};
        for(auto p:map.tanks->rivals){
            for(auto other:starts)if(std::hypot(other.x-p.x,other.z-p.z)<6)return false;
            starts.push_back(p);
        }
        for(auto& p:starts){
            if(!clear(p))return false;
            p.y=g.sample(p).height+1;
        }
        for(auto p:map.tanks->patrol)if(!clear(p))return false;
        PlayerId id=1;
        for(auto p:starts){
            if(!arena.spawn(id,d,p,p.z>map.spawn.z))return false;
            ++id;
        }
        return true;
    }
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
    // Reuse the game's instanced boxes. The barrel is visual only.
    void render(render::Batches& batches,const Arena& arena,double alpha,bool scoped=false)const{
        for(const auto& [id,v]:arena.vehicles()){
            if(!v.cab_operational()||(scoped&&id==1))continue;
            const auto pose=render::interpolated(v.body(),alpha);
            const auto at=[&](Vec3 p){return render::at_design(v.body(),pose,p);};
            const auto hull=id==1?Vec3{0.12,0.44,0.40}:Vec3{0.67,0.22,0.10};
            const Vec3 dark{0.12,0.15,0.17};
            const auto box=[&](Vec3 center,Vec3 half,auto axes,Vec3 tint){
                batches.boxes.push_back(render::pack(render::Instance{{},0,{center,half,axes},tint}));
            };
            const auto top=at({0,1,0});
            const auto ring=pose.rotation*rotation_delta({0,1,0},v.turret_angle(turret).value_or(0));
            const auto base=render::axes(ring);
            box(top-base[2]*0.1,{0.74,0.36,0.61},base,hull);
            const auto aim=render::axes(ring*rotation_delta({1,0,0},-v.turret_elevation(turret)));
            box(top+aim[2]*1.36,{0.115,0.115,0.95},aim,dark);
            box(top+aim[2]*2.33,{0.16,0.16,0.21},aim,hull);
            box(top+aim[2]*2.55,{0.105,0.105,0.02},aim,dark);
        }
    }
};
}
