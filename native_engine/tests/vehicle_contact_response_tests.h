#pragma once

// Included by vehicle_physics_test.cpp after its shared fixtures.
// Keep the original solver settings, assertions and scenario order.

static void support_contact_count(){
    // Verify the actual force request against a pre-step geometric contact
    // snapshot for decks supporting one or two wheels of a six-wheel car.
    for(std::size_t count:{std::size_t(1),std::size_t(2)}){
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"support count fixture");
        const Vec3 center{2,0.45,count==1?0.0:-0.5},half{0.35,0.20,count==1?0.45:0.55};
        check(v->add_prop({90,PropKind::platform,center,half,5,{}}),"support count deck");
        Ground ground;
        struct Response {std::size_t index;double longitudinal,lateral,cross,normal_load;};
        std::vector<Response> response;
        const auto& chassis=v->body();
        for(std::size_t k=0;k<v->wheels().size();++k){
            const auto& w=v->wheels()[k];
            const auto orientation=chassis.pose().rotation;
            const auto up=rotate(orientation,{0,1,0}),forward=rotate(orientation,{0,0,1});
            const auto hit=finite_tire_contact(v->world(),ground,chassis.world_point(w.mount),up,forward,w.radius,w.rest+w.travel,{90});
            if(!hit||hit->dynamic_body!=90)continue;
            const auto normal=hit->hit.normal;
            auto heading=forward-normal*dot(forward,normal);heading=heading/norm(heading);
            const auto lateral=cross(normal,heading);
            const auto* deck=v->world().body(90);
            const auto a=tire_point_inverse_mass(chassis,deck,hit->hit.point,heading,w.mass_share,count);
            const auto b=tire_point_inverse_mass(chassis,deck,hit->hit.point,lateral,w.mass_share,count);
            const auto inverse=tire_point_inverse_mass(chassis,deck,hit->hit.point,normal,w.mass_share,count);
            const auto speed=dot(chassis.point_velocity(hit->hit.point)-deck->point_velocity(hit->hit.point),normal);
            const auto load=suspension_implicit_load(hit->hit.length,w.rest,w.travel,w.spring,w.damping,speed,w.max_force,inverse,dt);
            response.push_back({k,a,b,tire_cross_inverse_mass(chassis,deck,hit->hit.point,heading,lateral,w.mass_share,count,a,b),load});
        }
        check(response.size()==count,"deck supports exact wheel count");
        run(*v,1,{0.1,0,false},ground);
        std::size_t actual=0;
        for(const auto& w:v->wheels())actual+=w.contact&&w.support_body==90;
        check(actual==count,"cached geometry preserves contacts");
        for(const auto& r:response){
            const auto& w=v->wheels()[r.index];
            check(w.contact&&w.support_body==90&&w.slip_speed>0,"driven deck contact");
            check(std::abs(w.load-r.normal_load)<1e-8&&w.load>0,"dynamic suspension uses actual normal response and contact count");
            auto f=tire_tangent_request(w.slip_speed,w.lateral_speed,r.longitudinal+w.radius*w.radius/w.inertia,r.lateral,r.cross,dt);
            const auto profile=surface_profile(w.surface);
            const double limit=profile.grip*0.6*w.grip*(w.offroad?profile.offroad:1)*w.load;
            const double combined=std::hypot(f.longitudinal,f.lateral);
            if(combined>limit){f.longitudinal*=limit/combined;f.lateral*=limit/combined;}
            check(std::abs(w.longitudinal-f.longitudinal)<1e-8&&std::abs(w.lateral-f.lateral)<1e-8,"actual support contact count controls both tire axes");
        }
    }
}

static void contact_cache_parity(){
    // Scratch rebuild retains storage but never stale IDs or geometry.
    {
        World world;
        auto body=Body::box({0,1,0},{0.5,0.5,0.5},20);
        check(body&&world.add_body(7,std::move(*body))&&world.add_obstacle(9,{3,1,0},{1,1,1}),"scratch geometry fixture");
        const auto& carrier=*world.body(7);
        const Vec3 local_mount{0.25,0.5,-0.75};
        for(double angle:{-0.48,0.0,0.48}){
            const auto frame=wheel_contact_frame(carrier,local_mount,angle);
            check(norm(frame.mount-carrier.world_point(local_mount))==0&&
                  norm(frame.up-rotate(carrier.pose().rotation,{0,1,0}))==0&&
                  norm(frame.forward-rotate(carrier.pose().rotation,{std::sin(angle),0,std::cos(angle)}))==0&&frame.angle==angle,
                  "wheel frame exact parity");
        }
        TireObstacleCache cache(world,{7,7,999});
        check(cache.dynamic.size()==2&&cache.obstacles.size()==1,"cache preserves valid duplicate prop order");
        const auto uncached=finite_tire_contact(world,Ground{}, {0,2.5,0},{0,1,0},{0,0,1},0.49,1,{7,7,999});
        const auto cached=finite_tire_contact(world,Ground{}, {0,2.5,0},{0,1,0},{0,0,1},0.49,1,{7,7,999},&cache);
        check(uncached&&cached&&cached->dynamic_body==7&&uncached->dynamic_body==cached->dynamic_body&&
              uncached->hit.length==cached->hit.length&&norm(uncached->hit.point-cached->hit.point)==0&&
              norm(uncached->hit.normal-cached->hit.normal)==0,"cached and direct support parity");
        const auto capacity=cache.dynamic.front().shape.boxes.capacity();
        check(world.body(7)->reset({{2,1,0},{}},{}),"move scratch support");
        cache.rebuild(world,{7});
        check(cache.dynamic.size()==1&&cache.dynamic.front().id==7&&cache.dynamic.front().shape.boxes.capacity()==capacity,"reuse compound storage");
        check(std::abs(cache.dynamic.front().shape.boxes.front().center.x-2)<1e-12,"rebuild moved geometry");
        check(world.remove_bodies({7})&&world.remove_obstacle(9),"remove scratch support");
        cache.rebuild(world,{7});
        check(cache.dynamic.empty()&&cache.obstacles.empty(),"no stale geometry after removal");
    }
}

static void dynamic_curb_response(){
    // A real dynamic curb at the same pose as the established static
    // side-contact fixture. Predict forces from the pre-step geometry.
    for(double mass:{5.0,100.0}){
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"dynamic side contact fixture");
        // Preserve the force telemetry from this tick: collision damage
        // may otherwise fracture the vehicle and clear its wheel state.
        v->collision_damage(false);
        check(v->add_prop({90,PropKind::crate,{2.22,0.55,0},{0.10,0.55,0.35},mass,{}}),"dynamic curb");
        const auto& chassis=v->body();
        const auto* curb=v->world().body(90);
        Ground ground;
        std::vector<std::optional<TireSideHit>> sides;
        std::size_t contacts=0,side_count=0;
        for(const auto& w:v->wheels()){
            const auto up=rotate(chassis.pose().rotation,{0,1,0});
            const auto forward=rotate(chassis.pose().rotation,{0,0,1});
            const auto mount=chassis.world_point(w.mount);
            const auto tread=finite_tire_contact(v->world(),ground,mount,up,forward,w.radius,w.rest+w.travel,{90});
            if(tread&&tread->dynamic_body==90)++contacts;
            const double length=tread?std::clamp(tread->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
            const auto tire=tire_shape(mount-up*length,up,forward,w.radius);
            check(bool(tire),"dynamic curb tire geometry");
            sides.push_back(tire_side_contact(v->world(),*tire,up,{90}));
            if(sides.back()&&sides.back()->dynamic_body==90){++contacts;++side_count;}
        }
        check(side_count>0,"dynamic curb exercises side contact");
        std::vector<double> expected(v->wheels().size());
        for(std::size_t k=0;k<sides.size();++k)if(sides[k]&&sides[k]->dynamic_body==90){
            const auto& s=*sides[k];const auto& w=v->wheels()[k];
            const auto speed=dot(chassis.point_velocity(s.point)-curb->point_velocity(s.point),s.normal);
            const auto inverse=tire_point_inverse_mass(chassis,curb,s.point,s.normal,w.mass_share,contacts);
            expected[k]=tire_side_implicit_load(s.depth,w.spring,w.damping,speed,w.max_force,inverse,dt);
            check(expected[k]>0&&expected[k]<std::clamp(2*w.spring*s.depth-w.damping*speed,0.0,w.max_force),"dynamic curb feedback reduces raw reaction");
        }
        // Exercise the public complete tick rather than the private
        // Arena preparation phase. Wheel force telemetry is sampled before
        // world integration and remains available after the tick.
        check(bool(v->step(dt,{},ground)),"dynamic curb full physics tick");
        check(v->wheels().size()==expected.size(),"dynamic curb preserves wheel count");
        for(std::size_t k=0;k<sides.size();++k)if(expected[k]>0){
            const auto& w=v->wheels()[k];
            check(w.side_contact&&std::abs(w.side_load-expected[k])<1e-8,"production dynamic side response");
        }
    }
}

static void predictive_side_response(){
    {
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"predictive vehicle fixture");
        v->collision_damage(false);
        check(v->add_obstacle(90,{2.35,0.55,0},{0.10,0.55,0.35}),"separated curb");
        const auto& chassis=v->body();
        check(v->impulse(v->root_id(),{24/chassis.inverse_mass(),0,0},chassis.pose().center),"lateral approach velocity");
        Ground ground;std::vector<double> expected(v->wheels().size());
        bool predicted=false;
        for(std::size_t k=0;k<v->wheels().size();++k){
            const auto& w=v->wheels()[k];
            const auto up=rotate(chassis.pose().rotation,{0,1,0}),forward=rotate(chassis.pose().rotation,{0,0,1});
            const auto mount=chassis.world_point(w.mount);
            const auto tread=finite_tire_contact(v->world(),ground,mount,up,forward,w.radius,w.rest+w.travel,{});
            const auto length=tread?std::clamp(tread->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
            const auto tire=tire_shape(mount-up*length,up,forward,w.radius);
            check(bool(tire),"predictive vehicle tire");
            if(tire_side_contact(v->world(),*tire,up,{}))continue;
            const auto hit=tire_side_sweep(v->world(),*tire,up,chassis.point_velocity(tire->center),dt,{});
            if(!hit)continue;
            const auto inverse=tire_point_inverse_mass(chassis,nullptr,hit->point,hit->normal,w.mass_share,1);
            expected[k]=tire_predictive_side_load(dot(chassis.point_velocity(hit->point)-hit->surface_velocity,hit->normal),hit->fraction,inverse,dt,w.max_force);
            predicted|=expected[k]>0;
        }
        check(predicted,"vehicle fixture has an approaching swept side hit");
        run(*v,1,{},ground);
        check(v->wheels().size()==expected.size(),"predictive wheel count preserved");
        for(std::size_t k=0;k<expected.size();++k)if(expected[k]>0){
            const auto& w=v->wheels()[k];
            check(w.side_contact&&w.side_penetration==0&&std::abs(w.side_load-expected[k])<1e-8,"production speculative force before penetration");
        }
    }
}

static void static_side_response(){
    {
        auto sidecar=Vehicle::create(car());check(bool(sidecar),"side contact fixture");
        check(sidecar->add_obstacle(90,{2.22,0.55,0},{0.10,0.55,0.35}),"sidewall obstacle");
        run(*sidecar,1);
        bool touched=false;
        for(const auto& w:sidecar->wheels())touched|=w.side_contact&&w.side_penetration>0&&w.side_load>0;
        check(touched,"side contact recorded");
        // A second vehicle step after separation must not retain side load.
        bool separated=false;
        for(int i=0;i<480&&!separated;++i){
            run(*sidecar,1,{0.8,-0.2,false});
            separated=std::none_of(sidecar->wheels().begin(),sidecar->wheels().end(),[](const auto& w){return w.side_contact;});
        }
        check(separated,"side contact clears after leaving obstacle");
        for(const auto& w:sidecar->wheels())check(w.side_penetration==0&&w.side_load==0,"cleared side telemetry");
    }
}
