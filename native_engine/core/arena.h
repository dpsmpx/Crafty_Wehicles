#pragma once
#include "map_definition.h"
namespace cv::physics {
using PlayerId=std::uint32_t;
struct ArenaReport {WorldReport world;std::map<PlayerId,VehicleReport> vehicles;std::uint64_t tick{};};
// One authoritative world and one fixed tick per all participants.
// Vehicles retain their original blueprints, independent controls and energy.
class Arena {
    std::shared_ptr<World> world_;
    Ground ground_;
    std::map<PlayerId,Vehicle> vehicles_;
    std::uint64_t tick_{};
    Arena(World w,Ground g):world_(std::make_shared<World>(std::move(w))),ground_(std::move(g)){}
public:
    Arena(Arena&&)=default;
    Arena& operator=(Arena&&)=default;
    Arena(const Arena&)=delete;
    Arena& operator=(const Arena&)=delete;
    static std::optional<Arena> create(const maps::Definition& map={}){
        auto w=maps::compile_world(map);auto g=maps::ground(map);
        if(!w||!g)return std::nullopt;
        return Arena(std::move(*w),std::move(*g));
    }
    bool spawn(PlayerId player,const frame::Design& d,Vec3 origin){
        if(!player||vehicles_.contains(player)||vehicles_.size()>=8||!maps::location(origin))return false;
        auto v=Vehicle::create_hybrid(d,origin);
        if(!v||!v->join_world(world_))return false;
        vehicles_.emplace(player,std::move(*v));return true;
    }
    bool remove(PlayerId player){
        auto it=vehicles_.find(player);if(it==vehicles_.end())return false;
        if(!world_->remove_bodies(it->second.owned_bodies()))return false;
        vehicles_.erase(it);return true;
    }
    const World& world()const{return *world_;}
    const Ground& ground()const{return ground_;}
    const std::map<PlayerId,Vehicle>& vehicles()const{return vehicles_;}
    const Vehicle* vehicle(PlayerId id)const{auto i=vehicles_.find(id);return i==vehicles_.end()?nullptr:&i->second;}
    std::optional<PlayerId> owner(BodyId id)const{
        for(const auto& [player,v]:vehicles_)if(v.clusters_.contains(id))return player;
        return std::nullopt;
    }
    bool hit(BodyId id,Vec3 point,double amount){
        auto p=owner(id);return p&&vehicles_.at(*p).hit_at(id,point,amount);
    }
    bool impulse(BodyId id,Vec3 j,Vec3 point){auto* b=world_->body(id);return b&&b->add_impulse(j,point);}
    std::optional<ArenaReport> step(const std::map<PlayerId,DriverInput>& inputs={}){
        constexpr double dt=1.0/120;
        for(const auto& [id,c]:inputs)if(!vehicles_.contains(id)||!std::isfinite(c.throttle)||!std::isfinite(c.steer)||std::abs(c.throttle)>1||std::abs(c.steer)>1)return std::nullopt;
        ArenaReport out;
        for(auto& [id,v]:vehicles_){
            auto r=v.prepare_step(dt,inputs.contains(id)?inputs.at(id):DriverInput{},ground_);
            if(!r)return std::nullopt;
            out.vehicles.emplace(id,std::move(*r));
        }
        auto report=world_->step(dt,{0,-9.81,0},&ground_);if(!report)return std::nullopt;
        for(auto& [id,v]:vehicles_)v.finish_step(out.vehicles.at(id),*report);
        out.world=std::move(*report);out.tick=++tick_;return out;
    }
};
}
