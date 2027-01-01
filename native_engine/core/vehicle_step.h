#pragma once
// Inline definitions included after Vehicle is declared.
namespace cv::physics {
inline std::optional<VehicleReport> Vehicle::prepare_step(double dt,DriverInput input,const Ground& ground,std::vector<WheelSideSweep>* wheel_sweeps){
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
        const double steering_target=std::clamp(input.steer,-1.0,1.0)*0.48;
        steer_+=std::clamp(steering_target-steer_,-3.3*dt,3.3*dt);
        const auto turn=steer_/0.48;
        const double yaw_rate=tracked()?dot(root.angular_velocity(),rotate(root.pose().rotation,{0,1,0})):0;
        const TrackInput tracks{command.throttle,TrackInput::governed_turn(turn,yaw_rate)};
        const auto gear=transmission_.step(tracked()?tracks.peak():command.throttle,
            tracked()&&command.throttle==0?0:signed_speed,dt,command.brake);
        const auto connected=attached_groups();
        const bool cab_alive=energy_.alive(cab_);
        const bool rotational=transmission_.rotational(),differential=transmission_.differential();
        const double motor_demand=std::min(1.0,std::abs(gear.demand));
        // A motor's catalog force is the budget for its rigid group,
        // not an independent force source for every wheel. Allocate equal
        // shares across intact driven wheels; the individual drive setting
        // limits its share. Airborne wheels do not donate unused force.
        std::map<BodyId,unsigned> driven_count;
        std::map<BodyId,std::pair<double,double>> driven_span;
        for(const auto& w:wheels_)if(w.driven&&energy_.alive(w.id)){
            ++driven_count[w.owner];
            if(differential&&(!tracked()||w.drive>0)){
                auto [it,inserted]=driven_span.try_emplace(w.owner,w.mount.x,w.mount.x);
                if(!inserted){it->second.first=std::min(it->second.first,w.mount.x);it->second.second=std::max(it->second.second,w.mount.x);}
            }
        }
        // Electric consumption and heat follow the absolute signed requests,
        // never their cancelling sum. A disconnected group cannot donate power.
        const auto track_share=[&](const WheelState& w){
            const auto span=driven_span.find(w.owner);
            if(span==driven_span.end())return 0.0;
            return tracks.share(w.mount.x,span->second.first,span->second.second);
        };
        std::map<BodyId,double> effort;
        if(tracked())for(const auto& w:wheels_)if(w.driven&&energy_.alive(w.id))
            effort[w.owner]+=std::abs(track_share(w))*w.drive/double(driven_count.at(w.owner));
        // Each motor powers its own rigid group. Electrical circuits remain
        // independent across flexible mechanical links.
        std::map<BodyId,double> power;
        double available=0;
        for(const auto& m:motors_)if(cab_alive&&energy_.alive(m.id)&&connected.contains(owners_.at(m.id))){
            const auto owner=owners_.at(m.id);
            // Validated authored groups may have their own local motor.
            const double thermal=heat_.factor(m.id);
            const double demand=motor_demand*(tracked()?std::min(1.0,effort[owner]):1.0);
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
            if(m.driver_steering){
                // The wheel's body follows the actual hinge, not the command.
                // No double steering and no work if the local circuit is empty.
                m.target=cab_alive&&!differential?std::clamp(input.steer*m.driver_gain,-1.0,1.0)*m.limit:0;
            }else if(auto target=logic_.actuator_target(m.id,energy_))m.target=*target;
            const double thermal=heat_.factor(m.id);
            const bool enabled=energy_.alive(m.id)&&connected.contains(owners_.at(m.id))&&thermal>0&&(!m.driver_steering||cab_alive);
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
            (void)state;const auto group=owners_.at(id);
            if(const auto it=cooling.find(group);it!=cooling.end())cooling_by_module.emplace(id,std::min(1.0,it->second));
        }
        if(!heat_.tick(dt,cooling_by_module))return std::nullopt;
        VehicleReport report;
        report.motor_force=available;report.requested_energy=energy_.requested();report.delivered_energy=energy_.delivered();report.gear=gear.gear;
        auto& supports=scratch_.supports;supports.assign(props_.begin(),props_.end());
        if(shared_)for(const auto& [id,body]:world_->bodies()){
            (void)body;if(!clusters_.contains(id))supports.push_back(id);
        }
        std::sort(supports.begin(),supports.end());
        supports.erase(std::unique(supports.begin(),supports.end()),supports.end());
        // Skid turns require lateral scrub. Relax only the lateral contact
        // solve during steering, preserving the normal load and friction cap.
        const auto lateral_response=[&](BodyId owner){
            constexpr double normal=0.22;
            if(!tracked()||gear.brake||gear.gear==0||!power.contains(owner)||power.at(owner)<=0)return normal;
            const auto span=driven_span.find(owner);
            if(span==driven_span.end()||span->second.first==span->second.second)return normal;
            return normal/(1+22*std::abs(turn));
        };
        const auto wheel_angle=[&](const WheelState& w){
            return !differential&&w.steering&&!w.physical_steering&&cab_alive&&connected.contains(w.owner)&&(w.owner==root_||hybrid_)?steer_*w.steer_factor:0;
        };
        // In a private world all tire contacts on each external body are
        // known before accumulating forces. Count only live wheels whose
        // chosen supporting geometry belongs to that body; retain geometric
        // zero-load contacts as a conservative bound. Shared worlds still
        // use the previous per-vehicle bound until a global contact pass exists.
        const bool cache_contacts=rotational&&!shared_&&(!supports.empty()||!world_->obstacles().empty());
        auto& frames=scratch_.frames;frames.clear();
        auto& cached_contacts=scratch_.contacts;cached_contacts.clear();
        auto& cached_sides=scratch_.sides;cached_sides.clear();
        std::map<BodyId,std::size_t> support_counts,side_counts;
        // Per-vehicle cap across all wheel/obstacle angular SAT probes.
        std::size_t tire_angular_budget=512;
        if(cache_contacts){
            // All geometry queries happen before any wheel force is applied.
            // Avoid building a snapshot for zero/one live wheel.
            const TireObstacleCache* geometry=nullptr;
            if(std::count_if(wheels_.begin(),wheels_.end(),[&](const auto& wheel){return energy_.alive(wheel.id);})>1){
                scratch_.geometry.rebuild(*world_,supports);geometry=&scratch_.geometry;
            }
            frames.resize(wheels_.size());
            cached_contacts.resize(wheels_.size());
            cached_sides.resize(wheels_.size());
            for(std::size_t k=0;k<wheels_.size();++k){
                const auto& w=wheels_[k];
                if(!energy_.alive(w.id))continue;
                const auto& chassis=*world_->body(w.owner);
                frames[k]=wheel_contact_frame(chassis,w.mount,wheel_angle(w));
                const auto& [mount,up,forward,angle]=frames[k];
                (void)angle;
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
            const bool alive=energy_.alive(w.id);
            const auto angle=wheel_angle(w);
            // Prepass frames remain valid because add_force changes neither
            // pose nor momentum. Dead wheels still get presentation updates.
            const auto frame=cache_contacts&&alive?frames[k]:wheel_contact_frame(chassis,w.mount,angle);
            const auto& up=frame.up;
            const double share=w.mass_share;
            w.contact=w.side_contact=false;w.side_penetration=w.side_load=0;w.support_body=0;
            w.load=w.compression=w.longitudinal=w.lateral=w.drive_request=0;
            w.longitudinal_speed=w.lateral_speed=w.friction_utilization=w.bump_penetration=w.slip_speed=w.slip_ratio=0;w.grip_limited=false;
            w.previous_length=w.suspension_length;w.previous_angle=w.angle;w.previous_rotation=w.rotation;
            w.suspension_length=w.rest;
            w.angle=frame.angle;
            const auto mount=frame.mount;
            w.center=mount-up*w.rest;
            if(!alive){w.angular_speed=0;continue;}
            const auto request=[&](){
                double drive=0;
                if(w.driven&&!gear.brake){
                    const auto count=driven_count.find(w.owner);
                    if(count!=driven_count.end()&&power.contains(w.owner))drive=power.at(w.owner)*gear.demand*gear.multiplier*w.drive/double(count->second);
                }
                if(tracked())return drive*track_share(w);
                const auto span=driven_span.find(w.owner);
                if(differential&&span!=driven_span.end()){
                    const auto [low,high]=span->second;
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
            const auto forward=frame.forward;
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
            if(!rotational)w.drive_request=request();
            double longitudinal=w.drive_request-resist;
            const double lateral_gain=lateral_response(w.owner);
            double side=-lat_speed*share*lateral_gain/dt;
            if(rotational){
                w.slip_speed=w.angular_speed*w.radius-long_speed;
                w.slip_ratio=w.slip_speed/std::max({1.0,std::abs(long_speed),std::abs(w.angular_speed*w.radius)});
                const auto contacts=cache_contacts&&support_body?support_counts.at(scene->dynamic_body):wheels_.size();
                const auto inverse=tire_point_inverse_mass(chassis,support_body,point,heading,share,contacts);
                const auto lateral_inverse=tire_point_inverse_mass(chassis,support_body,point,lateral,share,contacts);
                const auto coupled=tire_cross_inverse_mass(chassis,support_body,point,heading,lateral,share,contacts,inverse,lateral_inverse);
                const auto requested=brake_budget>0&&w.angular_speed==0
                    ?tire_locked_tangent_request(w.slip_speed,lat_speed,inverse,lateral_inverse,coupled,w.radius,w.inertia,brake_budget,dt,lateral_gain)
                    :tire_tangent_request(w.slip_speed,lat_speed,inverse+w.radius*w.radius/w.inertia,lateral_inverse,coupled,dt,lateral_gain);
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
        if(tracked()){
            auto& rollers=scratch_.track_rollers;
            for(auto& w:wheels_)if(energy_.alive(w.id))rollers.push_back(&w);
            for_track_rows(rollers,[&](auto row){couple_track_row(row,dt);});
            rollers.clear();
        }
        return report;
    }
inline void Vehicle::finish_step(VehicleReport& report,const WorldReport& result){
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
} // namespace cv::physics
