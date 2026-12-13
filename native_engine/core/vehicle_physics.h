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
namespace cv::physics {
struct DriverInput {double throttle{},steer{};bool brake{};};
// Progressive bump stop supplements the existing linear spring only
// below its mechanical minimum travel. Keep the same bounded load budget.
inline double suspension_bump(double length,double rest,double travel){
    return std::max(0.0,rest-travel-length);
}
inline double suspension_load(double length,double rest,double travel,double spring,double damping,double speed,double max_force){
    const double bump=suspension_bump(length,rest,travel);
    const double progress=std::min(1.0,bump/std::max(0.01,travel));
    return std::clamp(spring*(rest-length)+spring*bump*progress-damping*speed,0.0,max_force);
}
// Implicit local damping for a compliant normal contact. Freeze the spring
// geometry for this tick and evaluate the damper at speed + dt*inverse*F.
// Clamp only after solving the scalar response, preserving the original
// unilateral force cap. Other forces and other contacts are not integrated
// in this local prediction.
inline double suspension_implicit_load(double length,double rest,double travel,double spring,double damping,
                                       double speed,double max_force,double inverse,double dt){
    const double bump=suspension_bump(length,rest,travel);
    const double progress=std::min(1.0,bump/std::max(0.01,travel));
    const double elastic=spring*(rest-length)+spring*bump*progress;
    return std::clamp((elastic-damping*speed)/(1+damping*dt*inverse),0.0,max_force);
}
// Same local velocity feedback for a discrete sidewall compression.
inline double tire_side_implicit_load(double depth,double spring,double damping,double speed,
                                      double max_force,double inverse,double dt){
    return std::clamp((spring*2*depth-damping*speed)/(1+damping*dt*inverse),0.0,max_force);
}
// Speculative contact limits the isolated normal closing speed to the
// fraction that fits the remaining gap over this tick. The force cap is
// retained; saturation, other forces and rotation can still cause overlap.
inline double tire_predictive_side_load(double speed,double fraction,double inverse,double dt,double max_force){
    return std::clamp(std::max(0.0,-speed)*(1-std::clamp(fraction,0.0,1.0))/(inverse*dt),0.0,max_force);
}
// Rotational tire: a scalar wheel angular DOF with a bounded contact
// impulse. Inertia is a reduced disc approximation; the body already
// includes wheel mass. This is not a finite-cylinder contact solver.
inline double tire_free_spin(double omega,double drive,double radius,double inertia,double brake_torque,double dt){
    const double next=omega+drive*radius*dt/inertia;
    const double brake_step=std::max(0.0,brake_torque)*dt/inertia;
    return std::clamp(next-std::clamp(next,-brake_step,brake_step),-300.0,300.0);
}
// Spend one bounded angular impulse budget across pre-contact braking
// and the subsequent tire reaction. Static braking can oppose either sign,
// but never creates spin or reverses the current wheel rotation.
inline double tire_apply_brake(double omega,double inertia,double& budget){
    const double required=std::abs(omega)*inertia;
    if(budget>=required){budget-=required;return 0;}
    const double remaining=omega-std::copysign(budget/inertia,omega);
    budget=0;
    return remaining;
}
// Rolling loss is a dissipative axle torque, not a contact impulse
// that could accelerate the wheel while slowing its chassis.
inline double tire_rolling_loss(double omega,double radius,double inertia,double mass_share,double drag,double dt){
    const double torque=std::max(0.0,drag)*mass_share*std::abs(omega)*radius*radius;
    const double step=torque*dt/inertia;
    return omega-std::clamp(omega,-step,step);
}
// Preserve the nominal rolling-loss calibration at load=mass_share*g,
// but use the measured compressive normal load instead of design mass.
// An unloaded tread, even if geometrically touching, dissipates no spin.
inline double tire_loaded_rolling_loss(double omega,double radius,double inertia,double normal_load,double drag,double dt){
    return tire_rolling_loss(omega,radius,inertia,std::max(0.0,normal_load)/9.81,drag,dt);
}
// The point response includes both translation and rotation. Allocate
// each tire its chassis mass fraction and conservatively share a dynamic
// support's response across this vehicle's possible wheel contacts.
// This remains a simultaneous force approximation, not a coupled solver.
inline double tire_point_inverse_mass(const Body& chassis,const Body* support,Vec3 point,Vec3 direction,
                                      double mass_share,std::size_t possible_contacts){
    const double fraction=std::min(1.0,mass_share*chassis.inverse_mass());
    const double chassis_response=std::max(1/mass_share,chassis.point_inverse_mass(point,direction)/fraction);
    const double support_response=support?support->point_inverse_mass(point,direction)*static_cast<double>(possible_contacts):0;
    return chassis_response+support_response;
}
inline double tire_contact_request(double omega,double speed,double radius,double inertia,double point_inverse_mass,double dt){
    // Solve relative rim/ground speed prior to the combined friction limit.
    return (omega*radius-speed)/(dt*(radius*radius/inertia+point_inverse_mass));
}
// Local two-axis effective mass. Polarization of the point response
// recovers the off-diagonal term for orthonormal contact tangents.
inline double tire_cross_inverse_mass(const Body& chassis,const Body* support,Vec3 point,
                                     Vec3 heading,Vec3 lateral,double mass_share,std::size_t possible_contacts,
                                     double longitudinal_inverse,double lateral_inverse){
    const auto diagonal=(heading+lateral)/std::sqrt(2.0);
    return tire_point_inverse_mass(chassis,support,point,diagonal,mass_share,possible_contacts)
        -0.5*(longitudinal_inverse+lateral_inverse);
}
struct TireTangentialForce {double longitudinal{},lateral{};};
// One relaxed coordinate-descent sweep and a longitudinal refinement.
// Each coordinate update reduces the local quadratic slip energy for an
// SPD response. The existing radial friction-circle projection scales the
// resulting impulse toward zero, preserving that energy bound. This is
// still a local approximation, not a simultaneous multi-wheel solve.
inline TireTangentialForce tire_tangent_request(double slip,double lateral_speed,double longitudinal_inverse,
                                                double lateral_inverse,double cross_inverse,double dt){
    const double bound=0.999*std::sqrt(longitudinal_inverse*lateral_inverse);
    const double coupled=std::clamp(cross_inverse,-bound,bound);
    double longitudinal=slip/longitudinal_inverse;
    const double lateral=0.22*(-lateral_speed-coupled*longitudinal)/lateral_inverse;
    longitudinal=(slip-coupled*lateral)/longitudinal_inverse;
    return {longitudinal/dt,lateral/dt};
}
// With the wheel already stationary, the remaining brake impulse may
// hold it locked. Beyond that capacity the rim responds with its inertia.
// This is the minimizer of the local longitudinal kinetic-energy change
// for a fixed lateral impulse and a bounded opposing brake impulse.
inline double tire_locked_longitudinal(double rhs,double inverse,double radius,double inertia,double brake_budget){
    const double lock_limit=brake_budget/radius;
    const double locked=rhs/inverse;
    if(std::abs(locked)<=lock_limit)return locked;
    return (rhs+std::copysign(brake_budget*radius/inertia,rhs))/(inverse+radius*radius/inertia);
}
inline TireTangentialForce tire_locked_tangent_request(double slip,double lateral_speed,double longitudinal_inverse,
                                                       double lateral_inverse,double cross_inverse,double radius,
                                                       double inertia,double brake_budget,double dt){
    const double bound=0.999*std::sqrt(longitudinal_inverse*lateral_inverse);
    const double coupled=std::clamp(cross_inverse,-bound,bound);
    double longitudinal=tire_locked_longitudinal(slip,longitudinal_inverse,radius,inertia,brake_budget);
    const double lateral=0.22*(-lateral_speed-coupled*longitudinal)/lateral_inverse;
    longitudinal=tire_locked_longitudinal(slip-coupled*lateral,longitudinal_inverse,radius,inertia,brake_budget);
    return {longitudinal/dt,lateral/dt};
}
inline double tire_reaction(double omega,double force,double radius,double inertia,double dt){
    return std::clamp(omega-force*radius*dt/inertia,-300.0,300.0);
}
struct WheelState {
    runtime::Id id{};
    BodyId owner{},support_body{};
    double mass_share{};
    Vec3 mount{},center{},attachment{};
    bool attached{};
    double radius=domain::wheel_radius,rest{},travel{},spring{},damping{},max_force{},grip{},steer_factor{},drive{},brake{};
    bool offroad{},steering{},driven{},contact{};
    double angle{},compression{},load{},longitudinal{},lateral{},rotation{};
    double drive_request{}; // signed force before combined tire friction limit
    double longitudinal_speed{},lateral_speed{},friction_utilization{};
    bool grip_limited{};
    double bump_penetration{};
    double inertia=1,angular_speed{},slip_speed{},slip_ratio{};
    double suspension_length{},previous_length{},previous_angle{},previous_rotation{};
    Surface surface=Surface::asphalt;
    Vec3 normal{0,1,0};
    bool side_contact{};
    double side_penetration{},side_load{};
};
struct AxleLoad {
    BodyId owner{};
    double z{},load{},left{},right{},center{};
    unsigned wheels{},grounded{},bottomed{},limited{};
};
// Snapshot of the last physics step. Separate rigid bodies even when
// their design coordinates share an axle; no prediction of static balance.
inline std::vector<AxleLoad> axle_loads(const std::vector<WheelState>& wheels){
    std::map<std::pair<BodyId,double>,AxleLoad> groups;
    for(const auto& w:wheels){
        auto& a=groups[{w.owner,w.mount.z}];
        a.owner=w.owner;a.z=w.mount.z;++a.wheels;
        if(!w.contact)continue;
        ++a.grounded;a.load+=w.load;
        if(w.mount.x<0)a.left+=w.load;else if(w.mount.x>0)a.right+=w.load;else a.center+=w.load;
        a.bottomed+=w.bump_penetration>1e-8;a.limited+=w.grip_limited;
    }
    std::vector<AxleLoad> out;out.reserve(groups.size());
    for(const auto& [key,value]:groups){(void)key;out.push_back(value);}
    return out;
}
struct WinchTelemetry {
    PartId part{};
    BodyId cargo{};
    bool attached{};
    double length{},target{},force{},power{};
};
struct GripTelemetry {PartId part{};BodyId cargo{};bool attached{},queued{};double power{};};
struct MechanismTelemetry {PartId part{};JointKind kind{};double low{},high{},position{},target{};bool automatic{};double load{},work{},braking{},energy{};};
struct WeaponTelemetry {
    PartId part{};unsigned group{},loaded{},reserve{};double cooldown{},reload{},aim{};bool powered{},turret{},available{};
};
struct VehicleReport {
    StepReport chassis;
    WorldReport world;
    std::size_t grounded{};
    double motor_force{},requested_energy{},delivered_energy{},speed{};
    int gear=5;
    double heat{};
    std::size_t overheated{},damage_events{},pulses{},pulse_hits{},pulse_activations{};
    std::vector<PulseTrace> pulse_events;
};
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
        double damage{},interval{},range{},reload_time{},cooldown{},reload{},aim{};
        bool powered{},turret{},orb{};
    };
    std::vector<Weapon> weapons_;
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
            if(w.powered&&!energy_.spend_stored(w.id,2.0))continue;
            --w.loaded;w.cooldown=w.interval/std::max(0.25,thermal*energy_.health(w.id));
            heat_.load(w.id,1);emitted_.push_back(w.id);
        }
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
            auto direction=w->forward;
            if(w->turret)direction=rotate(rotation_delta(w->up,w->aim),direction);
            direction=rotate(b->pose().rotation,direction);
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
    // Resolve the surviving mounting face in the same design-space frame.
    // The original blueprint is immutable; destroyed/broken faces and
    // faces on other fragments must not retain an artificial hub offset.
    void refresh_wheel_mount(WheelState& w,const domain::Index& ix,
                             const std::map<PartId,BodyId>& owners,const Damage& damage,const Body& previous)const{
        const auto& p=design_.parts[ix.rows.at(w.id)];
        const auto dir=domain::wheel_support_direction_if(design_,ix,p,[&](const domain::Part& support){
            auto owner=owners.find(support.id);
            return owner!=owners.end()&&owner->second==w.owner&&!damage.destroyed().contains(support.id)&&
                !damage.broken().contains(bond(w.id,support.id));
        });
        auto geometry=domain::suspension_geometry(*domain::find_spec(p.kind),p.settings);
        w.attached=dir.has_value();
        w.attachment=w.mount;
        if(dir){
            geometry.rest+=domain::mount_drop(*domain::wheel_face_support(design_,ix,p,*dir));
            w.attachment=w.mount+Vec3{double(dir->x),double(dir->y),double(dir->z)}*0.5;
        }
        w.rest=geometry.rest;w.travel=geometry.travel;
        w.suspension_length=std::clamp(w.suspension_length,w.rest-w.travel,w.rest+w.travel);
        w.previous_length=w.suspension_length;
        w.center=previous.world_point(w.mount)-rotate(previous.pose().rotation,{0,1,0})*w.suspension_length;
    }
    bool apply_hybrid_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy,frame::FrameDamage next_frame){
        if(!hybrid_||!world_->body(old)||!clusters_.contains(old))return false;
        std::vector<frame::Id> beams;
        for(auto [id,owner]:beam_owners_)if(owner==old)beams.push_back(id);
        auto fragments=frame::split(*hybrid_,clusters_.at(old).parts,beams,*world_->body(old),next_damage,next_frame,65-world_->body_count());
        if(!fragments)return false;
        std::size_t keep=0;
        if(old==root_)for(std::size_t i=0;i<fragments->size();++i)
            if(std::find((*fragments)[i].cluster.parts.begin(),(*fragments)[i].cluster.parts.end(),cab_)!=(*fragments)[i].cluster.parts.end())keep=i;
        auto owners=owners_;auto beam_owners=beam_owners_;auto clusters=clusters_;
        clusters.erase(old);
        std::vector<std::pair<BodyId,Body>> pieces;
        BodyId next=1;
        for(std::size_t i=0;i<fragments->size();++i){
            BodyId id=old;
            if(i!=keep){while(!world_->id_available(next))++next;id=next++;}
            auto& f=(*fragments)[i];
            for(auto part:f.cluster.parts){
                owners[part]=id;
                if(next_energy.alive(part)&&!next_energy.set_group(part,id))return false;
            }
            for(auto beam:f.beams)beam_owners[beam]=id;
            clusters.emplace(id,std::move(f.cluster));
            pieces.emplace_back(id,std::move(f.body));
        }
        domain::Index wheel_index;if(domain::index(design_,wheel_index)!=domain::Fault::none)return false;
        auto wheels=wheels_;
        std::erase_if(wheels,[&](const auto& w){
            const auto& g=clusters.at(owners.at(w.id));
            return !next_energy.alive(w.id)||std::find(g.wheels.begin(),g.wheels.end(),w.id)==g.wheels.end();
        });
        for(auto& w:wheels)if(w.owner==old){
            w.owner=owners.at(w.id);
            refresh_wheel_mount(w,wheel_index,owners,next_damage,*world_->body(old));
            const auto& g=clusters.at(w.owner);
            const double share=g.properties.mass/double(g.wheels.size());
            const double ratio=share/w.mass_share;
            w.mass_share=share;w.spring*=ratio;w.damping*=ratio;
            w.contact=w.side_contact=false;w.side_penetration=w.side_load=0;w.support_body=0;
            w.load=w.compression=w.longitudinal=w.lateral=w.drive_request=0;
            w.longitudinal_speed=w.lateral_speed=w.friction_utilization=w.bump_penetration=w.slip_speed=w.slip_ratio=0;w.grip_limited=false;
        }
        // Resolve node ownership from surviving rigid ports and beam ends.
        // Ambiguous or destroyed nodes release the constraint, never guess.
        const auto node_owner=[&](frame::Id id)->std::optional<BodyId>{
            if(next_frame.nodes.contains(id))return std::nullopt;
            std::set<BodyId> candidates;
            for(const auto& n:hybrid_->nodes)if(n.id==id&&n.port&&next_energy.alive(n.port->part))candidates.insert(owners.at(n.port->part));
            for(const auto& beam:hybrid_->beams)if((beam.a==id||beam.b==id)&&!next_frame.beams.contains(beam.id))candidates.insert(beam_owners.at(beam.id));
            if(candidates.size()!=1)return std::nullopt;
            return *candidates.begin();
        };
        std::vector<FlexBinding> bindings;
        for(const auto& p:flex_ports_){
            const auto collect=[&](const auto& j){
                if(j.broken||(j.a!=old&&j.b!=old))return;
                const auto a=node_owner(p.a),b=node_owner(p.b);
                if(a&&b&&*a!=*b)bindings.push_back({p.rope,p.index,*a,*b});
            };
            if(p.rope)collect(world_->ropes().at(p.index));else collect(world_->springs().at(p.index));
        }
        if(!world_->replace_body(old,std::move(pieces),{},bindings))return false;
        owners_=std::move(owners);beam_owners_=std::move(beam_owners);clusters_=std::move(clusters);wheels_=std::move(wheels);
        damage_=std::move(next_damage);energy_=std::move(next_energy);frame_damage_=std::move(next_frame);
        for(auto& [id,owner]:speed_sensors_)owner=owners_.at(id);
        for(auto& [id,owner]:tilt_sensors_)owner=owners_.at(id);
        return true;
    }
    bool apply_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy){
        const auto& source=clusters_.at(old);
        std::set<PartId> destroyed;
        for(auto id:source.parts)if(next_damage.destroyed().contains(id))destroyed.insert(id);
        const auto budget=65-world_->body_count();
        auto fragments=fracture(design_,source,*world_->body(old),destroyed,next_damage.broken(),budget,true);
        if(!fragments)return false;
        // Cab fragment keeps the root identity, otherwise stable first group.
        std::size_t keep=0;
        if(old==root_)for(std::size_t i=0;i<fragments->size();++i)
            if(std::find((*fragments)[i].cluster.parts.begin(),(*fragments)[i].cluster.parts.end(),cab_)!=(*fragments)[i].cluster.parts.end())keep=i;
        auto owners=owners_;
        auto clusters=clusters_;
        clusters.erase(old);
        std::vector<std::pair<BodyId,Body>> pieces;
        BodyId next=1;
        for(std::size_t i=0;i<fragments->size();++i){
            BodyId id=old;
            if(i!=keep){while(!world_->id_available(next))++next;id=next++;}
            auto& f=(*fragments)[i];
            for(auto part:f.cluster.parts){
                owners[part]=id;
                if(next_energy.alive(part)&&!next_energy.set_group(part,id))return false;
            }
            clusters.emplace(id,std::move(f.cluster));
            pieces.emplace_back(id,std::move(f.body));
        }
        std::vector<JointBinding> links;
        for(const auto& ports:link_ports_){
            if(ports.actuator?world_->actuators().at(ports.index).broken:world_->pins().at(ports.index).broken)continue;
            if(owners_.at(ports.a)!=old&&owners_.at(ports.b)!=old)continue;
            const bool broken=!next_energy.alive(ports.a)||!next_energy.alive(ports.b)||next_damage.broken().contains(bond(ports.a,ports.b));
            links.push_back({ports.actuator,ports.index,owners.at(ports.a),owners.at(ports.b),broken});
        }
        domain::Index wheel_index;if(domain::index(design_,wheel_index)!=domain::Fault::none)return false;
        auto wheels=wheels_;
        std::erase_if(wheels,[&](const auto& w){
            const auto& g=clusters.at(owners.at(w.id));
            return !next_energy.alive(w.id)||std::find(g.wheels.begin(),g.wheels.end(),w.id)==g.wheels.end();
        });
        for(auto& w:wheels){
            if(w.owner!=old)continue;
            w.owner=owners.at(w.id);
            refresh_wheel_mount(w,wheel_index,owners,next_damage,*world_->body(old));
            const auto& g=clusters.at(w.owner);
            const double share=g.properties.mass/double(g.wheels.size());
            const double ratio=share/w.mass_share;
            w.mass_share=share;w.spring*=ratio;w.damping*=ratio;
            w.contact=w.side_contact=false;w.side_penetration=w.side_load=0;w.support_body=0;
            w.load=w.compression=w.longitudinal=w.lateral=w.drive_request=0;
            w.longitudinal_speed=w.lateral_speed=w.friction_utilization=w.bump_penetration=w.slip_speed=w.slip_ratio=0;w.grip_limited=false;
        }
        if(!world_->replace_body(old,std::move(pieces),links))return false;
        owners_=std::move(owners);clusters_=std::move(clusters);wheels_=std::move(wheels);
        damage_=std::move(next_damage);energy_=std::move(next_energy);
        for(auto& [id,owner]:speed_sensors_)owner=owners_.at(id);
        for(auto& [id,owner]:tilt_sensors_)owner=owners_.at(id);
        return true;
    }
    std::vector<BodyId> props_;
    BodyId root_{};
    runtime::Energy energy_;
    runtime::Logic logic_;
    Transmission transmission_;
    std::vector<WheelState> wheels_;
    struct Motor {runtime::Id id;double force,draw;bool electric;};
    std::vector<Motor> motors_;
    std::vector<runtime::Id> lamps_;
    std::vector<std::pair<runtime::Id,BodyId>> speed_sensors_,tilt_sensors_;
    struct DistanceSensor {PartId id;Vec3 mount,forward;};
    std::vector<DistanceSensor> distance_sensors_;
    runtime::SensorFrame last_sensors_;
    struct Mechanism {runtime::Id id;std::size_t joint;unsigned channel;double limit,draw,target;double last_load{},last_energy{};};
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
    static std::optional<Vehicle> create_impl(const domain::Blueprint& input,Vec3 origin,const frame::Design* hybrid,bool reverse_heading){
        domain::Blueprint b;
        if(domain::replace(b,input)!=domain::Fault::none)return std::nullopt;
        domain::Plan plan;
        frame::Assembly assembly;
        frame::MultiAssembly multi;
        const bool flexible=hybrid&&!hybrid->flex.empty();
        if(flexible){
            if(frame::compile_multi(*hybrid,multi)!=frame::Fault::none)return std::nullopt;
            plan=multi.plan;
        }else if(hybrid){
            if(frame::compile(*hybrid,assembly)!=frame::Fault::none)return std::nullopt;
            plan.clusters.emplace_back();
            auto& g=plan.clusters.front();g.properties.mass=assembly.mass;g.wheels=assembly.wheels;
            for(const auto& p:b.parts){g.parts.push_back(p.id);plan.owner.emplace(p.id,0);}
        }else if(domain::plan(b,plan)!=domain::Fault::none)return std::nullopt;
        // A half-turn about the design origin, before joints are created.
        // Exact quaternion avoids tiny trigonometric errors in mirrored spawns.
        const Quat heading=reverse_heading?Quat{0,0,1,0}:Quat{};
        const auto direction=[&](Vec3 p){return reverse_heading?rotate(heading,p):p;};
        const auto world_point=[&](Vec3 p){return origin+direction(p);};
        World world;
        for(std::size_t i=0;i<plan.clusters.size();++i){
            auto body=flexible?Body::compound(multi.shapes[i],origin):(hybrid?Body::compound(assembly.shapes,origin):Body::create(plan.clusters[i],origin,true));
            if(!body)return std::nullopt;
            if(reverse_heading&&!body->reset({world_point(body->pose().center-origin),heading}))return std::nullopt;
            if(!world.add_body(static_cast<BodyId>(i+1),std::move(*body)))return std::nullopt;
        }
        std::vector<FlexPorts> flexible_ports;
        if(flexible){
            frame::Index ix;if(frame::inspect(*hybrid,ix)!=frame::Fault::none)return std::nullopt;
            for(const auto& f:hybrid->flex){
                const auto a=static_cast<BodyId>(multi.nodes.at(f.a)+1),other=static_cast<BodyId>(multi.nodes.at(f.b)+1);
                const auto pa=world_point(frame::position(hybrid->nodes[ix.nodes.at(f.a)].quarter));
                const auto pb=world_point(frame::position(hybrid->nodes[ix.nodes.at(f.b)].quarter));
                auto joint=f.kind==frame::FlexKind::rope?
                    world.force_rope(a,other,pa,pb,f.rest,f.max_force,f.break_force):
                    world.spring(a,other,pa,pb,f.rest,f.stiffness,f.damping,f.max_force,f.break_force);
                if(!joint)return std::nullopt;
                flexible_ports.push_back({f.kind==frame::FlexKind::rope,*joint,f.a,f.b});
            }
        }
        std::vector<Mechanism> mechanisms;
        std::vector<LinkPorts> ports;
        for(const auto& link:plan.links){
            const auto a=static_cast<BodyId>(link.a+1),d=static_cast<BodyId>(link.b+1);
            if(link.type==domain::Edge::hitch){const auto index=world.pins().size();if(!world.pin(a,d,world_point(link.pivot)))return std::nullopt;ports.push_back({false,index,link.part_a,link.part_b});continue;}
            const auto p=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& part){return part.id==link.part_a;});
            if(p==b.parts.end())return std::nullopt;
            const auto& spec=*domain::find_spec(p->kind);
            const auto factor=[&](const char* key,double fallback){return runtime::number(p->settings,"actuator_config",key,fallback)/100;};
            const double limit=spec.actuator_range*factor("range",100);
            const bool hinge=link.type==domain::Edge::servo;
            const auto cell=hinge?link.basis.y:link.basis.z;
            const Vec3 axis{double(cell.x),double(cell.y),double(cell.z)};
            const bool bipolar=hinge&&runtime::boolean(p->settings,"actuator_config","bipolar",false);
            auto joint=world.actuator(a,d,hinge?JointKind::hinge:JointKind::slider,world_point(link.pivot),direction(axis),bipolar?-limit:0,limit,spec.actuator_speed*factor("speed",100),spec.actuator_force*factor("force",100)*(hinge?1200:3500));
            if(!joint)return std::nullopt;
            ports.push_back({true,*joint,link.part_a,link.part_b});
            mechanisms.push_back({p->id,*joint,static_cast<unsigned>(runtime::number(p->settings,"logic","a",0)),limit,spec.draw,limit*factor("initial",0)});
        }
        auto energy=runtime::Energy::create_with_groups(b,plan.owner);
        auto logic=runtime::Logic::create(b);
        auto damage=Damage::create(b);
        if(!energy||!logic||!damage)return std::nullopt;
        domain::Settings cab;
        for(const auto& p:b.parts)if(p.kind=="cab")cab=p.settings;
        Vehicle v(std::move(world),static_cast<BodyId>(plan.root+1),std::move(*energy),std::move(*logic),Transmission(cab));
        v.mechanisms_=std::move(mechanisms);v.flex_ports_=std::move(flexible_ports);
        if(hybrid){
            v.hybrid_=*hybrid;
            v.beam_geometry_=flexible?std::move(multi.geometry):std::move(assembly.beams);
            for(const auto& beam:hybrid->beams)v.beam_owners_.emplace(beam.id,flexible?static_cast<BodyId>(multi.beams.at(beam.id)+1):v.root_);
        }
        v.design_=b;v.heat_=runtime::Heat::create(b);v.damage_=std::move(*damage);v.link_ports_=std::move(ports);
        domain::Index wheel_index;if(domain::index(b,wheel_index)!=domain::Fault::none)return std::nullopt;
        for(std::size_t i=0;i<plan.clusters.size();++i)v.clusters_.emplace(static_cast<BodyId>(i+1),plan.clusters[i]);
        for(const auto& [id,group]:plan.owner){v.owners_.emplace(id,static_cast<BodyId>(group+1));v.energy_.set_group(id,group+1);}
        for(const auto& p:b.parts){
            const auto& s=*domain::find_spec(p.kind);
            if(p.kind=="cab")v.cab_=p.id;
            if(s.power>0)v.motors_.push_back({p.id,s.power,s.draw,s.has(domain::Flag::electric)});
            if(p.kind=="lamp")v.lamps_.push_back(p.id);
            if(s.generation>0)v.generators_.push_back(p.id);
            if(p.kind=="radiator")v.radiators_.push_back(p.id);
            if(s.equipment=="winch")v.winches_.push_back({p.id,{double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)},s.draw,{},0,0,0,1.0/120,
                static_cast<unsigned>(runtime::number(p.settings,"logic","a",0)),static_cast<unsigned>(runtime::number(p.settings,"logic","b",0))});
            if(s.equipment=="gripper"){
                const auto axis=domain::bases[p.yaw].z;
                v.grippers_.push_back({p.id,{double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)},
                    {double(axis.x),double(axis.y),double(axis.z)},s.draw,static_cast<unsigned>(runtime::number(p.settings,"logic","a",0)),{},0,0,false,false,0});
            }
            const auto group=plan.owner.at(p.id);
            const auto owner=static_cast<BodyId>(group+1);
            if(p.kind=="sensor_position")v.position_sensors_.emplace_back(p.id,static_cast<unsigned>(runtime::number(p.settings,"logic","a",0)));
            if(p.kind=="sensor_distance"){
                const auto axis=domain::bases[p.yaw].z;
                v.distance_sensors_.push_back({p.id,{double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)},
                    {double(axis.x),double(axis.y),double(axis.z)}});
            }
            if(p.kind=="sensor_speed")v.speed_sensors_.emplace_back(p.id,owner);
            if(p.kind=="sensor_tilt")v.tilt_sensors_.emplace_back(p.id,owner);
            if(s.has(domain::Flag::weapon)){
                const auto basis=domain::bases[p.yaw];
                const auto vec=[](domain::Cell c){return Vec3{double(c.x),double(c.y),double(c.z)};};
                Weapon w;w.id=p.id;w.mount=vec(p.anchor);w.forward=vec(basis.z);w.up=vec(basis.y);
                w.group=static_cast<unsigned>(runtime::number(p.settings,"weapon_config","group",1));
                w.loaded=w.capacity=static_cast<unsigned>(s.magazine);w.reserve=w.reserve_limit=static_cast<unsigned>(s.reserve);
                w.damage=s.damage;w.interval=s.cooldown;w.range=s.range;w.reload_time=s.reload;
                w.powered=runtime::boolean(p.settings,"weapon_config","powered",false);w.turret=s.has(domain::Flag::turret);w.orb=p.kind=="heavy_pulse";
                v.weapons_.push_back(w);
            }
            if(!s.has(domain::Flag::wheel))continue;
            // Legacy wheels use a vertical suspension and vehicle Z axis.
            // Non-horizontal orientation is not supported by this slice.
            if(p.yaw!=0&&p.yaw!=2)return std::nullopt;
            const auto factor=[&](const char* key){return runtime::number(p.settings,"wheel_config",key,100)/100;};
            const auto& cluster=plan.clusters[group];
            const double share=cluster.properties.mass/static_cast<double>(cluster.wheels.size());
            WheelState w;
            w.id=p.id;w.owner=owner;w.mass_share=share;w.mount={double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)};
            w.inertia=std::max(0.1,0.5*s.mass*w.radius*w.radius);
            w.offroad=s.has(domain::Flag::offroad);w.driven=s.has(domain::Flag::drive);w.steering=s.has(domain::Flag::steer);
            const auto geometry=domain::mounted_suspension_geometry(b,wheel_index,p);
            w.rest=geometry.rest;w.travel=geometry.travel;
            if(auto support_direction=domain::wheel_support_direction(b,wheel_index,p)){
                w.attachment=w.mount+Vec3{double(support_direction->x),double(support_direction->y),double(support_direction->z)}*0.5;
                w.attached=true;
            }
            w.suspension_length=w.previous_length=w.rest;
            // Native spring uses N/m and a share of chassis mass. Legacy
            // stiffness is dimensionless in its backend, so retune explicitly.
            w.spring=share*(w.offroad?92.0:120.0)*factor("spring");
            w.damping=2*std::sqrt(w.spring*share)*(w.offroad?0.95:0.85)*factor("damping");
            w.max_force=w.offroad?9000:8000;
            w.grip=factor("grip");w.steer_factor=factor("steering");
            w.drive=factor("drive");w.brake=factor("brake");
            const auto* chassis=v.world_->body(owner);
            w.center=chassis->world_point(w.mount)-rotate(chassis->pose().rotation,{0,1,0})*w.rest;
            v.wheels_.push_back(w);
        }
        return v;
    }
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
    bool aim_weapon(PartId id,double yaw){
        auto* w=weapon(id);
        if(!w||!w->turret||!energy_.alive(id)||!cab_operational()||!std::isfinite(yaw)||std::abs(yaw)>std::acos(-1.0))return false;
        w->aim=yaw;return true;
    }
    // Read-only arcade preview using the same launch transform and scene
    // trace as the actual pulse. For travelling orbs this is only a
    // snapshot of current geometry, not a future collision prediction.
    std::vector<std::pair<unsigned,PulseTrace>> ready_pulse_previews(const Ground& ground)const{
        std::vector<std::pair<unsigned,PulseTrace>> out;
        if(!cab_operational())return out;
        const auto connected=attached_groups();
        for(const auto& w:weapons_){
            if(!energy_.alive(w.id)||!connected.contains(owners_.at(w.id))||!w.loaded||w.reload>0||w.cooldown>0||heat_.factor(w.id)<=0)continue;
            const auto* body=world_->body(owners_.at(w.id));if(!body)continue;
            auto direction=w.turret?rotate(rotation_delta(w.up,w.aim),w.forward):w.forward;
            direction=rotate(body->pose().rotation,direction);
            out.emplace_back(w.group,trace_pulse(*world_,ground,body->world_point(w.mount),direction,w.range,w.damage*energy_.health(w.id)));
        }
        return out;
    }
    const std::vector<PulseTrace>& pulse_traces()const{return traces_;}
    const std::vector<PulseOrb>& pulse_orbs()const{return orbs_;}
    // Short, purely graphical direction marker for the selected game group.
    std::vector<std::pair<Vec3,Vec3>> pulse_guides(unsigned group)const{
        std::vector<std::pair<Vec3,Vec3>> out;
        const auto connected=attached_groups();
        if(!cab_operational())return out;
        for(const auto& w:weapons_)if(w.group==group&&energy_.alive(w.id)&&connected.contains(owners_.at(w.id))){
            const auto* b=world_->body(owners_.at(w.id));if(!b)continue;
            auto direction=w.turret?rotate(rotation_delta(w.up,w.aim),w.forward):w.forward;
            direction=rotate(b->pose().rotation,direction);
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
            if(!j.broken)out.push_back({m.id,j.kind,j.low,j.high,world_->actuator_position(m.joint),m.target,m.channel!=0,m.last_load,j.motor_work,j.brake_work,m.last_energy});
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
        for(auto& m:mechanisms_)if(m.id==id){const auto& j=world_->actuators()[m.joint];if(j.broken)return false;m.target=std::clamp(target,j.low,j.high);return true;}
        return false;
    }
    std::optional<double> actuator_position(runtime::Id id)const{for(const auto& m:mechanisms_)if(m.id==id&&!world_->actuators()[m.joint].broken)return world_->actuator_position(m.joint);return std::nullopt;}
    // Same steering range as the live input path; differential steering
    // turns by drive allocation, not by rotating the tire proxy.
    double wheel_steering_limit(const WheelState& w)const{
        return !transmission_.differential()&&w.steering?0.48*std::abs(w.steer_factor):0;
    }
    bool shift(int direction){return transmission_.shift(direction);}
    std::set<BodyId> owned_bodies()const{
        std::set<BodyId> out;for(const auto& [id,g]:clusters_){(void)g;out.insert(id);}return out;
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
    std::optional<VehicleReport> prepare_step(double dt,DriverInput input,const Ground& ground,std::vector<WheelSideSweep>* wheel_sweeps=nullptr){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!std::isfinite(input.throttle)||!std::isfinite(input.steer)||!ground.valid())return std::nullopt;
        const auto& root=body();
        const double signed_speed=dot(root.velocity(),rotate(root.pose().rotation,{0,0,1}));
        runtime::SensorFrame sensors;
        for(const auto& s:distance_sensors_)if(energy_.alive(s.id)){
            const auto* body=world_->body(owners_.at(s.id));
            if(!body)continue;
            const auto direction=rotate(body->pose().rotation,s.forward);
            sensors[s.id]=proximity(*world_,ground,body->world_point(s.mount)+direction*0.51,direction);
        }
        for(auto [id,owner]:speed_sensors_)if(energy_.alive(id))sensors[id]=runtime::signal(norm(world_->body(owner)->velocity())/20);
        for(auto [id,owner]:tilt_sensors_)if(energy_.alive(id)){
            const auto up=rotate(world_->body(owner)->pose().rotation,{0,1,0});
            sensors[id]=runtime::signal(std::acos(std::clamp(up.y,-1.0,1.0))/(std::acos(-1.0)*0.5));
        }
        for(auto [id,channel]:position_sensors_)if(channel>0&&energy_.alive(id))for(const auto& m:mechanisms_)if(m.channel==channel&&!world_->actuators()[m.joint].broken){sensors[id]=runtime::signal(std::abs(world_->actuator_position(m.joint))/m.limit);break;}
        heat_.begin();
        for(auto id:generators_)energy_.generation_scale(id,heat_.factor(id));
        if(!logic_.apply_relays(energy_)||!energy_.begin(dt))return std::nullopt;
        if(!logic_.tick(energy_,sensors)){energy_.end();return std::nullopt;}
        last_sensors_=std::move(sensors);
        const auto command=energy_.alive(cab_)?logic_.drive_command(input.throttle,input.brake,energy_):runtime::DriveCommand{0,false};
        const auto gear=transmission_.step(command.throttle,signed_speed,dt,command.brake);
        const auto connected=attached_groups();
        const bool cab_alive=energy_.alive(cab_);
        // Each motor powers its own rigid group. Electrical circuits remain
        // independent across flexible mechanical links.
        std::map<BodyId,double> power;
        double available=0;
        for(const auto& m:motors_)if(cab_alive&&energy_.alive(m.id)&&connected.contains(owners_.at(m.id))){
            const auto owner=owners_.at(m.id);
            if(owner!=root_&&!hybrid_)continue;
            const double thermal=heat_.factor(m.id);
            const double demand=std::min(1.0,std::abs(gear.demand));
            const double fraction=m.electric?energy_.consume(m.id,m.draw*demand*thermal*dt):1;
            const double force=m.force*fraction*energy_.health(m.id)*thermal;
            heat_.load(m.id,thermal>0?demand*fraction:0);
            power[owner]+=force;available+=force;
        }
        for(auto id:lamps_)if(energy_.alive(id)&&logic_.lamp_enabled(id))energy_.consume(id,2*dt);
        for(auto& m:mechanisms_){
            m.last_energy=0;
            const auto& joint=world_->actuators()[m.joint];
            if(joint.broken){m.last_load=0;continue;}
            if(auto target=logic_.actuator_target(m.id,energy_))m.target=*target;
            const double thermal=heat_.factor(m.id);
            const bool enabled=energy_.alive(m.id)&&connected.contains(owners_.at(m.id))&&thermal>0;
            const double demand=actuator_demand(world_->actuator_position(m.joint),m.target,joint.speed,m.last_load);
            const double requested=enabled?m.draw*dt*demand*thermal:0;
            const double supplied=requested>0?energy_.consume(m.id,requested):0;
            m.last_energy=requested*supplied;
            const double health=enabled?energy_.health(m.id):0;
            const double actuator_power=supplied*health*thermal;
            heat_.load(m.id,demand*actuator_power);
            world_->command_actuator(m.joint,m.target,actuator_power,m.last_energy*actuator_joules_per_energy*health);
        }
        update_winches(dt,connected,cab_alive);
        update_grippers(dt,connected,cab_alive);
        std::map<BodyId,double> cooling;
        for(auto id:radiators_)if(energy_.alive(id)){
            const auto fraction=energy_.consume(id,2*dt);
            cooling[owners_.at(id)]+=0.12*fraction*energy_.health(id);
        }
        for(auto id:generators_)if(energy_.alive(id))heat_.load(id,0.6*heat_.factor(id));
        energy_.end();
        update_weapons(dt,connected,cab_alive);
        std::map<PartId,double> cooling_by_module;
        for(const auto& [id,state]:heat_.modules()){
            (void)state;auto group=owners_.at(id);
            if(cooling.contains(group))cooling_by_module.emplace(id,std::min(1.0,cooling.at(group)));
        }
        if(!heat_.tick(dt,cooling_by_module))return std::nullopt;
        const double target=std::clamp(input.steer,-1.0,1.0)*0.48;
        steer_+=std::clamp(target-steer_,-3.3*dt,3.3*dt);
        VehicleReport report;
        report.motor_force=available;report.requested_energy=energy_.requested();report.delivered_energy=energy_.delivered();report.gear=gear.gear;
        auto supports=props_;
        if(shared_)for(const auto& [id,body]:world_->bodies()){
            (void)body;if(!clusters_.contains(id))supports.push_back(id);
        }
        std::sort(supports.begin(),supports.end());
        supports.erase(std::unique(supports.begin(),supports.end()),supports.end());
        // A motor's catalog force is the budget for its rigid group,
        // not an independent force source for every wheel. Allocate equal
        // shares across intact driven wheels; the individual drive setting
        // limits its share. Airborne wheels do not donate unused force.
        std::map<BodyId,unsigned> driven_count;
        std::map<BodyId,std::pair<double,double>> driven_span;
        for(const auto& w:wheels_)if(w.driven&&energy_.alive(w.id)&&power.contains(w.owner)){
            ++driven_count[w.owner];
            if(transmission_.differential()){
                auto [it,inserted]=driven_span.try_emplace(w.owner,w.mount.x,w.mount.x);
                if(!inserted){it->second.first=std::min(it->second.first,w.mount.x);it->second.second=std::max(it->second.second,w.mount.x);}
            }
        }
        const auto wheel_angle=[&](const WheelState& w){
            return !transmission_.differential()&&w.steering&&cab_alive&&connected.contains(w.owner)&&(w.owner==root_||hybrid_)?steer_*w.steer_factor:0;
        };
        // In a private world all tire contacts on each external body are
        // known before accumulating forces. Count only live wheels whose
        // chosen supporting geometry belongs to that body; retain geometric
        // zero-load contacts as a conservative bound. Shared worlds still
        // use the previous per-vehicle bound until a global contact pass exists.
        const bool cache_contacts=transmission_.rotational()&&!shared_&&(!supports.empty()||!world_->obstacles().empty());
        std::vector<std::optional<SceneWheelHit>> cached_contacts;
        std::vector<std::optional<TireSideHit>> cached_sides;
        std::map<BodyId,std::size_t> support_counts,side_counts;
        // Per-vehicle cap across all wheel/obstacle angular SAT probes.
        std::size_t tire_angular_budget=512;
        if(cache_contacts){
            // All geometry queries happen before any wheel force is applied.
            // Avoid building a snapshot for zero/one live wheel.
            std::optional<TireObstacleCache> geometry_cache;
            if(std::count_if(wheels_.begin(),wheels_.end(),[&](const auto& wheel){return energy_.alive(wheel.id);})>1)
                geometry_cache.emplace(*world_,supports);
            const auto* geometry=geometry_cache?&*geometry_cache:nullptr;
            cached_contacts.resize(wheels_.size());
            cached_sides.resize(wheels_.size());
            for(std::size_t k=0;k<wheels_.size();++k){
                const auto& w=wheels_[k];
                if(!energy_.alive(w.id))continue;
                const auto& chassis=*world_->body(w.owner);
                const auto orientation=chassis.pose().rotation;
                const auto angle=wheel_angle(w);
                const auto up=rotate(orientation,{0,1,0});
                const auto forward=rotate(orientation,{std::sin(angle),0,std::cos(angle)});
                const auto mount=chassis.world_point(w.mount);
                cached_contacts[k]=finite_tire_contact(*world_,ground,mount,up,forward,w.radius,w.rest+w.travel,supports,geometry);
                if(cached_contacts[k]&&cached_contacts[k]->dynamic_body)++support_counts[cached_contacts[k]->dynamic_body];
                const auto length=cached_contacts[k]?std::clamp(cached_contacts[k]->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
                if(auto tire=tire_shape(mount-up*length,up,forward,w.radius)){
                    cached_sides[k]=tire_side_contact(*world_,*tire,up,supports,geometry);
                    if(!cached_sides[k])cached_sides[k]=tire_side_sweep(*world_,*tire,up,chassis.point_velocity(tire->center),dt,supports,&chassis,&tire_angular_budget,geometry);
                    if(cached_sides[k]&&cached_sides[k]->dynamic_body)++side_counts[cached_sides[k]->dynamic_body];
                    if(wheel_sweeps&&cached_sides[k]&&cached_sides[k]->predicted&&wheel_sweeps->size()<256){
                        const auto obstacle=cached_sides[k]->dynamic_body?cached_sides[k]->dynamic_body:cached_sides[k]->obstacle;
                        if(obstacle)wheel_sweeps->push_back({w.owner,obstacle,*tire});
                    }
                }
            }
        }
        for(std::size_t k=0;k<wheels_.size();++k){
            auto& w=wheels_[k];
            auto& chassis=*world_->body(w.owner);
            const auto orientation=chassis.pose().rotation;
            const auto up=rotate(orientation,{0,1,0});
            const double share=w.mass_share;
            w.contact=w.side_contact=false;w.side_penetration=w.side_load=0;w.support_body=0;
            w.load=w.compression=w.longitudinal=w.lateral=w.drive_request=0;
            w.longitudinal_speed=w.lateral_speed=w.friction_utilization=w.bump_penetration=w.slip_speed=w.slip_ratio=0;w.grip_limited=false;
            w.previous_length=w.suspension_length;w.previous_angle=w.angle;w.previous_rotation=w.rotation;
            w.suspension_length=w.rest;
            w.angle=wheel_angle(w);
            auto mount=chassis.world_point(w.mount);
            w.center=mount-up*w.rest;
            if(!energy_.alive(w.id)){w.angular_speed=0;continue;}
            const bool rotational=transmission_.rotational();
            const auto request=[&](){
                double drive=0;
                if(w.driven&&!gear.brake&&driven_count.contains(w.owner))drive=power.at(w.owner)*gear.demand*gear.multiplier*w.drive/double(driven_count.at(w.owner));
                if(transmission_.differential()&&driven_span.contains(w.owner)){
                    const auto [low,high]=driven_span.at(w.owner);
                    drive*=Transmission::differential_share(w.mount.x,low,high,steer_/0.48);
                }
                return drive;
            };
            double brake_budget=0;
            if(rotational){
                const double brake_torque=gear.brake&&connected.contains(w.owner)?w.mass_share*9.81*w.radius*w.brake:0;
                brake_budget=brake_torque*dt;
                w.drive_request=request();
                w.angular_speed=tire_free_spin(w.angular_speed,w.drive_request,w.radius,w.inertia,0,dt);
                w.angular_speed=tire_apply_brake(w.angular_speed,w.inertia,brake_budget);
            }
            const auto free_roll=[&](){if(rotational)w.rotation=std::remainder(w.rotation+w.angular_speed*dt,2*std::acos(-1.0));};
            const Vec3 local{std::sin(w.angle),0,std::cos(w.angle)};
            const auto forward=rotate(orientation,local);
            const auto scene=cache_contacts?cached_contacts[k]:finite_tire_contact(*world_,ground,mount,up,forward,w.radius,w.rest+w.travel,supports);
            // Sidewall/curb collision at the mechanically reachable pose,
            // independent of whether the suspension has ground support.
            const double side_length=scene?std::clamp(scene->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
            w.suspension_length=side_length;w.center=mount-up*side_length;
            const auto side_hit=[&]()->std::optional<TireSideHit>{
                if(cache_contacts)return cached_sides[k];
                if(auto tire=tire_shape(w.center,up,forward,w.radius))return tire_side_contact(*world_,*tire,up,supports);
                return std::nullopt;
            }();
            if(const auto& side=side_hit){
                    auto* other=side->dynamic_body?world_->body(side->dynamic_body):nullptr;
                    const auto relative=chassis.point_velocity(side->point)-(other?other->point_velocity(side->point):side->surface_velocity);
                    w.side_contact=true;w.side_penetration=side->depth;
                    // Compressive, damped, bounded reaction; no adhesion or
                    // drive force on a wall. Equal reaction on dynamic props.
                    const double speed=dot(relative,side->normal);
                    w.side_load=std::clamp(w.spring*2*side->depth-w.damping*speed,0.0,w.max_force);
                    if(cache_contacts&&(other||side->predicted)){
                        // Side response conservatively includes all selected
                        // tread and side constraints on this dynamic body.
                        const auto contacts=other?side_counts.at(side->dynamic_body)+
                            (support_counts.contains(side->dynamic_body)?support_counts.at(side->dynamic_body):0):std::size_t(1);
                        const auto inverse=tire_point_inverse_mass(chassis,other,side->point,side->normal,share,contacts);
                        w.side_load=side->predicted
                            ?tire_predictive_side_load(speed,side->fraction,inverse,dt,w.max_force)
                            :tire_side_implicit_load(side->depth,w.spring,w.damping,speed,w.max_force,inverse,dt);
                    }
                    const auto force=side->normal*w.side_load;
                    if(!chassis.add_force(force,side->point))return std::nullopt;
                    if(other&&!other->add_force(force*(-1),side->point))return std::nullopt;
            }
            if(!scene){free_roll();continue;}
            const auto* hit=&scene->hit;
            auto* support_body=scene->dynamic_body?world_->body(scene->dynamic_body):nullptr;
            const double length=hit->length;
            const double used=std::clamp(length,w.rest-w.travel,w.rest+w.travel);
            w.suspension_length=used;
            w.center=mount-up*used;
            const auto point=hit->point,normal=hit->normal;
            w.normal=normal;w.surface=hit->surface;w.contact=true;w.support_body=scene->dynamic_body;++report.grounded;
            w.compression=std::max(0.0,w.rest-used);
            const auto pv=chassis.point_velocity(point)-(support_body?support_body->point_velocity(point):scene->surface_velocity);
            const double vertical=dot(pv,normal);
            w.bump_penetration=suspension_bump(length,w.rest,w.travel);
            w.load=suspension_load(length,w.rest,w.travel,w.spring,w.damping,vertical,w.max_force);
            if(cache_contacts&&support_body){
                // Include rotational and translational point response of
                // both bodies, using the same contact allocation as traction.
                const auto inverse=tire_point_inverse_mass(chassis,support_body,point,normal,share,support_counts.at(scene->dynamic_body));
                w.load=suspension_implicit_load(length,w.rest,w.travel,w.spring,w.damping,vertical,w.max_force,inverse,dt);
            }
            const auto profile=surface_profile(w.surface);
            // Rolling loss follows the actual suspension load, not the
            // nominal mass share. Apply once even with a degenerate tangent.
            if(rotational)w.angular_speed=tire_loaded_rolling_loss(w.angular_speed,w.radius,w.inertia,w.load,0.04+profile.drag,dt);
            auto heading=forward;heading=heading-normal*dot(heading,normal);
            const double length_h=norm(heading);
            if(length_h<1e-8){
                // A degenerate tangent basis cannot cancel the suspension.
                const auto force=normal*w.load;
                if(!chassis.add_force(force,point))return std::nullopt;
                if(support_body&&!support_body->add_force(force*(-1),point))return std::nullopt;
                free_roll();continue;
            }
            heading=heading/length_h;
            const auto lateral=cross(normal,heading);
            const double long_speed=dot(pv,heading),lat_speed=dot(pv,lateral);
            w.longitudinal_speed=long_speed;w.lateral_speed=lat_speed;
            const double mu=profile.grip*0.6*w.grip*(w.offroad?profile.offroad:1);
            // Bounded per-wheel slip correction; force model (not full
            // rotating tire dynamics). Normalize combined force to friction circle.
            const double resist=(0.04+profile.drag)*share*long_speed;
            w.drive_request=request();
            double longitudinal=w.drive_request-resist;
            double side=-lat_speed*share*0.22/dt;
            if(rotational){
                w.slip_speed=w.angular_speed*w.radius-long_speed;
                w.slip_ratio=w.slip_speed/std::max({1.0,std::abs(long_speed),std::abs(w.angular_speed*w.radius)});
                const auto contacts=cache_contacts&&support_body?support_counts.at(scene->dynamic_body):wheels_.size();
                const auto inverse=tire_point_inverse_mass(chassis,support_body,point,heading,share,contacts);
                const auto lateral_inverse=tire_point_inverse_mass(chassis,support_body,point,lateral,share,contacts);
                const auto coupled=tire_cross_inverse_mass(chassis,support_body,point,heading,lateral,share,contacts,inverse,lateral_inverse);
                const auto requested=brake_budget>0&&w.angular_speed==0
                    ?tire_locked_tangent_request(w.slip_speed,lat_speed,inverse,lateral_inverse,coupled,w.radius,w.inertia,brake_budget,dt)
                    :tire_tangent_request(w.slip_speed,lat_speed,inverse+w.radius*w.radius/w.inertia,lateral_inverse,coupled,dt);
                longitudinal=requested.longitudinal;side=requested.lateral;
            }else if(gear.brake&&connected.contains(w.owner)){
                // Brake supplements rolling resistance but cannot reverse
                // longitudinal motion by itself in one isolated wheel share.
                const double stop=-long_speed*share/dt;
                longitudinal=std::clamp(-long_speed*share*w.brake*0.35/dt-resist,std::min(0.0,stop),std::max(0.0,stop));
            }
            const double limit=mu*w.load,combined=std::hypot(longitudinal,side);
            w.grip_limited=combined>limit;
            if(w.grip_limited){longitudinal*=limit/combined;side*=limit/combined;}
            w.friction_utilization=limit>1e-9?std::min(1.0,combined/limit):(combined>1e-9?1.0:0.0);
            w.longitudinal=longitudinal;w.lateral=side;
            if(rotational){
                // Spend only the unused brake budget, after the actual
                // friction-limited impulse (not the unconstrained request).
                w.angular_speed=tire_reaction(w.angular_speed,longitudinal,w.radius,w.inertia,dt);
                w.angular_speed=tire_apply_brake(w.angular_speed,w.inertia,brake_budget);
            }else w.angular_speed=long_speed/w.radius;
            w.rotation=std::remainder(w.rotation+w.angular_speed*dt,2*std::acos(-1.0));
            const auto force=normal*w.load+heading*longitudinal+lateral*side;
            if(!chassis.add_force(force,point))return std::nullopt;
            if(support_body&&!support_body->add_force(force*(-1),point))return std::nullopt;
        }
        return report;
    }
    void finish_step(VehicleReport& report,const WorldReport& result){
        // Both standalone and Arena shared-world ticks reach this point.
        // Next-tick holding demand follows actual motor impulse, not the
        // passive mechanical stop or unpowered structural reaction.
        for(auto& m:mechanisms_){
            const auto& joint=world_->actuators()[m.joint];
            const double nominal=joint.force*energy_.step_seconds();
            m.last_load=!joint.broken&&nominal>0?std::clamp(std::abs(joint.motor_impulse)/nominal,0.0,1.0):0;
        }
        report.chassis=result.ground_reports.at(root_);
        report.heat=heat_.maximum();report.overheated=heat_.overheated();
        if(collision_damage_){
            for(const auto& event:result.impacts){
                const double amount=std::clamp(event.severity()*0.015,0.0,500.0);
                if(amount<2)continue;
                if(hit_at(event.a,event.point,amount))++report.damage_events;
                if(event.b&&hit_at(event.b,event.point,amount))++report.damage_events;
            }
        }
        report.speed=dot(body().velocity(),rotate(body().pose().rotation,{0,0,1}));
    }
public:
    std::optional<VehicleReport> step(double dt,DriverInput input={},const Ground& ground={}){
        if(shared_)return std::nullopt; // shared worlds are stepped only by Arena
        std::vector<WheelSideSweep> wheel_sweeps;
        auto report=prepare_step(dt,input,ground,&wheel_sweeps);if(!report)return std::nullopt;
        auto result=world_->step(dt,{0,-9.81,0},&ground,wheel_sweeps);if(!result)return std::nullopt;
        finish_step(*report,*result);
        report->pulse_events=collect_pulses(ground,dt);report->pulses=report->pulse_events.size();report->pulse_activations=activations_;
        for(const auto& shot:report->pulse_events)if(apply_pulse(shot))++report->pulse_hits;
        report->world=std::move(*result);return report;
    }
};
} // namespace cv::physics
