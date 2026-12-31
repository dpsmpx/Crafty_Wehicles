#pragma once
#include "bot_memory.h"

namespace cv::play {
using namespace cv::physics;

// Bounded pursuit with a close-range stop and ordinary steering. No
// direct position changes, damage application or privileged AI inputs.
inline DriverInput pursuit_drive(const Vehicle& v,Vec3 destination,double stop=6){
    auto input=bot_drive(v,destination);
    const auto delta=destination-v.body().pose().center;
    if(std::hypot(delta.x,delta.z)<stop&&std::abs(input.steer)<0.3)return {0,0,true};
    if(norm(v.body().velocity())>7)return {0,0,true};
    return input;
}

enum class BotStyle {standard,learner,pressure,distance,mixed};
inline std::optional<BotStyle> bot_style(std::string_view key){
    if(key=="standard")return BotStyle::standard;
    if(key=="learner")return BotStyle::learner;
    if(key=="pressure")return BotStyle::pressure;
    if(key=="distance")return BotStyle::distance;
    if(key=="mixed")return BotStyle::mixed;
    return std::nullopt;
}

// The same profile can drive a garage rover or a scenario vehicle. Timings
// use the fixed 120 Hz clock. Only the scenario decides whether motion is allowed.
struct BotProfile {
    unsigned look_ticks,reaction_ticks,opening_ticks;
    double stop_distance,retreat_distance;
    bool classic=false;
    static BotProfile choose(BotStyle style,PlayerId id,bool drill,bool stationary){
        if(style==BotStyle::mixed){
            constexpr BotStyle roster[]{BotStyle::pressure,BotStyle::distance,BotStyle::learner};
            style=roster[(id-2)%3];
        }
        switch(style){
            case BotStyle::learner:return {48,144,240,8,0};
            case BotStyle::pressure:return {12,30,90,5,0};
            case BotStyle::distance:return {18,60,120,14,10};
            default:return drill?BotProfile{24,stationary?96u:48u,180,6,0,true}:BotProfile{0,0,0,6,0,true};
        }
    }
};

// Maintain a separate continuous window for every group. A ready turret
// cannot lend its accumulated reaction time to a different launcher.
struct BotReaction {
    unsigned watching{};
    std::array<std::uint64_t,4> deadline{};
    unsigned update(unsigned clear,std::uint64_t tick,const BotProfile& profile){
        unsigned fire=0;
        for(unsigned i=0;i<deadline.size();++i){
            const auto bit=1u<<i;
            if(!(clear&bit))continue;
            if(!(watching&bit))deadline[i]=std::max<std::uint64_t>(profile.opening_ticks,tick+profile.reaction_ticks);
            if(tick>=deadline[i])fire|=bit;
        }
        watching=clear&~fire;
        return fire;
    }
};

struct BotCombat {
    PlayerId opponent{};
    std::uint64_t next_look{};
    TurretAim aim{};
    BotReaction reaction{};
    BotMemory memory;
    bool open_lane{},advancing{};
    std::uint64_t last_chance{},focus_until{};

    // In a melee a nearer hull can be a poor target (e.g. a gun masked by
    // our own armor). After three seconds without a shot, try another
    // visible rival. Keep the new focus long enough for traverse and reaction.
    PlayerId select(const Arena& arena,PlayerId id,std::uint64_t tick,bool reconsider=true){
        memory.scan(arena,id,tick);
        const auto* prior=memory.find(opponent);
        if(reconsider&&prior&&prior->visible){
            if(tick<focus_until)return opponent;
            if(tick>=last_chance+360&&(tick+id*13)%60==0){
                for(const auto& [other,v]:arena.vehicles()){
                    const auto* candidate=memory.find(other);
                    if(other==opponent||!candidate||!candidate->visible||!v.cab_operational())continue;
                    if(arena.clear_turret_lane(id,other,0)){
                        focus_until=tick+600;
                        return other;
                    }
                }
            }
        }
        focus_until=0;
        return memory.choose(arena.vehicle(id)->body().pose().center,opponent);
    }
    void lose_target(){
        opponent=0;
        reaction={};
        advancing=open_lane=false;
        focus_until=0;
    }
    DriverInput drive(const Arena& arena,const Vehicle& vehicle,BotNavigation& nav,Vec3 goal,
                      std::optional<Vec3> next,std::uint64_t tick,bool objective,const BotProfile& profile)const{
        const bool hold=open_lane&&!nav.detour()&&!objective;
        const double pursuit=profile.retreat_distance>0&&!hold?6.0:
            advancing?std::min(10.0,profile.stop_distance):profile.stop_distance;
        const double stop=objective?2.5:pursuit;
        if(nav.recover(arena,vehicle,goal,tick,stop))return {-0.35,0,false};
        constexpr DriverInput brake{0,0,true};
        if(!next)return brake;
        const auto& body=vehicle.body();
        const double speed=norm(body.velocity());
        if(nav.detour())return speed>7?brake:bot_drive(vehicle,*next,0.8);
        if(objective)return bot_drive(vehicle,*next,stop);
        const auto delta=goal-body.pose().center;
        const double range=std::hypot(delta.x,delta.z);
        const auto forward=rotate(body.pose().rotation,{0,0,1});
        if(!profile.classic){
            // A steering axle needs space to turn. Brake on approach before
            // the two hulls meet and back away if the opponent closes in.
            if(range<4.8&&nav.rear_clear&&dot(forward,delta)>0.1*range)
                return speed<3?DriverInput{-0.45,0,false}:brake;
            const double closing=dot(body.velocity(),delta)/std::max(range,0.01);
            if(closing>0&&range<stop+closing*closing/10)return brake;
        }
        if(hold){
            // Only reverse into a clear corridor with the hull facing the rival.
            if(!advancing&&range<profile.retreat_distance&&nav.rear_clear&&dot(forward,delta)>0.8*range)
                return speed<3?DriverInput{-0.35,0,false}:brake;
            if(range<stop)return brake;
        }
        auto input=pursuit_drive(vehicle,*next,stop);
        if(advancing&&input.throttle>0&&std::abs(input.steer)<0.3)input.throttle=0.9;
        return input;
    }
    void update(Arena& arena,PlayerId id,PlayerId target,std::uint64_t tick,const BotProfile& profile,const BotContact& contact){
        if(opponent!=target){
            opponent=target;
            last_chance=tick;
            next_look=0;
            reaction={};
            advancing=open_lane=false;
        }
        const auto& vehicle=*arena.vehicle(id);
        const auto center=contact.position;
        // Never start or continue a reaction against a remembered point.
        if(!contact.visible){
            reaction={};
            advancing=open_lane=false;
        }
        if(tick>=next_look){
            if(profile.classic&&profile.look_ticks){
                const auto delta=center-vehicle.body().pose().center;
                aim={{delta.x,0,delta.z},false};
            }else aim=TurretAim::at(center);
            next_look=tick+profile.look_ticks;
            // Keep a firing position only when a turret can see the target,
            // even while reloading. Let navigation work around obstructions.
            if(contact.visible&&profile.retreat_distance>0)open_lane=arena.clear_turret_lane(id,target,0);
        }
        arena.request_traverse(id,0,aim);
        // Keep the staggered preview budget and opportunistic fire of legacy
        // matches. Delayed profiles require the selected opponent in the ray.
        if(profile.reaction_ticks?tick%6!=0:(tick+id*31)%30!=0)return;
        const auto choice=bot_pulse_choice(arena,id,profile.reaction_ticks?target:0,contact.visible);
        // Only press when our actual shot preview agrees. An estimated gap
        // changes the driver's input, never the fire deadline or cooldown.
        advancing=!profile.classic&&choice.fire&&contact.opening(tick,profile.reaction_ticks+6);
        if(choice.fire)last_chance=tick;
        const auto fire=reaction.update(choice.fire,tick,profile);
        for(unsigned group=1;group<=4;++group){
            const auto bit=1u<<(group-1);
            if(choice.reload&bit)arena.reload_group(id,group);
            else if(fire&bit)arena.fire_group(id,group);
        }
    }
};
}
