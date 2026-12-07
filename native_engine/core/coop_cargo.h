#pragma once
#include "arena.h"
namespace cv::net {
// A cooperative contract follows physical cargo, not a particular cab.
// Only cargo goals are supported. Individual-vehicle integrity and medal
// policies are deliberately rejected rather than silently ignored.
class CoopCargo {
    std::vector<maps::Goal> goals_;
    std::uint64_t limit_{},elapsed_{},hold_{};
    std::uint32_t completed_{};
    maps::Result result_=maps::Result::running;
    explicit CoopCargo(const maps::Definition& map):goals_(map.goals),
        limit_(static_cast<std::uint64_t>(std::ceil(map.time_limit*120))){}
public:
    static std::optional<CoopCargo> create(const maps::Definition& map){
        if(!maps::valid(map)||map.goals.empty()||!map.targets.empty()||map.rules.min_block_integrity>0||
           map.rules.gold_seconds>0||map.rules.silver_seconds>0)return std::nullopt;
        for(const auto& g:map.goals)if(!g.body||std::none_of(map.objects.begin(),map.objects.end(),[&](const auto& o){
            return o.prop.id==g.body&&!o.fixed&&!o.motion&&o.prop.kind!=physics::PropKind::platform;
        }))return std::nullopt;
        return CoopCargo(map);
    }
    std::uint64_t elapsed()const{return elapsed_;}
    std::uint64_t hold()const{return hold_;}
    std::uint32_t completed()const{return completed_;}
    std::uint32_t total()const{return static_cast<std::uint32_t>(goals_.size());}
    maps::Result result()const{return result_;}
    const maps::Goal* active_goal()const{return result_==maps::Result::running&&completed_<goals_.size()?&goals_[completed_]:nullptr;}
    // Zero is a denial, not a request for nearest arbitrary cargo.
    physics::BodyId pickup_target()const{
        const auto* goal=active_goal();
        return goal&&goal->condition!=maps::CargoCondition::released?goal->body:0;
    }
    void step(const physics::Arena& arena){
        if(result_!=maps::Result::running)return;
        if(arena.vehicles().empty()){hold_=0;return;}
        ++elapsed_;
        if(limit_&&elapsed_>=limit_){result_=maps::Result::timeout;hold_=0;return;}
        const auto& g=goals_[completed_];
        const auto* body=arena.world().body(g.body);
        if(!body){result_=maps::Result::failed;hold_=0;return;}
        bool attached=false;
        for(const auto& [id,v]:arena.vehicles()){(void)id;attached|=v.cargo_attached(g.body);}
        const bool condition=g.condition==maps::CargoCondition::any||
            (g.condition==maps::CargoCondition::attached?attached:arena.vehicles().begin()->second.cargo_free(g.body));
        const auto delta=physics::operator-(body->pose().center,g.center);
        if(!condition||std::hypot(delta.x,delta.z)>g.radius||std::abs(delta.y)>g.vertical||
            physics::norm(body->velocity())>g.max_speed){hold_=0;return;}
        ++hold_;
        if(hold_>=static_cast<std::uint64_t>(std::ceil(g.dwell*120))){
            hold_=0;if(++completed_==goals_.size())result_=maps::Result::success;
        }
    }
};
}
