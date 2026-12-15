#pragma once
// Inline definitions included after Vehicle is declared.
namespace cv::physics {
inline std::optional<Vehicle> Vehicle::create_impl(const domain::Blueprint& input,Vec3 origin,const frame::Design* hybrid,bool reverse_heading){
        domain::Blueprint b;
        if(domain::replace(b,input)!=domain::Fault::none)return std::nullopt;
        domain::Plan plan;
        frame::Assembly assembly;
        frame::MultiAssembly multi;
        const bool flexible=hybrid&&frame::uses_multi(*hybrid);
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
            if(domain::authored_joint_edge(link.type)){
                const bool steering=link.type==domain::Edge::steering;
                const auto cell=steering?link.basis.y:link.basis.x;
                const Vec3 axis{double(cell.x),double(cell.y),double(cell.z)};
                const double limit=runtime::number(p->settings,"suspension_joint","angle_deg",30)*std::acos(-1.0)/180;
                const double strength=1500*runtime::number(p->settings,"suspension_joint","joint_strength",100)/100;
                auto joint=steering?world.actuator(a,d,JointKind::hinge,world_point(link.pivot),direction(axis),-limit,limit,2.0,1200,strength):
                    world.passive_hinge(a,d,world_point(link.pivot),direction(axis),limit,strength);
                if(!joint)return std::nullopt;
                ports.push_back({true,*joint,link.part_a,link.part_b});
                if(steering){
                    Mechanism m{p->id,*joint,0,limit,domain::find_spec(p->kind)->draw,0};
                    m.driver_steering=true;
                    const auto wheel_id=plan.clusters.at(link.b).wheels.front();
                    const auto wheel=std::find_if(b.parts.begin(),b.parts.end(),[&](const auto& part){return part.id==wheel_id;});
                    if(wheel==b.parts.end())return std::nullopt;
                    m.driver_gain=runtime::number(wheel->settings,"wheel_config","steering",100)/100;
                    mechanisms.push_back(m);
                }
                continue;
            }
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
                const auto& support=*domain::wheel_face_support(b,wheel_index,p,*support_direction);
                w.explicit_hub=domain::explicit_hub(support);
                w.physical_steering=support.kind=="steering_knuckle";
                w.steering=w.steering||w.physical_steering;
            }
            w.suspension_length=w.previous_length=w.rest;
            // Native spring uses N/m and a share of chassis mass. Legacy
            // stiffness is dimensionless in its backend, so retune explicitly.
            w.spring=share*domain::wheel_spring_per_mass(w.offroad,w.explicit_hub)*factor("spring");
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
} // namespace cv::physics
