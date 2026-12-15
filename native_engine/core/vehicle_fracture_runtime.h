#pragma once
// Inline definitions included after Vehicle is declared.
namespace cv::physics {
    // Resolve the surviving mounting face in the same design-space frame.
    // The original blueprint is immutable; destroyed/broken faces and
    // faces on other fragments must not retain an artificial hub offset.
inline void Vehicle::refresh_wheel_mount(WheelState& w,const domain::Index& ix,
                             const std::map<PartId,BodyId>& owners,const Damage& damage,const Body& previous)const{
        const auto& p=design_.parts[ix.rows.at(w.id)];
        const auto dir=domain::wheel_support_direction_if(design_,ix,p,[&](const domain::Part& support){
            auto owner=owners.find(support.id);
            return owner!=owners.end()&&owner->second==w.owner&&!damage.destroyed().contains(support.id)&&
                !damage.broken().contains(bond(w.id,support.id));
        });
        const auto* support=dir?domain::wheel_face_support(design_,ix,p,*dir):nullptr;
        const auto geometry=domain::supported_suspension_geometry(p,support);
        const bool hub=support&&domain::explicit_hub(*support);
        w.physical_steering=support&&support->kind=="steering_knuckle";
        w.steering=domain::find_spec(p.kind)->has(domain::Flag::steer)||w.physical_steering;
        const double ratio=domain::wheel_spring_per_mass(w.offroad,hub)/domain::wheel_spring_per_mass(w.offroad,w.explicit_hub);
        w.spring*=ratio;w.damping*=std::sqrt(ratio);
        w.explicit_hub=hub;w.attached=dir.has_value();
        w.attachment=w.mount;
        if(dir)w.attachment=w.mount+Vec3{double(dir->x),double(dir->y),double(dir->z)}*0.5;
        w.rest=geometry.rest;w.travel=geometry.travel;
        w.suspension_length=std::clamp(w.suspension_length,w.rest-w.travel,w.rest+w.travel);
        w.previous_length=w.suspension_length;
        w.center=previous.world_point(w.mount)-rotate(previous.pose().rotation,{0,1,0})*w.suspension_length;
    }
inline bool Vehicle::apply_hybrid_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy,frame::FrameDamage next_frame){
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
        std::vector<std::pair<BodyId,Body>> pieces;pieces.reserve(fragments->size());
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
            std::optional<BodyId> candidate;
            const auto add=[&](BodyId owner){
                if(candidate&&*candidate!=owner)return false;
                candidate=owner;return true;
            };
            for(const auto& n:hybrid_->nodes)if(n.id==id&&n.port&&next_energy.alive(n.port->part))
                if(!add(owners.at(n.port->part)))return std::nullopt;
            for(const auto& beam:hybrid_->beams)if((beam.a==id||beam.b==id)&&!next_frame.beams.contains(beam.id))
                if(!add(beam_owners.at(beam.id)))return std::nullopt;
            return candidate;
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
        // Preserve surviving authored hinge endpoints exactly as in the
        // block-only fracture path. Destroyed mating parts release the joint.
        std::vector<JointBinding> links;
        for(const auto& p:link_ports_){
            if(p.actuator?world_->actuators().at(p.index).broken:world_->pins().at(p.index).broken)continue;
            if(owners_.at(p.a)!=old&&owners_.at(p.b)!=old)continue;
            const bool broken=!next_energy.alive(p.a)||!next_energy.alive(p.b)||next_damage.broken().contains(bond(p.a,p.b));
            links.push_back({p.actuator,p.index,owners.at(p.a),owners.at(p.b),broken});
        }
        if(!world_->replace_body(old,std::move(pieces),links,bindings))return false;
        owners_=std::move(owners);beam_owners_=std::move(beam_owners);clusters_=std::move(clusters);wheels_=std::move(wheels);
        damage_=std::move(next_damage);energy_=std::move(next_energy);frame_damage_=std::move(next_frame);
        for(auto& [id,owner]:speed_sensors_)owner=owners_.at(id);
        for(auto& [id,owner]:tilt_sensors_)owner=owners_.at(id);
        return true;
    }
inline bool Vehicle::apply_fracture(BodyId old,Damage next_damage,runtime::Energy next_energy){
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
        std::vector<std::pair<BodyId,Body>> pieces;pieces.reserve(fragments->size());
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
} // namespace cv::physics
