#pragma once
#include "arena.h"
#include "map_json.h"
namespace cv::net {
// A separate, canonical built-in contract. Edited/custom maps keep their
// existing cargo-only semantics, rather than silently acquiring role rules.
inline maps::Definition cooperative_relay_map(){
    maps::Definition d;
    auto& t=d.terrain;t.nx=t.nz=33;t.x=t.z=-32;t.spacing=2;
    t.heights.assign(33*33,0);t.materials.assign(32*32,physics::Surface::asphalt);
    for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
        const auto wz=t.z+t.spacing*z;
        if(wz>=4&&wz<12)t.materials[z*(t.nx-1)+x]=physics::Surface::gravel;
        if(wz>=16&&wz<24)t.materials[z*(t.nx-1)+x]=physics::Surface::grass;
    }
    const physics::Vec3 origin{0,0.5,-5},exchange{0,0.5,12},destination{12,0.5,26};
    d.objects={{{1000,physics::PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}},false}};
    using C=maps::CargoCondition;
    d.goals={{1000,origin,3,3,2,0.1,C::attached},
             {1000,exchange,3,2,2,0.25,C::attached},
             {1000,exchange,3,1,0.5,1,C::released},
             {1000,exchange,3,2,2,0.1,C::attached},
             {1000,destination,3,2,2,0.25,C::attached},
             {1000,destination,3,1,0.5,1,C::released}};
    d.time_limit=600;return d;
}
inline bool is_cooperative_relay(const maps::Definition& map){
    if(map.goals.size()!=6||map.time_limit!=600)return false;
    const auto bytes=maps::encode(map);
    return bytes&&bytes==maps::encode(cooperative_relay_map());
}
// IDs are server-issued, stable on valid resume and never reassigned
// within the room. A different connection alone is not a handoff.
struct RelayRoles {
    physics::PlayerId first{},second{};
    bool allows(std::uint32_t stage,physics::PlayerId peer)const{
        if(!peer)return false;
        switch(stage){
            case 0:return true;
            case 1:return first&&peer==first;
            case 3:return first&&peer!=first;
            case 4:return second&&peer==second;
            default:return false;
        }
    }
    void complete(std::uint32_t stage,physics::PlayerId peer){
        if(!allows(stage,peer))return;
        if(stage==0)first=peer;
        if(stage==3)second=peer;
    }
};
// A cooperative contract follows physical cargo, not a particular cab.
// Only cargo goals are supported. Individual-vehicle integrity and medal
// policies are deliberately rejected rather than silently ignored.
class CoopCargo {
    std::vector<maps::Goal> goals_;
    std::uint64_t limit_{},elapsed_{},hold_{};
    std::uint32_t completed_{};
    maps::Result result_=maps::Result::running;
    std::optional<RelayRoles> relay_;
    explicit CoopCargo(const maps::Definition& map):goals_(map.goals),
        limit_(static_cast<std::uint64_t>(std::ceil(map.time_limit*120))){
        if(is_cooperative_relay(map))relay_.emplace();
    }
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
    bool relay()const{return relay_.has_value();}
    physics::BodyId pickup_target(physics::PlayerId peer=0)const{
        const auto* goal=active_goal();
        if(!goal||goal->condition==maps::CargoCondition::released||
           (relay_&&peer&&!relay_->allows(completed_,peer)))return 0;
        return goal->body;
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
        physics::PlayerId owner=0;
        bool multiple=false;
        for(const auto& [id,v]:arena.vehicles())if(v.cargo_attached(g.body)){
            attached=true;multiple|=owner!=0;owner=id;
        }
        const bool authorized=attached&&(!relay_||(!multiple&&relay_->allows(completed_,owner)));
        const bool condition=g.condition==maps::CargoCondition::any||
            (g.condition==maps::CargoCondition::attached?authorized:arena.vehicles().begin()->second.cargo_free(g.body));
        const auto delta=physics::operator-(body->pose().center,g.center);
        if(!condition||std::hypot(delta.x,delta.z)>g.radius||std::abs(delta.y)>g.vertical||
            physics::norm(body->velocity())>g.max_speed){hold_=0;return;}
        ++hold_;
        if(hold_>=static_cast<std::uint64_t>(std::ceil(g.dwell*120))){
            if(relay_&&g.condition==maps::CargoCondition::attached)relay_->complete(completed_,owner);
            hold_=0;if(++completed_==goals_.size())result_=maps::Result::success;
        }
    }
};
}
