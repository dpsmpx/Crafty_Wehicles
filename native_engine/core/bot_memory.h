#pragma once
#include "bot_navigation.h"

namespace cv::play {
using namespace cv::physics;

// Times use the arena's 120 Hz clock. Only successful, visible activations
// count. A multi-launcher vehicle can fire again sooner than the estimate.
struct BotContact {
    Vec3 position{};
    std::uint64_t seen{};
    bool visible{};
    std::optional<std::uint64_t> fired;
    std::uint64_t interval{};
    void note_shot(std::uint64_t tick,unsigned known_interval){
        if(known_interval)interval=known_interval;
        else if(fired&&tick>*fired){
            // Learn the shortest observed gap. Cap at one second so a pause
            // in shooting is never mistaken for a long mandatory reload.
            interval=std::min(interval?interval:120,tick-*fired);
        }
        fired=tick;
    }
    bool opening(std::uint64_t tick,unsigned delay)const{
        return visible&&fired&&tick>=*fired&&tick-*fired+delay<interval;
    }
};

class BotMemory {
    std::map<PlayerId,BotContact> contacts_;
    void observe(const Arena& arena,PlayerId self,PlayerId id,std::uint64_t tick,bool shot,unsigned known_interval){
        if(id==self||arena.allies(self,id))return;
        if(auto point=arena.sighting(self,id)){
            auto& contact=contacts_[id];
            contact.position=*point;
            contact.seen=tick;
            contact.visible=true;
            if(shot)contact.note_shot(tick,known_interval);
        }else if(!shot){
            // A hidden activation must not even reveal the loss of sight
            // earlier than an ordinary scan would.
            if(auto it=contacts_.find(id);it!=contacts_.end())it->second.visible=false;
        }
    }
public:
    static constexpr unsigned lifetime=4*120;
    const BotContact* find(PlayerId id)const{
        auto it=contacts_.find(id);
        return it==contacts_.end()?nullptr:&it->second;
    }
    void scan(const Arena& arena,PlayerId self,std::uint64_t tick){
        std::erase_if(contacts_,[&](const auto& entry){
            const auto* v=arena.vehicle(entry.first);
            return !v||!v->cab_operational()||arena.allies(self,entry.first)||tick-entry.second.seen>=lifetime;
        });
        if(tick%6)return;
        for(const auto& [id,v]:arena.vehicles())if(v.cab_operational())observe(arena,self,id,tick,false,0);
    }
    void shots(const Arena& arena,PlayerId self,const ArenaReport& frame,unsigned known_interval){
        // Recheck the post-step geometry at the instant of the shot, even
        // between scans. Lingering traces and delayed orb impacts do not count.
        for(const auto& [id,report]:frame.vehicles)if(report.pulse_activations)
            observe(arena,self,id,frame.tick,true,known_interval);
    }
    PlayerId choose(Vec3 origin,PlayerId current)const{
        BotCandidates live,remembered;
        for(const auto& [id,c]:contacts_)
            (c.visible?live:remembered).consider(id,c.position-origin,current);
        return (live.best?live:remembered).choose(current);
    }
};
}
