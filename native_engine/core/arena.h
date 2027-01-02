#pragma once
#include "map_definition.h"
#include "player_id.h"
#include "sandbox_placement.h"
namespace cv::physics {
struct ArenaReport {WorldReport world;std::map<PlayerId,VehicleReport> vehicles;std::uint64_t tick{};};
// One authoritative world and one fixed tick per all participants.
// Vehicles retain their original blueprints, independent controls and energy.
class Arena {
    std::shared_ptr<World> world_;
    Ground ground_;
    std::map<PlayerId,Vehicle> vehicles_;
    std::set<BodyId> towable_;
    std::map<PlayerId,unsigned> teams_;
    std::uint64_t tick_{};
    BodyId sandbox_next_=900000;
    std::vector<play::SandboxObject> sandbox_objects_;
    std::vector<std::pair<PlayerId,PulseTrace>> shot_scratch_;
    bool shared_hull_=false;
    PlayerId sandbox_operator_{};
    std::size_t sandbox_base_bridges_{},sandbox_base_objects_{};
    Arena(World w,Ground g):world_(std::make_shared<World>(std::move(w))),ground_(std::move(g)){}
public:
    Arena(Arena&&)=default;
    Arena& operator=(Arena&&)=default;
    Arena(const Arena&)=delete;
    Arena& operator=(const Arena&)=delete;
    static std::optional<Arena> create(const maps::Definition& map={}){
        auto w=maps::compile_world(map);auto g=maps::ground(map);
        if(!w||!g)return std::nullopt;
        Arena arena(std::move(*w),std::move(*g));
        arena.sandbox_base_bridges_=map.bridges.size();arena.sandbox_base_objects_=map.objects.size();
        for(const auto& o:map.objects)if(!o.fixed&&o.prop.kind!=PropKind::platform)arena.towable_.insert(o.prop.id);
        return arena;
    }
    bool spawn(PlayerId player,const frame::Design& d,Vec3 origin,bool reverse_heading=false){
        if(!player||vehicles_.contains(player)||vehicles_.size()>=8||!maps::location(origin))return false;
        auto v=Vehicle::create_hybrid(d,origin,reverse_heading);
        if(!v||!v->join_world(world_))return false;
        v->towable_=towable_;vehicles_.emplace(player,std::move(*v));return true;
    }
    // Opt-in rules for a fixed offline roster. Reuse cab health for the
    // entire vehicle, including the usual knockout and fracture path.
    bool configure_training_hulls(unsigned hits,double cooldown){
        if(tick_||vehicles_.empty()||!hits||!std::isfinite(cooldown)||cooldown<=0)return false;
        for(auto& [id,v]:vehicles_){
            (void)id;
            v.collision_damage(false);
            for(auto& w:v.weapons_){
                w.interval=cooldown;
                w.damage=domain::find_spec("cab")->durability/hits;
            }
        }
        shared_hull_=true;
        return true;
    }
    double cab_health(PlayerId id)const{
        const auto* v=vehicle(id);
        return v?v->damage().health(v->cab_):0;
    }
    bool remove(PlayerId player){
        auto it=vehicles_.find(player);if(it==vehicles_.end())return false;
        if(!world_->remove_bodies(it->second.owned_bodies()))return false;
        vehicles_.erase(it);teams_.erase(player);return true;
    }
    bool set_team(PlayerId id,unsigned team){
        if(!vehicles_.contains(id)||team>8)return false;
        if(team==0)teams_.erase(id);else teams_[id]=team;
        return true;
    }
    bool allies(PlayerId a,PlayerId b)const{
        auto x=teams_.find(a),y=teams_.find(b);
        return x!=teams_.end()&&y!=teams_.end()&&x->second==y->second;
    }
#ifdef CV_NETWORK_TEST_HOOKS
    // Integration fixture only: reposition every owned rigid body together.
    // This is not a gameplay action or a wire command.
    bool test_place(PlayerId id,Vec3 center,Vec3 velocity={}){
        const auto* v=vehicle(id);if(!v||!finite(center))return false;
        const auto delta=center-v->body().pose().center;
        for(auto body_id:v->owned_bodies()){
            auto* body=world_->body(body_id);if(!body)return false;
            auto pose=body->pose();pose.center=pose.center+delta;
            if(!body->reset(pose,velocity))return false;
        }
        return true;
    }
#endif
    const World& world()const{return *world_;}
    const Ground& ground()const{return ground_;}
    const std::map<PlayerId,Vehicle>& vehicles()const{return vehicles_;}
    const Vehicle* vehicle(PlayerId id)const{auto i=vehicles_.find(id);return i==vehicles_.end()?nullptr:&i->second;}
    std::optional<PlayerId> owner(BodyId id)const{
        for(const auto& [player,v]:vehicles_)if(v.clusters_.contains(id))return player;
        return std::nullopt;
    }
    // Temporary construction belongs to the arena, never a vehicle.
    std::string sandbox_command(PlayerId player,std::string_view action,std::string_view payload,PlayerId operator_id=0,bool dedicated=false){
        if(!operator_id)operator_id=player;
        auto it=vehicles_.find(player);
        if(it==vehicles_.end()||(!dedicated&&(!vehicles_.contains(operator_id)||(sandbox_operator_&&sandbox_operator_!=operator_id)||
           (player!=operator_id&&action!="lan_sandbox_spawn")))||(dedicated&&action!="lan_sandbox_spawn"))return "Only the connected room host can build";
        auto& v=it->second;
        if(action=="lan_sandbox_spawn"){
            const auto kind=payload.substr(0,payload.find(':'));
            const bool bridge=kind=="bridge_short"||kind=="bridge_long";
            const auto live_objects=static_cast<std::size_t>(std::count_if(sandbox_objects_.begin(),sandbox_objects_.end(),[](const auto& item){return !item.bridge;}));
            if(!bridge&&sandbox_base_objects_+live_objects>=128)return "Sandbox object limit reached";
            const auto result=play::sandbox_place(v,ground_,sandbox_next_,sandbox_objects_,sandbox_base_bridges_,payload);
            if(result=="Temporary object placed"){
                if(!dedicated)sandbox_operator_=operator_id;
                const auto& item=sandbox_objects_.back();
                if(!item.fixed){
                    const auto count=item.bridge?item.bridge->segments:1u;
                    for(unsigned i=0;i<count;++i)std::erase(v.props_,item.id+i);
                }
                if(!item.fixed&&!item.bridge){
                    towable_.insert(item.id);
                    for(auto& [id,vehicle]:vehicles_){(void)id;vehicle.towable_.insert(item.id);}
                }
            }
            return result;
        }
        if(!payload.empty())return "Invalid sandbox command";
        return sandbox_cleanup(action);
    }
    // Local server operator only. Membership is checked by the caller.
    std::string sandbox_cleanup(std::string_view action){
        if(action!="lan_sandbox_remove"&&action!="lan_sandbox_clear")return "Invalid sandbox command";
        if(sandbox_objects_.empty())return "No temporary objects";
        const auto remove=[&](const play::SandboxObject& item){
            bool ok=false;
            if(item.fixed)ok=world_->remove_obstacle(item.id);
            else{
                std::set<BodyId> ids;
                const auto count=item.bridge?item.bridge->segments:1u;
                for(unsigned i=0;i<count;++i){
                    const auto id=item.id+i;
                    if(!world_->body(id)||owner(id))return false;
                    ids.insert(id);
                }
                const auto external=[&](const auto& links,bool own){
                    for(const auto& j:links){
                        if(j.broken)continue;
                        const bool a=ids.contains(j.a),b=ids.contains(j.b);
                        if(!a&&!b)continue;
                        if(own&&((a&&b)||(a&&!j.b)||(b&&!j.a)))continue;
                        return true;
                    }
                    return false;
                };
                if(external(world_->pins(),item.bridge.has_value())||external(world_->ropes(),item.bridge.has_value())||
                   external(world_->actuators(),false)||external(world_->springs(),false))return false;
                ok=world_->remove_bodies(ids);
            }
            if(ok&&!item.fixed&&!item.bridge){
                towable_.erase(item.id);
                for(auto& [id,vehicle]:vehicles_){(void)id;vehicle.towable_.erase(item.id);}
            }
            return ok;
        };
        if(action=="lan_sandbox_remove"){
            if(!remove(sandbox_objects_.back()))return "Release attached object before removal";
            sandbox_objects_.pop_back();return "Temporary object removed";
        }
        std::erase_if(sandbox_objects_,remove);
        return sandbox_objects_.empty()?"Temporary objects cleared":"Attached temporary objects retained";
    }
    std::size_t sandbox_count()const{return sandbox_objects_.size();}
    // Append only original descriptors, never current body transforms.
    maps::Definition sandbox_layout(maps::Definition base)const{
        for(const auto& item:sandbox_objects_){
            if(item.bridge)base.bridges.push_back(*item.bridge);
            else base.objects.push_back(item.definition);
        }
        return base;
    }
    // Host-only commands; caller supplies the authenticated player's ID.
    bool winch_attach(PlayerId player,PartId part,BodyId cargo=0){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.winch_attach(part,cargo);
    }
    // Local scenario setup: reproducible partial damage to two surviving
    // chassis blocks. No arbitrary part-damage command on the network.
    bool prepare_service_damage(PlayerId player){
        auto it=vehicles_.find(player);if(it==vehicles_.end())return false;
        auto& v=it->second;
        if(!v.cab_operational())return false;
        unsigned count=0;
        for(const auto& p:v.design().parts){
            if(p.kind!="block"||v.damage().health(p.id)<1)continue;
            const auto amount=std::min(20.0,domain::find_spec(p.kind)->durability*0.4);
            if(!v.hit_part(p.id,amount))return false;
            if(++count==2)return true;
        }
        return false;
    }
    // Offline workshop scenario setup: destroy a driven wheel using
    // normal damage and fracture. No network action exposes this method.
    bool prepare_overhaul_damage(PlayerId player){
        auto it=vehicles_.find(player);if(it==vehicles_.end())return false;
        auto& v=it->second;
        for(const auto& p:v.design().parts)if(p.kind=="wheel_drive"&&v.damage().health(p.id)>0)
            return v.hit_part(p.id,10000)&&v.damage().destroyed().contains(p.id)&&v.cab_operational();
        return false;
    }
    // One transactional workshop replacement using the original validated
    // blueprint. Only an offline session can purchase this operation.
    // Rebuild upright at the specified pad; all owned fragments must be
    // stationary and nearby, with no external live constraints.
    bool workshop_ready(PlayerId player,Vec3 station,bool allow_disabled=false)const{
        auto it=vehicles_.find(player);
        if(it==vehicles_.end()||!maps::location(station))return false;
        const auto& v=it->second;
        if((!allow_disabled&&!v.cab_operational())||v.energy_.in_tick()||v.damage_.destroyed().empty())return false;
        const auto ids=v.owned_bodies();if(ids.empty())return false;
        for(auto id:ids){
            const auto* body=world_->body(id);if(!body)return false;
            const auto delta=body->pose().center-station;
            if(std::hypot(delta.x,delta.z)>4||std::abs(delta.y)>3||
               norm(body->velocity())>0.5||norm(body->angular_velocity())>0.3)return false;
        }
        const auto external=[&](const auto& links){
            for(const auto& link:links)if(!link.broken&&(ids.contains(link.a)!=ids.contains(link.b)))return true;
            return false;
        };
        return !(external(world_->pins())||external(world_->actuators())||external(world_->ropes())||external(world_->springs()));
    }
private:
    std::optional<Vehicle> workshop_candidate(PlayerId player,Vec3 station,bool allow_disabled)const{
        if(!workshop_ready(player,station,allow_disabled))return std::nullopt;
        const auto& v=vehicles_.at(player);
        const auto ids=v.owned_bodies();
        frame::Design design;if(v.hybrid_)design=*v.hybrid_;else design.blocks=v.design_;
        auto replacement=Vehicle::create_hybrid(design,station);
        if(!replacement)return std::nullopt;
        // The live shared pointer is retained for every other vehicle.
        // On failed admission no bodies, credits or constraints change.
        auto staged=std::make_shared<World>(*world_);
        if(!staged->remove_bodies(ids)||!replacement->join_world(staged))return std::nullopt;
        replacement->towable_=towable_;
        replacement->collision_damage_=v.collision_damage_;
        return replacement;
    }
public:
    // Quote and commit use the same staged admission path. A quote never
    // changes live body IDs, contacts or constraints.
    bool workshop_can_rebuild(PlayerId player,Vec3 station,bool allow_disabled=false)const{
        return workshop_candidate(player,station,allow_disabled).has_value();
    }
    bool workshop_overhaul(PlayerId player,Vec3 station,bool allow_disabled=false){
        auto replacement=workshop_candidate(player,station,allow_disabled);
        if(!replacement)return false;
        *world_=std::move(*replacement->world_);
        replacement->world_=world_;
        vehicles_.at(player)=std::move(*replacement);
        return true;
    }
    // Offline scenario setup only. Use actual damage/fracture, not a
    // detached cargo proxy. No corresponding network command is exposed.
    bool disable_recovery_cab(PlayerId player){
        auto it=vehicles_.find(player);if(it==vehicles_.end())return false;
        auto& v=it->second;
        return v.cab_operational()&&v.hit_part(v.cab_,10000)&&!v.cab_operational()&&world_->body(v.root_id());
    }
    // The destroyed cab may retain root identity. Recover the largest
    // surviving wheel-bearing chassis, not the cab fragment.
    BodyId recovery_body(PlayerId player)const{
        const auto* v=vehicle(player);
        if(!v||v->cab_operational())return 0;
        BodyId best=0;double mass=0;
        for(const auto& wheel:v->wheels()){
            const auto* body=world_->body(wheel.owner);
            if(!body||body->inverse_mass()<=0)continue;
            const auto m=1.0/body->inverse_mass();
            if(m>mass||(m==mass&&wheel.owner<best)){best=wheel.owner;mass=m;}
        }
        return best;
    }
    // Explicit recovery attachment: never widen the ordinary cargo list
    // permanently and never allow towing an operational rival or self.
    bool recovery_attach(PlayerId player,PartId part,PlayerId casualty){
        if(player==casualty)return false;
        auto source=vehicles_.find(player),target=vehicles_.find(casualty);
        if(source==vehicles_.end()||target==vehicles_.end()||target->second.cab_operational())return false;
        auto& v=source->second;const auto body=recovery_body(casualty);
        if(!world_->body(body)||!v.cargo_free(body))return false;
        const bool inserted=v.towable_.insert(body).second;
        const bool attached=v.winch_attach(part,body);
        if(inserted)v.towable_.erase(body);
        return attached;
    }
    bool winch_target(PlayerId player,PartId part,double length){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.winch_target(part,length);
    }
    bool winch_release(PlayerId player,PartId part){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.winch_release(part);
    }
    bool grip_close(PlayerId player,PartId part,BodyId cargo=0){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.grip_close(part,cargo);
    }
    bool grip_open(PlayerId player,PartId part){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.grip_open(part);
    }
    bool mechanism_fraction(PlayerId player,PartId part,double fraction){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.mechanism_fraction(part,fraction);
    }
    bool mechanism_hold(PlayerId player,PartId part){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.mechanism_hold(part);
    }
    bool shift(PlayerId player,int direction){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.shift(direction);
    }
    bool at_service_pad(PlayerId player,Vec3 station)const{
        const auto* v=vehicle(player);if(!v||!finite(station))return false;
        const auto& b=v->body();const auto delta=b.pose().center-station;
        return std::hypot(delta.x,delta.z)<=4&&std::abs(delta.y)<=3&&
           norm(b.velocity())<=0.5&&norm(b.angular_velocity())<=0.3;
    }
    double service(PlayerId player,Vec3 station,double budget,PartId only=0){
        if(!at_service_pad(player,station))return 0;
        return vehicles_.at(player).repair_attached(budget,only);
    }
    unsigned service_reserve(PlayerId player,Vec3 station,unsigned units){
        if(!at_service_pad(player,station))return 0;
        return vehicles_.at(player).restock_reserve(units);
    }
    bool fire_group(PlayerId player,unsigned group){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.fire_group(group);
    }
    bool reload_group(PlayerId player,unsigned group){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.reload_group(group);
    }
    // A sighting is separate from a firing solution. The observation ray
    // starts above the cab and ends at the other cab, including on custom builds.
    std::optional<Vec3> sighting(PlayerId from,PlayerId to)const{
        const auto* observer=vehicle(from);
        const auto* target=vehicle(to);
        if(!observer||!target||from==to||!observer->cab_operational()||!target->cab_operational())return std::nullopt;
        const auto cab=[](const Vehicle& v){
            for(const auto& part:v.design_.parts)if(part.id==v.cab_){
                const auto p=part.anchor;
                return v.body().world_point({double(p.x),double(p.y),double(p.z)});
            }
            return v.body().pose().center;
        };
        const auto eye=cab(*observer)+rotate(observer->body().pose().rotation,{0,0.75,0});
        const auto delta=cab(*target)-eye;
        const double distance=norm(delta);
        if(distance<1e-6||distance>64)return std::nullopt;
        const auto ray=trace_scene(*world_,ground_,eye,delta/distance,distance,observer->root_);
        if(owner(ray.target)!=to)return std::nullopt;
        return target->body().pose().center;
    }
    // Group zero probes every turret, just like request_traverse.
    bool clear_turret_lane(PlayerId from,PlayerId to,unsigned group,std::optional<double> elevation={})const{
        const auto* shooter=vehicle(from);
        const auto* target=vehicle(to);
        if(!shooter||!target||from==to||allies(from,to)||!target->cab_operational())return false;
        auto goal=TurretAim::at(target->body().pose().center);
        goal.elevation=elevation;
        for(const auto& sight:shooter->turret_sights(group,ground(),goal))
            if(owner(sight.ray.target)==to)return true;
        return false;
    }
    void request_traverse(PlayerId player,unsigned group,TurretAim aim){
        auto it=vehicles_.find(player);
        if(it!=vehicles_.end())it->second.request_traverse(group,aim);
    }
    bool aim_weapon(PlayerId player,PartId part,double yaw){
        auto it=vehicles_.find(player);return it!=vehicles_.end()&&it->second.aim_weapon(part,yaw);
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
        // Resolve every player's pulse against the same post-step scene
        // before any pulse damage changes topology.
        auto& shots=shot_scratch_;shots.clear();
        for(auto& [id,v]:vehicles_){
            auto batch=v.collect_pulses(ground_,dt);out.vehicles.at(id).pulses=batch.size();out.vehicles.at(id).pulse_activations=v.activations_;
            for(const auto& shot:batch)shots.emplace_back(id,shot);
            out.vehicles.at(id).pulse_events=std::move(batch);
        }
        for(const auto& [id,shot]:shots){
            auto& source=vehicles_.at(id);
            const auto target_team=owner(shot.target);
            if(target_team&&allies(id,*target_team))continue;
            if(!source.apply_pulse(shot))continue;
            ++out.vehicles.at(id).pulse_hits;
            if(auto target=owner(shot.target);target&&*target!=id){
                auto& victim=vehicles_.at(*target);
                const bool damaged=shared_hull_?victim.hit_part(victim.cab_,shot.damage):
                    victim.hit_at(shot.target,shot.end,shot.damage);
                if(damaged){
                    ++out.vehicles.at(*target).damage_events;
                    ++out.vehicles.at(id).damaging_hits;
                }
            }
        }
        out.world=std::move(*report);out.tick=++tick_;return out;
    }
};
}
