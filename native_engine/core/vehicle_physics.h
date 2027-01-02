#pragma once
#include "scene_wheel_contact.h"
#include "map_objects.h"
#include "logic_runtime.h"
#include "transmission.h"
#include "fracture.h"
#include "frame_fracture.h"
#include "frame_multi.h"
#include "thermal_runtime.h"
#include "combat_pulse.h"
#include "vehicle_telemetry.h"
#include "vehicle_step_scratch.h"
namespace cv::physics {
// A bearing is parallel for all mounts. A point converges from each mount.
struct TurretAim {
    Vec3 world{};
    bool point{};
    // Only the gunner view commands world elevation. Legacy bearings stay
    // level relative to the mount, including side-mounted turrets.
    std::optional<double> elevation{};
    static constexpr double degree=3.14159265358979323846/180;
    static constexpr double depression=-10*degree,raise_limit=20*degree;
    static TurretAim camera(double yaw){return {{-std::sin(yaw),0,-std::cos(yaw)},false};}
    static TurretAim at(Vec3 position){return {position,true};}
};
struct TurretSight {PulseTrace ray;bool ready;double remaining;PartId part;};
class Arena;
class Vehicle {
    friend class Arena;
    std::shared_ptr<World> world_;
    bool shared_=false;
    domain::Blueprint design_;
    std::optional<frame::Design> hybrid_;
    frame::FrameDamage frame_damage_;
    std::map<frame::Id,BodyId> beam_owners_;
    std::vector<frame::BeamGeometry> beam_geometry_;
    std::map<frame::Id,double> beam_health_;
    runtime::Heat heat_;
    std::vector<PartId> generators_,radiators_;
    bool collision_damage_=true;
    Damage damage_;
    std::map<BodyId,domain::Cluster> clusters_;
    std::map<PartId,BodyId> owners_;
    struct LinkPorts {bool actuator;std::size_t index;PartId a,b;};
    std::vector<LinkPorts> link_ports_;
    struct FlexPorts {bool rope;std::size_t index;frame::Id a,b;};
    std::vector<FlexPorts> flex_ports_;
    PartId cab_{};
    std::set<BodyId> towable_;
    struct Winch {
        PartId id{};Vec3 mount{};double draw{};
        std::optional<std::size_t> rope;
        BodyId cargo{};
        double target{},power{},last_dt=1.0/120;
        unsigned reel_in{},reel_out{};
    };
    std::vector<Winch> winches_;
    struct Gripper {
        PartId id{};Vec3 mount{},forward{};double draw{};unsigned channel{};
        std::optional<std::size_t> joint;
        BodyId cargo{},requested{};
        bool queued{},last_signal{};
        double power{};
    };
    std::vector<Gripper> grippers_;
    struct Weapon {
        PartId id{};Vec3 mount{},forward{},up{};unsigned group=1,loaded{},reserve{},capacity{},reserve_limit{};
        double damage{},interval{},range{},reload_time{},cooldown{},reload{},aim{},elevation{};
        bool powered{},turret{},orb{};
    };
    std::vector<Weapon> weapons_;
    static constexpr double pulse_cost=2.0;
    struct Traverse {unsigned group;TurretAim aim;};
    std::optional<Traverse> traverse_;
    struct TurretAngles {double yaw,elevation;};
    static Vec3 shot_direction(const Weapon& w,const Body& body,TurretAngles angles){
        auto local=w.forward;
        if(w.turret){
            local=rotate(rotation_delta(w.up,angles.yaw),local);
            if(angles.elevation!=0)local=local*std::cos(angles.elevation)+w.up*std::sin(angles.elevation);
        }
        return rotate(body.pose().rotation,local);
    }
    static std::optional<TurretAngles> mount_angles(const Weapon& w,const Body& body,TurretAim aim){
        auto delta=aim.point?aim.world-body.world_point(w.mount):aim.world;
        if(aim.elevation){
            const auto pitch=std::clamp(*aim.elevation,TurretAim::depression,TurretAim::raise_limit);
            delta.y=std::hypot(delta.x,delta.z)*std::tan(pitch);
        }
        const auto local=rotate(conjugate(body.pose().rotation),delta);
        const auto x=dot(local,cross(w.up,w.forward)),z=dot(local,w.forward);
        const auto horizontal=std::hypot(x,z);
        if(!finite(local)||horizontal<1e-6)return std::nullopt;
        const auto elevation=aim.elevation?std::atan2(dot(local,w.up),horizontal):0.0;
        return TurretAngles{std::atan2(x,z),std::clamp(elevation,TurretAim::depression,TurretAim::raise_limit)};
    }
    void traverse(Weapon& w,double dt){
        double elevation=0;
        if(traverse_&&(!traverse_->group||w.group==traverse_->group)){
            const auto* mount=world_->body(owners_.at(w.id));
            if(!mount)return;
            if(auto goal=mount_angles(w,*mount,traverse_->aim)){
                const auto turn=2*std::acos(-1.0),limit=75*TurretAim::degree*dt;
                const auto error=std::remainder(goal->yaw-w.aim,turn);
                w.aim=std::remainder(w.aim+std::clamp(error,-limit,limit),turn);
                elevation=goal->elevation;
            }
        }
        // Releasing the scope or switching groups also returns the barrel
        // to neutral through the drive, without snapping during a shot.
        const auto step=35*TurretAim::degree*dt;
        w.elevation+=std::clamp(elevation-w.elevation,-step,step);
    }
    bool pulse_ready(const Weapon& w)const{
        return w.loaded&&w.reload<=0&&w.cooldown<=0&&heat_.factor(w.id)>0&&
               (!w.powered||energy_.has_stored(w.id,pulse_cost));
    }
    unsigned fire_requests_{},reload_requests_{};
    std::vector<PartId> emitted_;
    std::vector<PulseTrace> traces_;
    std::vector<PulseOrb> orbs_;
    std::size_t activations_{};
    Weapon* weapon(PartId id){
        auto it=std::find_if(weapons_.begin(),weapons_.end(),[&](const auto& w){return w.id==id;});
        return it==weapons_.end()?nullptr:&*it;
    }
    void update_weapons(double dt,const std::set<BodyId>& connected,bool cab_alive){
        emitted_.clear();activations_=0;
        for(auto& t:traces_)t.life-=dt;
        std::erase_if(traces_,[](const auto& t){return t.life<=0;});
        for(auto& w:weapons_){
            w.cooldown=std::max(0.0,w.cooldown-dt);
            if(!cab_alive||!energy_.alive(w.id)||!connected.contains(owners_.at(w.id)))continue;
            if(w.turret)traverse(w,dt);
            if(w.reload>0){
                w.reload=std::max(0.0,w.reload-dt);
                if(w.reload==0){
                    const auto n=std::min(w.capacity-w.loaded,w.reserve);
                    w.loaded+=n;w.reserve-=n;
                }
                continue;
            }
            const unsigned bit=1u<<(w.group-1);
            if((reload_requests_&bit)||((fire_requests_&bit)&&w.loaded==0)){
                if(w.loaded<w.capacity&&w.reserve>0)w.reload=w.reload_time;
                continue;
            }
            const double thermal=heat_.factor(w.id);
            if(w.cooldown>0)heat_.load(w.id,0.65);
            if(!(fire_requests_&bit)||w.cooldown>0||w.loaded==0||thermal<=0)continue;
            if(w.orb&&orbs_.size()+emitted_.size()>=64)continue;
            if(w.powered&&!energy_.spend_stored(w.id,pulse_cost))continue;
            --w.loaded;w.cooldown=w.interval/std::max(0.25,thermal*energy_.health(w.id));
            heat_.load(w.id,1);emitted_.push_back(w.id);
        }
        traverse_.reset();
        activations_=emitted_.size();
        fire_requests_=reload_requests_=0;
    }
    std::vector<PulseTrace> collect_pulses(const Ground& ground,double dt){
        std::vector<PulseTrace> hits;hits.reserve(emitted_.size()+orbs_.size());
        const auto record=[&](PulseTrace pulse){
            if(traces_.size()>=128)traces_.erase(traces_.begin());
            traces_.push_back(pulse);hits.push_back(pulse);
        };
        for(auto& orb:orbs_)if(auto hit=advance_orb(orb,*world_,ground,dt))record(*hit);
        std::erase_if(orbs_,[](const auto& orb){return orb.remaining<=0;});
        for(auto id:emitted_){
            auto* w=weapon(id);if(!w||!energy_.alive(id)||!energy_.alive(cab_))continue;
            const auto* b=world_->body(owners_.at(id));if(!b)continue;
            const auto direction=shot_direction(*w,*b,{w->aim,w->elevation});
            const auto start=b->world_point(w->mount);
            const auto damage=w->damage*energy_.health(id);
            if(w->orb)orbs_.push_back({start,start,direction,w->range,damage});
            else record(trace_pulse(*world_,ground,start,direction,w->range,damage));
        }
        emitted_.clear();return hits;
    }
    bool apply_pulse(const PulseTrace& pulse){
        if(!pulse.target||clusters_.contains(pulse.target))return false;
        auto* b=world_->body(pulse.target);if(!b)return false;
        const auto d=pulse.end-pulse.start;
        if(norm(d)>1e-8)b->add_impulse(d/norm(d)*std::min(5.0,pulse.damage*0.05),pulse.end);
        return true;
    }
    Gripper* gripper(PartId id){
        auto it=std::find_if(grippers_.begin(),grippers_.end(),[&](const auto& g){return g.id==id;});
        return it==grippers_.end()?nullptr:&*it;
    }
    struct GripHit {BodyId id{};Vec3 point{};};
    std::optional<GripHit> grip_candidate(const Gripper& g,BodyId requested)const{
        const auto owner=owners_.at(g.id);const auto* chassis=world_->body(owner);
        if(!chassis)return std::nullopt;
        const auto axis=rotate(chassis->pose().rotation,g.forward);
        const auto start=chassis->world_point(g.mount)+axis*0.51;
        double nearest=0.85;std::optional<GripHit> best;
        const auto cast=[&](BodyId id,const Box& box){
            if(auto h=ray_box(box,start,axis,nearest);h&&h->distance<nearest){
                nearest=h->distance;best=GripHit{id,h->point};
            }
        };
        for(const auto& [id,box]:world_->obstacles())cast(id,box);
        for(const auto& [id,body]:world_->bodies())for(const auto& box:collider(body).boxes)cast(id,box);
        if(!best||(requested&&best->id!=requested)||!cargo_available(best->id))return std::nullopt;
        const auto* body=world_->body(best->id);
        if(body->inverse_mass()<1.0/250||norm(body->point_velocity(best->point)-chassis->point_velocity(best->point))>1.5)return std::nullopt;
        return best;
    }
    void update_grippers(double dt,const std::set<BodyId>& connected,bool cab_alive){
        for(auto& g:grippers_){
            g.power=0;
            const bool usable=cab_alive&&energy_.alive(g.id)&&connected.contains(owners_.at(g.id));
            if(g.channel){
                const bool signal=logic_.read(g.channel)>=0.5;
                if(signal&&!g.last_signal){g.queued=true;g.requested=0;}
                if(!signal){g.queued=false;if(g.joint)world_->release_grip(*g.joint);}
                g.last_signal=signal;
            }
            if(!usable){g.queued=false;if(g.joint)world_->release_grip(*g.joint);continue;}
            if(g.joint&&!world_->actuators().at(*g.joint).broken){
                const auto& j=world_->actuators().at(*g.joint);
                if(j.a!=owners_.at(g.id)||j.b!=g.cargo||!world_->body(g.cargo)){
                    world_->release_grip(*g.joint);continue;
                }
                g.power=energy_.consume(g.id,g.draw*dt)*heat_.factor(g.id)*energy_.health(g.id);
                if(g.power<0.25){world_->release_grip(*g.joint);continue;}
                heat_.load(g.id,g.power);
                world_->grip_strength(*g.joint,6000*g.power*dt);
                continue;
            }
            if(!g.queued)continue;
            g.queued=false;
            auto hit=grip_candidate(g,g.requested);if(!hit)continue;
            g.power=energy_.consume(g.id,g.draw*dt)*heat_.factor(g.id)*energy_.health(g.id);
            if(g.power<0.25)continue;
            auto slot=world_->grip(owners_.at(g.id),hit->id,hit->point,6000*g.power*dt,g.joint);
            if(slot){g.joint=slot;g.cargo=hit->id;heat_.load(g.id,g.power);}
        }
    }
    Winch* winch(PartId id){
        auto it=std::find_if(winches_.begin(),winches_.end(),[&](const auto& w){return w.id==id;});
        return it==winches_.end()?nullptr:&*it;
    }
    bool cargo_available(BodyId id)const{
        if(!towable_.contains(id)||!world_->body(id)||clusters_.contains(id))return false;
        const auto bound=[&](const auto& joints){return std::any_of(joints.begin(),joints.end(),[&](const auto& j){return !j.broken&&(j.a==id||j.b==id);});};
        return !bound(world_->pins())&&!bound(world_->actuators())&&!bound(world_->ropes())&&!bound(world_->springs());
    }
    void update_winches(double dt,const std::set<BodyId>& connected,bool cab_alive){
        for(auto& w:winches_){
            w.power=0;w.last_dt=dt;
            if(!w.rope)continue;
            const auto& rope=world_->ropes().at(*w.rope);
            if(rope.broken)continue;
            if(!cab_alive||!energy_.alive(w.id)||!connected.contains(owners_.at(w.id))||
               rope.a!=owners_.at(w.id)||rope.b!=w.cargo||!world_->body(w.cargo)){
                world_->release_rope(*w.rope);continue;
            }
            if(w.reel_in||w.reel_out){
                if(logic_.enabled()){
                    const double in=logic_.read(w.reel_in),out=logic_.read(w.reel_out);
                    w.target=in>out+0.01?0.6:out>in+0.01?8.0:rope.length;
                }else w.target=rope.length;
            }
            const double delta=w.target-rope.length;
            if(std::abs(delta)<1e-8)continue;
            const double thermal=heat_.factor(w.id);
            if(thermal<=0)continue;
            const double fraction=energy_.consume(w.id,w.draw*dt);
            w.power=fraction*thermal*energy_.health(w.id);
            heat_.load(w.id,fraction);
            const double travel=0.8*dt*w.power;
            world_->set_rope_length(*w.rope,std::clamp(rope.length+std::clamp(delta,-travel,travel),0.6,8.0));
        }
    }
    std::set<BodyId> attached_groups()const{
        std::set<BodyId> visited{root_};
        std::vector<BodyId> queue{root_};
        for(std::size_t i=0;i<queue.size();++i){
            const auto follow=[&](const auto& links){
                for(const auto& j:links)if(!j.broken&&j.b&&(j.a==queue[i]||j.b==queue[i])){
                    auto other=j.a==queue[i]?j.b:j.a;
                    if(clusters_.contains(other)&&visited.insert(other).second)queue.push_back(other);
                }
            };
            follow(world_->pins());follow(world_->actuators());follow(world_->ropes());follow(world_->springs());
        }
        return visited;
    }
    void refresh_wheel_mount(WheelState& w,const domain::Index& ix,const std::map<PartId,BodyId>& owners,const Damage& damage,const Body& previous)const;
    bool apply_hybrid_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy,frame::FrameDamage next_frame);
    bool apply_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy);
    std::vector<BodyId> props_;
    BodyId root_{};
    runtime::Energy energy_;
    runtime::Logic logic_;
    Transmission transmission_;
    std::vector<WheelState> wheels_;
    VehicleStepScratch scratch_;
    struct Motor {runtime::Id id;double force,draw;bool electric;};
    std::vector<Motor> motors_;
    std::vector<runtime::Id> lamps_;
    std::vector<std::pair<runtime::Id,BodyId>> speed_sensors_,tilt_sensors_;
    struct DistanceSensor {PartId id;Vec3 mount,forward;};
    std::vector<DistanceSensor> distance_sensors_;
    runtime::SensorFrame last_sensors_;
    struct Mechanism {runtime::Id id;std::size_t joint;unsigned channel;double limit,draw,target;double last_load{},last_energy{};bool driver_steering{};double driver_gain=1;};
    std::vector<Mechanism> mechanisms_;
    std::vector<std::pair<runtime::Id,unsigned>> position_sensors_;
    double steer_{};
    Vehicle(World world,BodyId root,runtime::Energy energy,runtime::Logic logic,Transmission transmission)
        :world_(std::make_shared<World>(std::move(world))),root_(root),energy_(std::move(energy)),logic_(std::move(logic)),transmission_(std::move(transmission)){}
public:
    Vehicle(Vehicle&&)=default;
    Vehicle& operator=(Vehicle&&)=default;
    Vehicle(const Vehicle&)=delete;
    Vehicle& operator=(const Vehicle&)=delete;
    static std::optional<Vehicle> create(const domain::Blueprint& input,Vec3 origin={0,1,0},bool reverse_heading=false){
        return create_impl(input,origin,nullptr,reverse_heading);
    }
    static std::optional<Vehicle> create_hybrid(const frame::Design& input,Vec3 origin={0,1,0},bool reverse_heading=false){
        frame::Design d;
        if(frame::replace(d,input)!=frame::Fault::none)return std::nullopt;
        // Pure block designs continue to use full legacy articulation.
        if(d.beams.empty()&&d.nodes.empty())return create(d.blocks,origin,reverse_heading);
        return create_impl(d.blocks,origin,&d,reverse_heading);
    }
private:
    static std::optional<Vehicle> create_impl(const domain::Blueprint& input,Vec3 origin,const frame::Design* hybrid,bool reverse_heading);
public:
    const Body& body()const{return *world_->body(root_);}
    const std::optional<frame::Design>& hybrid_design()const{return hybrid_;}
    const frame::FrameDamage& frame_damage()const{return frame_damage_;}
    const runtime::Heat& thermal()const{return heat_;}
    void collision_damage(bool enabled){collision_damage_=enabled;}
    double beam_health(frame::Id id)const{
        if(frame_damage_.beams.contains(id))return 0;
        auto it=beam_health_.find(id);return it==beam_health_.end()?(beam_owners_.contains(id)?1:0):it->second;
    }
    bool hit_beam(frame::Id id,double amount){
        if(!std::isfinite(amount)||amount<=0||beam_health(id)<=0)return false;
        auto g=std::find_if(beam_geometry_.begin(),beam_geometry_.end(),[&](const auto& b){return b.id==id;});
        if(g==beam_geometry_.end())return false;
        const double next=std::max(0.0,beam_health(id)-amount/std::max(10.0,g->strength*10000));
        if(next==0)return break_beam(id);
        beam_health_[id]=next;return true;
    }
    // Localize a physical impact to the nearest surviving solid shape.
    // The part/beam is identified from its actual body's current transform.
    bool hit_at(BodyId owner,Vec3 point,double amount){
        const auto* b=world_->body(owner);
        if(!b||!finite(point)||!std::isfinite(amount)||amount<=0||!clusters_.contains(owner))return false;
        const auto q=conjugate(b->pose().rotation);
        const auto p=rotate(q,point-b->world_point({}));
        double best=1e30;PartId part=0;frame::Id beam=0;double armor=0;
        const auto box_distance=[&](Vec3 center,Vec3 half,const std::array<Vec3,3>& axes){
            const auto delta=p-center;
            Vec3 outside{std::max(0.0,std::abs(dot(delta,axes[0]))-half.x),std::max(0.0,std::abs(dot(delta,axes[1]))-half.y),std::max(0.0,std::abs(dot(delta,axes[2]))-half.z)};
            return dot(outside,outside)+1e-6*dot(delta,delta);
        };
        for(const auto& row:design_.parts)if(owners_.at(row.id)==owner&&energy_.alive(row.id)){
            if(std::any_of(wheels_.begin(),wheels_.end(),[&](const auto& w){return w.id==row.id;}))continue;
            const auto& spec=*domain::find_spec(row.kind);
            for(auto cell:domain::footprint(spec,row.anchor,row.yaw)){
                const auto d=box_distance({double(cell.x),double(cell.y),double(cell.z)},{0.5,0.5,0.5},{{{1,0,0},{0,1,0},{0,0,1}}});
                if(d<best){best=d;part=row.id;beam=0;armor=spec.armor;}
            }
        }
        for(const auto& g:beam_geometry_)if(beam_owners_.at(g.id)==owner&&beam_health(g.id)>0){
            const auto d=box_distance(g.shape.center,g.shape.half,g.shape.axes);
            if(d<best){best=d;part=0;beam=g.id;}
        }
        if(best>4)return false;
        if(part)return hit_part(part,amount/(1+armor/100));
        if(beam)return hit_beam(beam,amount);
        return false;
    }
    bool impulse(BodyId id,Vec3 j,Vec3 point){auto* b=world_->body(id);return b&&b->add_impulse(j,point);}
    const std::vector<frame::BeamGeometry>& beam_geometry()const{return beam_geometry_;}
    std::optional<BodyId> beam_owner(frame::Id id)const{
        auto i=beam_owners_.find(id);return i==beam_owners_.end()?std::nullopt:std::optional<BodyId>(i->second);
    }
    bool break_beam(frame::Id id){
        auto owner=beam_owner(id);
        if(!hybrid_||!owner||energy_.in_tick()||frame_damage_.beams.contains(id))return false;
        auto next=frame_damage_;next.beams.insert(id);
        return apply_hybrid_fracture(*owner,damage_,energy_,std::move(next));
    }
    bool break_node(frame::Id id){
        if(!hybrid_||energy_.in_tick()||frame_damage_.nodes.contains(id))return false;
        const auto it=std::find_if(hybrid_->nodes.begin(),hybrid_->nodes.end(),[&](const auto& n){return n.id==id;});
        if(it==hybrid_->nodes.end())return false;
        std::set<BodyId> affected;
        if(it->port&&energy_.alive(it->port->part))affected.insert(owners_.at(it->port->part));
        for(const auto& b:hybrid_->beams)if((b.a==id||b.b==id)&&!frame_damage_.beams.contains(b.id))affected.insert(beam_owners_.at(b.id));
        auto next=frame_damage_;next.nodes.insert(id);
        if(affected.empty()){frame_damage_=std::move(next);return true;}
        if(affected.size()!=1)return false;
        return apply_hybrid_fracture(*affected.begin(),damage_,energy_,std::move(next));
    }
    const domain::Blueprint& design()const{return design_;}
    const Damage& damage()const{return damage_;}
    std::optional<BodyId> part_owner(PartId id)const{
        auto i=owners_.find(id);return i==owners_.end()?std::nullopt:std::optional<BodyId>(i->second);
    }
    bool hit_part(PartId id,double amount){
        auto owner=part_owner(id);
        if(!owner||energy_.in_tick()||!energy_.alive(id))return false;
        auto next=damage_;auto e=energy_;
        if(!next.hit(id,amount)||!e.set_health(id,std::min(e.health(id),next.health(id))))return false;
        if(next.destroyed().contains(id)){
            if(hybrid_)return apply_hybrid_fracture(*owner,std::move(next),std::move(e),frame_damage_);
            return apply_fracture(*owner,std::move(next),std::move(e));
        }
        damage_=std::move(next);energy_=std::move(e);return true;
    }
    // Read-only cost in the same durability units as repair_attached.
    double repairable_damage(PartId only=0)const{
        if(!cab_operational())return 0;
        const auto connected=attached_groups();
        double total=0;
        for(const auto& p:design_.parts)if((!only||p.id==only)&&energy_.alive(p.id)&&connected.contains(owners_.at(p.id)))
            total+=damage_.repairable(p.id);
        return std::max(0.0,total);
    }
    // Restore only existing attached parts. Geometry, bonds, energy
    // charge and ammunition are never recreated by a service operation.
    double repair_attached(double budget,PartId only=0){
        if(!cab_operational()||energy_.in_tick()||!std::isfinite(budget)||budget<=0)return 0;
        auto next=damage_;auto energy=energy_;
        const auto connected=attached_groups();
        double restored=0;
        for(const auto& p:design_.parts){
            if(restored>=budget)break;
            if((only&&p.id!=only)||!energy.alive(p.id)||!connected.contains(owners_.at(p.id)))continue;
            const auto used=next.repair(p.id,budget-restored);
            if(used>0&&!energy.set_health(p.id,next.health(p.id)))return 0;
            restored+=used;
        }
        damage_=std::move(next);energy_=std::move(energy);return restored;
    }
    bool break_rigid_bond(PartId a,PartId b){
        auto owner=part_owner(a),other=part_owner(b);
        if(!owner||owner!=other||energy_.in_tick()||!energy_.alive(a)||!energy_.alive(b))return false;
        domain::Index index;if(domain::index(design_,index)!=domain::Fault::none||!index.neighbors.at(a).contains(b))return false;
        auto next=damage_;auto e=energy_;
        if(!next.break_bond(a,b)||!e.disconnect(a,b))return false;
        if(hybrid_)return apply_hybrid_fracture(*owner,std::move(next),std::move(e),frame_damage_);
        return apply_fracture(*owner,std::move(next),std::move(e));
    }
    BodyId root_id()const{return root_;}
    const World& world()const{return *world_;}
    bool add_obstacle(BodyId id,Vec3 center,Vec3 half,Quat orientation={}){return world_->add_obstacle(id,center,half,orientation);}
    bool add_static_cylinder(BodyId id,Vec3 center,double radius,double half_height,Quat orientation={}){return world_->add_static_cylinder(id,center,radius,half_height,orientation);}
    bool add_tree_obstacle(BodyId id,Vec3 center,double radius,double half_height){return world_->add_tree_obstacle(id,center,radius,half_height);}
    bool add_static_rock(BodyId id,Vec3 center,double radius,double half_height,Quat orientation={}){return world_->add_static_rock(id,center,radius,half_height,orientation);}
    bool add_prop(const PropDesc& desc){
        if(!cv::physics::add_prop(*world_,desc))return false;
        props_.push_back(desc.id);if(desc.kind!=PropKind::platform)towable_.insert(desc.id);return true;
    }
    // Caller owns the sandbox object's identity. Never remove vehicle bodies
    // or cargo with a live constraint; retain all surviving joint indices.
    bool remove_free_prop(BodyId id){
        const auto it=std::find(props_.begin(),props_.end(),id);
        if(it==props_.end()||clusters_.contains(id)||energy_.in_tick()||!cargo_free(id))return false;
        if(!world_->remove_bodies({id}))return false;
        towable_.erase(id);props_.erase(it);return true;
    }
    // Only the sandbox owner passes its own bridge descriptor. Remove the
    // complete deck as one group, retaining indices of all unrelated links.
    bool remove_sandbox_bridge(const BridgeDesc& d){
        if(energy_.in_tick()||d.segments<2||d.segments>32||!d.first_id||d.first_id>UINT32_MAX-d.segments)return false;
        std::set<BodyId> ids;
        for(unsigned i=0;i<d.segments;++i){
            const auto id=d.first_id+i;
            if(!world_->body(id)||clusters_.contains(id)||towable_.contains(id)||
               std::find(props_.begin(),props_.end(),id)==props_.end())return false;
            ids.insert(id);
        }
        const auto external=[&](const auto& links,bool allow_owned){
            for(const auto& j:links){
                if(j.broken)continue;
                const bool a=ids.contains(j.a),b=ids.contains(j.b);
                if(!a&&!b)continue;
                if(allow_owned&&((a&&b)||(a&&!j.b)||(b&&!j.a)))continue;
                return true;
            }
            return false;
        };
        if(external(world_->pins(),true)||external(world_->ropes(),true)||
           external(world_->actuators(),false)||external(world_->springs(),false))return false;
        if(!world_->remove_bodies(ids))return false;
        props_.erase(std::remove_if(props_.begin(),props_.end(),[&](BodyId id){return ids.contains(id);}),props_.end());
        return true;
    }
    bool remove_sandbox_obstacle(BodyId id){
        return !energy_.in_tick()&&world_->remove_obstacle(id);
    }
    bool add_platform(const PropDesc& desc,PlatformMotion motion){
        return desc.kind==PropKind::platform&&world_->add_platform(desc.id,desc.center,desc.half,desc.rotation,motion);
    }
    bool add_bridge(const BridgeDesc& desc){
        auto ids=cv::physics::add_bridge(*world_,desc);if(!ids)return false;
        props_.insert(props_.end(),ids->begin(),ids->end());return true;
    }
    bool cargo_attached(BodyId cargo)const{
        if(!cargo||!world_->body(cargo))return false;
        for(const auto& w:winches_)if(w.cargo==cargo&&w.rope&&energy_.alive(w.id)&&!world_->ropes().at(*w.rope).broken)return true;
        for(const auto& g:grippers_)if(g.cargo==cargo&&g.joint&&energy_.alive(g.id)&&!world_->actuators().at(*g.joint).broken)return true;
        return false;
    }
    bool cargo_free(BodyId cargo)const{
        if(!cargo||!world_->body(cargo))return false;
        const auto bound=[&](const auto& links){return std::any_of(links.begin(),links.end(),[&](const auto& j){return !j.broken&&(j.a==cargo||j.b==cargo);});};
        return !bound(world_->pins())&&!bound(world_->actuators())&&!bound(world_->ropes())&&!bound(world_->springs());
    }
    bool cab_operational()const{return energy_.alive(cab_);}
    // Fraction of original block mass that remains healthy and attached
    // to the controlled chassis. Beam integrity is tracked separately.
    double block_integrity()const{
        const auto connected=attached_groups();
        double total=0,remaining=0;
        for(const auto& p:design_.parts){
            const auto mass=domain::find_spec(p.kind)->mass;total+=mass;
            if(energy_.alive(p.id)&&connected.contains(owners_.at(p.id)))remaining+=mass*damage_.health(p.id);
        }
        return total>0?std::clamp(remaining/total,0.0,1.0):0.0;
    }
    std::vector<WeaponTelemetry> weapon_states()const{
        std::vector<WeaponTelemetry> out;
        const auto connected=attached_groups();
        for(const auto& w:weapons_)out.push_back({w.id,w.group,w.loaded,w.reserve,w.cooldown,w.reload,w.aim,w.powered,w.turret,
            energy_.alive(cab_)&&energy_.alive(w.id)&&connected.contains(owners_.at(w.id))});
        return out;
    }
    // Game-service inventory only. Refill reserve, never loaded charges,
    // cooldown, destroyed modules or disconnected components.
    unsigned restock_reserve(unsigned units){
        if(!cab_operational()||energy_.in_tick()||!units)return 0;
        const auto connected=attached_groups();
        unsigned added=0;
        for(auto& w:weapons_){
            if(added==units)break;
            if(!energy_.alive(w.id)||!connected.contains(owners_.at(w.id))||w.reserve>=w.reserve_limit)continue;
            const auto count=std::min(units-added,w.reserve_limit-w.reserve);
            w.reserve+=count;added+=count;
        }
        return added;
    }
    bool fire_group(unsigned group){
        if(group<1||group>4||!cab_operational())return false;
        if(std::none_of(weapons_.begin(),weapons_.end(),[&](const auto& w){return w.group==group&&energy_.alive(w.id);}))return false;
        fire_requests_|=1u<<(group-1);return true;
    }
    bool reload_group(unsigned group){
        if(group<1||group>4||!cab_operational())return false;
        if(std::none_of(weapons_.begin(),weapons_.end(),[&](const auto& w){return w.group==group&&energy_.alive(w.id)&&w.loaded<w.capacity&&w.reserve>0;}))return false;
        reload_requests_|=1u<<(group-1);return true;
    }
    std::optional<double> turret_angle(PartId id)const{
        const auto w=std::find_if(weapons_.begin(),weapons_.end(),[&](const auto& w){return w.id==id&&w.turret;});
        if(w==weapons_.end()||!energy_.alive(id))return std::nullopt;
        return w->aim;
    }
    double turret_elevation(PartId id)const{
        for(const auto& w:weapons_)if(w.id==id&&w.turret&&energy_.alive(id))return w.elevation;
        return 0;
    }
    bool aim_weapon(PartId id,double yaw){
        auto* w=weapon(id);
        if(!w||!w->turret||!energy_.alive(id)||!cab_operational()||!std::isfinite(yaw)||std::abs(yaw)>std::acos(-1.0))return false;
        w->aim=yaw;return true;
    }
    // Last request wins. Only update_weapons spends the tick's traverse budget.
    // Group zero lets an NPC drive all its turrets with one bearing.
    void request_traverse(unsigned group,TurretAim aim){
        if(group<=4&&finite(aim.world)&&(!aim.elevation||std::isfinite(*aim.elevation)))traverse_=Traverse{group,aim};
    }
    bool has_turret(unsigned group)const{
        if(!cab_operational())return false;
        for(const auto& w:weapons_)if(w.turret&&w.group==group&&energy_.alive(w.id)&&
            attached_groups().contains(owners_.at(w.id)))return true;
        return false;
    }
    // With a goal, test the firing lane after traverse without moving the barrel.
    std::vector<TurretSight> turret_sights(unsigned group,const Ground& ground,std::optional<TurretAim> goal={})const{
        std::vector<TurretSight> out;
        if(!cab_operational())return out;
        const auto connected=attached_groups();
        for(const auto& w:weapons_){
            if(!w.turret||(group&&w.group!=group)||!energy_.alive(w.id)||!connected.contains(owners_.at(w.id)))continue;
            const auto* b=world_->body(owners_.at(w.id));if(!b)continue;
            const auto angles=goal?mount_angles(w,*b,*goal):std::optional<TurretAngles>{{w.aim,w.elevation}};
            if(!angles)continue;
            const auto ray=trace_pulse(*world_,ground,b->world_point(w.mount),shot_direction(w,*b,*angles),w.range,0);
            out.push_back({ray,pulse_ready(w),std::max(w.cooldown,w.reload),w.id});
        }
        return out;
    }
    // Read-only arcade preview using the same launch transform and scene
    // trace as the actual pulse. For travelling orbs this is only a
    // snapshot of current geometry, not a future collision prediction.
    std::vector<std::pair<unsigned,PulseTrace>> ready_pulse_previews(const Ground& ground)const{
        std::vector<std::pair<unsigned,PulseTrace>> out;
        if(!cab_operational())return out;
        const auto connected=attached_groups();
        for(const auto& w:weapons_){
            if(!energy_.alive(w.id)||!connected.contains(owners_.at(w.id))||!pulse_ready(w))continue;
            const auto* body=world_->body(owners_.at(w.id));if(!body)continue;
            const auto direction=shot_direction(w,*body,{w.aim,w.elevation});
            out.emplace_back(w.group,trace_pulse(*world_,ground,body->world_point(w.mount),direction,w.range,w.damage*energy_.health(w.id)));
        }
        return out;
    }
    const std::vector<PulseTrace>& pulse_traces()const{return traces_;}
    const std::vector<PulseOrb>& pulse_orbs()const{return orbs_;}
    // Short, purely graphical direction marker for the selected game group.
    std::vector<std::pair<Vec3,Vec3>> pulse_guides(unsigned group,bool include_turrets=true)const{
        std::vector<std::pair<Vec3,Vec3>> out;
        const auto connected=attached_groups();
        if(!cab_operational())return out;
        for(const auto& w:weapons_)if((include_turrets||!w.turret)&&w.group==group&&energy_.alive(w.id)&&connected.contains(owners_.at(w.id))){
            const auto* b=world_->body(owners_.at(w.id));if(!b)continue;
            const auto direction=shot_direction(w,*b,{w.aim,w.elevation});
            const auto start=b->world_point(w.mount);
            out.emplace_back(start+direction*0.6,start+direction*2.0);
        }
        return out;
    }
    std::vector<PartId> winch_ids()const{
        std::vector<PartId> ids;for(const auto& w:winches_)if(energy_.alive(w.id))ids.push_back(w.id);return ids;
    }
    std::vector<PartId> gripper_ids()const{
        std::vector<PartId> ids;for(const auto& g:grippers_)if(energy_.alive(g.id))ids.push_back(g.id);return ids;
    }
    std::optional<GripTelemetry> grip_state(PartId id)const{
        for(const auto& g:grippers_)if(g.id==id){
            const bool attached=g.joint&&!world_->actuators().at(*g.joint).broken;
            return GripTelemetry{id,attached?g.cargo:0,attached,g.queued,g.power};
        }
        return std::nullopt;
    }
    // A request is resolved on the next authoritative energy/physics tick.
    bool grip_close(PartId id,BodyId target=0){
        auto* g=gripper(id);
        if(!g||g->channel||g->queued||!energy_.alive(cab_)||!energy_.alive(id)||energy_.in_tick()||
           !attached_groups().contains(owners_.at(id))||(g->joint&&!world_->actuators().at(*g->joint).broken)||!grip_candidate(*g,target))return false;
        g->queued=true;g->requested=target;return true;
    }
    bool grip_open(PartId id){
        auto* g=gripper(id);if(!g||g->channel)return false;
        const bool queued=g->queued;g->queued=false;
        const bool released=g->joint&&world_->release_grip(*g->joint);
        g->cargo=0;g->power=0;return queued||released;
    }
    std::vector<MechanismTelemetry> mechanism_states()const{
        std::vector<MechanismTelemetry> out;
        for(const auto& m:mechanisms_)if(energy_.alive(m.id)){
            const auto& j=world_->actuators().at(m.joint);
            if(!j.broken)out.push_back({m.id,j.kind,j.low,j.high,world_->actuator_position(m.joint),m.target,m.channel!=0||m.driver_steering,m.last_load,j.motor_work,j.brake_work,m.last_energy});
        }
        return out;
    }
    bool mechanism_fraction(PartId id,double fraction){
        if(!std::isfinite(fraction)||fraction<0||fraction>1)return false;
        for(const auto& m:mechanism_states())if(m.part==id&&!m.automatic)return set_actuator_target(id,m.low+(m.high-m.low)*fraction);
        return false;
    }
    bool mechanism_hold(PartId id){
        for(const auto& m:mechanism_states())if(m.part==id&&!m.automatic)return set_actuator_target(id,m.position);
        return false;
    }
    std::optional<PartId> first_winch()const{
        for(const auto& w:winches_)if(energy_.alive(w.id))return w.id;
        return std::nullopt;
    }
    std::optional<WinchTelemetry> winch_state(PartId id)const{
        for(const auto& w:winches_)if(w.id==id){
            WinchTelemetry state;state.part=id;state.target=w.target;state.power=w.power;
            if(w.rope){
                const auto& r=world_->ropes().at(*w.rope);
                state.attached=!r.broken;
                if(state.attached){state.cargo=w.cargo;state.length=r.length;state.force=r.tension_impulse/w.last_dt;}
            }
            return state;
        }
        return std::nullopt;
    }
    // Attach to an available physical map prop, never another player's
    // vehicle or a deck/anchored body. Zero requests nearest reachable cargo.
    bool winch_attach(PartId id,BodyId target=0){
        auto* w=winch(id);
        if(!w||!energy_.alive(cab_)||!energy_.alive(id)||energy_.in_tick()||!attached_groups().contains(owners_.at(id)))return false;
        if(w->rope&&!world_->ropes().at(*w->rope).broken)return false;
        const auto source=owners_.at(id);
        const auto* chassis=world_->body(source);
        const auto center=chassis->world_point(w->mount);
        BodyId best=0;Vec3 pa{},pb{};double distance=8.000001;
        for(auto cargo:towable_){
            if((target&&cargo!=target)||!cargo_available(cargo))continue;
            const auto* body=world_->body(cargo);
            const auto delta=body->pose().center-center;
            const auto length=norm(delta);
            if(length<0.6||length>9)continue;
            const auto direction=delta/length;
            const auto local=rotate(conjugate(chassis->pose().rotation),direction);
            const double face=0.51/std::max({std::abs(local.x),std::abs(local.y),std::abs(local.z)});
            const auto start=center+direction*face;
            std::optional<RayHit> nearest;
            for(const auto& box:collider(*body).boxes)
                if(auto hit=ray_box(box,start,direction,8);hit&&(!nearest||hit->distance<nearest->distance))nearest=hit;
            if(!nearest||nearest->distance<0.05||nearest->distance>=distance)continue;
            bool blocked=false;
            const auto obstructs=[&](const Box& box){return ray_box(box,start,direction,std::max(0.0,nearest->distance-0.01)).has_value();};
            for(const auto& [key,box]:world_->obstacles()){(void)key;if(obstructs(box)){blocked=true;break;}}
            if(blocked)continue;
            for(const auto& [key,other]:world_->bodies()){
                if(key==cargo||blocked)continue;
                for(const auto& box:collider(other).boxes)if(obstructs(box)){blocked=true;break;}
            }
            if(blocked)continue;
            best=cargo;pa=start;pb=nearest->point;distance=nearest->distance;
        }
        if(!best)return false;
        const double rest=std::clamp(distance,0.6,8.0);
        constexpr double force=4500,rupture=9000;
        if(w->rope){
            if(!world_->rearm_force_rope(*w->rope,source,best,pa,pb,rest,force,rupture))return false;
        }else{
            auto slot=world_->force_rope(source,best,pa,pb,rest,force,rupture);if(!slot)return false;w->rope=slot;
        }
        w->cargo=best;w->target=rest;w->power=0;return true;
    }
    bool winch_target(PartId id,double length){
        auto* w=winch(id);
        if(!w||w->reel_in||w->reel_out||!w->rope||world_->ropes().at(*w->rope).broken||!std::isfinite(length)||length<0.6||length>8||!energy_.alive(id))return false;
        w->target=length;return true;
    }
    bool winch_release(PartId id){
        auto* w=winch(id);if(!w||!w->rope||!world_->release_rope(*w->rope))return false;
        w->cargo=0;w->target=w->power=0;return true;
    }
    // Runtime connection API for map loader and construction links.
    std::optional<std::size_t> add_rope(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double length,double break_impulse=1e6){
        return world_->rope(a,b,pa,pb,length,break_impulse);
    }
    std::optional<std::size_t> add_force_rope(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double length,double max_force,double break_force){
        return world_->force_rope(a,b,pa,pb,length,max_force,break_force);
    }
    bool set_rope_length(std::size_t id,double length){return world_->set_rope_length(id,length);}
    std::optional<std::size_t> add_spring(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double rest,double stiffness,double damping,double max_force,double break_force){
        return world_->spring(a,b,pa,pb,rest,stiffness,damping,max_force,break_force);
    }
    const std::vector<BodyId>& props()const{return props_;}
    const std::vector<WheelState>& wheels()const{return wheels_;}
    runtime::Energy& energy(){return energy_;}
    const runtime::Energy& energy()const{return energy_;}
    runtime::Logic& logic(){return logic_;}
    const runtime::Logic& logic()const{return logic_;}
    const runtime::SensorFrame& sensor_values()const{return last_sensors_;}
    bool set_actuator_target(runtime::Id id,double target){
        if(!std::isfinite(target))return false;
        for(auto& m:mechanisms_)if(m.id==id){const auto& j=world_->actuators()[m.joint];if(j.broken||m.driver_steering)return false;m.target=std::clamp(target,j.low,j.high);return true;}
        return false;
    }
    std::optional<double> actuator_position(runtime::Id id)const{for(const auto& m:mechanisms_)if(m.id==id&&!world_->actuators()[m.joint].broken)return world_->actuator_position(m.joint);return std::nullopt;}
    // Same steering range as the live input path; differential steering
    // turns by drive allocation, not by rotating the tire proxy.
    double wheel_steering_limit(const WheelState& w)const{
        return !transmission_.differential()&&w.steering&&!w.physical_steering?0.48*std::abs(w.steer_factor):0;
    }
    bool tracked()const{return transmission_.tracked();}
    bool shift(int direction){return transmission_.shift(direction);}
    bool owns_body(BodyId id)const{return clusters_.contains(id);}
    // Visit stable cluster IDs without constructing a separate owning set.
    template<class Visitor> void visit_owned_bodies(Visitor&& visit)const{
        for(const auto& [id,g]:clusters_){(void)g;visit(id);}
    }
    std::set<BodyId> owned_bodies()const{
        std::set<BodyId> out;visit_owned_bodies([&](BodyId id){out.insert(id);});return out;
    }
private:
    bool join_world(const std::shared_ptr<World>& target){
        if(!target||target==world_||shared_||!props_.empty())return false;
        auto m=target->absorb(std::move(*world_));if(!m)return false;
        const auto remap=[&](BodyId id){return m->ids.at(id);};
        root_=remap(root_);
        for(auto& [id,owner]:owners_){owner=remap(owner);if(energy_.alive(id))energy_.set_group(id,owner);}
        for(auto& [id,owner]:beam_owners_){(void)id;owner=remap(owner);}
        std::map<BodyId,domain::Cluster> clusters;
        for(auto& [id,g]:clusters_)clusters.emplace(remap(id),std::move(g));
        clusters_=std::move(clusters);
        for(auto& w:wheels_)w.owner=remap(w.owner);
        for(auto& [id,owner]:speed_sensors_){(void)id;owner=remap(owner);}
        for(auto& [id,owner]:tilt_sensors_){(void)id;owner=remap(owner);}
        for(auto& p:link_ports_)p.index+=p.actuator?m->actuator:m->pin;
        for(auto& p:flex_ports_)p.index+=p.rope?m->rope:m->spring;
        for(auto& w:winches_)if(w.rope)*w.rope+=m->rope;
        for(auto& g:grippers_)if(g.joint)*g.joint+=m->actuator;
        for(auto& mechanism:mechanisms_)mechanism.joint+=m->actuator;
        world_=target;shared_=true;return true;
    }
    std::optional<VehicleReport> prepare_step(double dt,DriverInput input,const Ground& ground,std::vector<WheelSideSweep>* wheel_sweeps=nullptr);
    void finish_step(VehicleReport& report,const WorldReport& result);
public:
    std::optional<VehicleReport> step(double dt,DriverInput input={},const Ground& ground={}){
        if(shared_)return std::nullopt; // shared worlds are stepped only by Arena
        auto& wheel_sweeps=scratch_.wheel_sweeps;wheel_sweeps.clear();
        auto report=prepare_step(dt,input,ground,&wheel_sweeps);if(!report)return std::nullopt;
        auto result=world_->step(dt,{0,-9.81,0},&ground,wheel_sweeps);if(!result)return std::nullopt;
        finish_step(*report,*result);
        report->pulse_events=collect_pulses(ground,dt);report->pulses=report->pulse_events.size();report->pulse_activations=activations_;
        for(const auto& shot:report->pulse_events)if(apply_pulse(shot))++report->pulse_hits;
        report->world=std::move(*result);return report;
    }
};
} // namespace cv::physics
#include "vehicle_fracture_runtime.h"
#include "vehicle_factory.h"
#include "vehicle_step.h"
