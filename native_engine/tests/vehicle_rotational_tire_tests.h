#pragma once

// Included by vehicle_physics_test.cpp after its shared fixtures.
// Keep the original solver settings, assertions and scenario order.

static void rotational_tire_traction(){
    {
        auto d=car();
        for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto t=Vehicle::create(d);check(bool(t),"rotational tire layout");
        Ground ice;ice.base=Surface::ice;
        run(*t,360,{},ice);
        bool slipped=false,unequal_load=false;
        for(int i=0;i<240;++i){
            const auto prior=t->wheels();
            auto report=run(*t,1,{1,0,false},ice);
            double request=0;
            for(std::size_t k=0;k<t->wheels().size();++k){
                const auto& w=t->wheels()[k];
                check(std::isfinite(w.angular_speed)&&std::abs(w.angular_speed)<=300&&std::isfinite(w.slip_ratio)&&std::abs(w.slip_ratio)<=2,"bounded rotational state");
                request+=w.drive_request;
                if(w.contact&&w.driven&&w.slip_speed>0.01)slipped=true;
                if(w.contact){
                    const double mu=surface_profile(w.surface).grip*0.6*w.grip*(w.offroad?surface_profile(w.surface).offroad:1);
                    check(std::hypot(w.longitudinal,w.lateral)<=mu*w.load+1e-8,"rotational friction circle");
                    if(w.load>0&&std::abs(w.angular_speed)>0.01&&std::abs(w.load-w.mass_share*9.81)>1)unequal_load=true;
                    const double spun=tire_free_spin(prior[k].angular_speed,w.drive_request,w.radius,w.inertia,0,dt);
                    const double rolled=tire_loaded_rolling_loss(spun,w.radius,w.inertia,w.load,0.04+surface_profile(w.surface).drag,dt);
                    const double expected=tire_reaction(rolled,w.longitudinal,w.radius,w.inertia,dt);
                    check(std::abs(expected-w.angular_speed)<1e-8,"production rolling loss follows actual load");
                }else{
                    const double spun=tire_free_spin(prior[k].angular_speed,w.drive_request,w.radius,w.inertia,0,dt);
                    check(std::abs(spun-w.angular_speed)<1e-8,"airborne spin has no rolling loss");
                }
            }
            check(request<=report.motor_force+1e-8,"rotational mode preserves motor budget");
        }
        check(slipped&&t->body().pose().center.z>0.1,"rotational traction and slip");
        check(unequal_load,"rolling loss fixture exercises non-nominal normal loads");
        for(int tick=0;tick<120;++tick){
            const auto prior=t->wheels();
            run(*t,1,{0,0,true},ice);
            const auto& now=t->wheels();
            check(prior.size()==now.size(),"braking fixture wheel count");
            for(std::size_t k=0;k<now.size();++k){
                const auto& w=now[k];
                check(w.drive_request==0,"rotational brake cancels motor");
                if(!w.contact||w.load<=0)continue;
                double budget=w.mass_share*9.81*w.radius*w.brake*dt;
                double expected=tire_apply_brake(prior[k].angular_speed,w.inertia,budget);
                expected=tire_loaded_rolling_loss(expected,w.radius,w.inertia,w.load,0.04+surface_profile(w.surface).drag,dt);
                expected=tire_reaction(expected,w.longitudinal,w.radius,w.inertia,dt);
                expected=tire_apply_brake(expected,w.inertia,budget);
                check(std::abs(expected-w.angular_speed)<1e-8,"production tire spends remaining brake impulse after traction");
            }
        }
    }
}

static void airborne_tire_spin(){
    {
        auto d=car();for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto airborne=Vehicle::create(d,{0,10,0});check(bool(airborne),"airborne tire fixture");
        auto report=run(*airborne,5,{1,0,false});
        check(report.grounded==0,"airborne no ground contacts");
        double requested=0;
        for(const auto& w:airborne->wheels()){
            check(!w.contact&&w.support_body==0&&w.load==0&&w.longitudinal==0&&w.slip_speed==0,"airborne contact telemetry cleared");
            if(w.driven)check(w.angular_speed>0&&w.drive_request>0,"airborne driven wheel spins");
            else check(w.angular_speed==0&&w.drive_request==0,"passive airborne wheel not driven");
            requested+=w.drive_request;
        }
        check(std::abs(requested-report.motor_force)<1e-8,"airborne motor request accounted");
    }
}

static void dynamic_tire_deck(){
    {
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto fixed=Vehicle::create(design),moving=Vehicle::create(design);
        check(fixed&&moving,"dynamic tire support vehicles");
        const Vec3 center{2,0.45,0},half{0.35,0.20,0.45};
        check(fixed->add_obstacle(90,center,half)&&moving->add_prop({90,PropKind::platform,center,half,5,{}}),"matched fixed and light decks");
        run(*fixed,1,{1,0,false});run(*moving,1,{1,0,false});
        const auto wheel=[](const Vehicle& v)->const WheelState&{
            return *std::find_if(v.wheels().begin(),v.wheels().end(),[](const auto& w){return w.mount.x==2&&w.mount.z==0;});
        };
        const auto& a=wheel(*fixed);const auto& b=wheel(*moving);
        check(a.contact&&b.contact&&a.support_body==0&&b.support_body==90&&std::abs(a.suspension_length-b.suspension_length)<1e-8&&b.load>0&&b.load<a.load&&a.slip_speed>0&&b.slip_speed>0,"matched tread geometry with dynamic normal feedback");
        check(b.longitudinal>0&&b.longitudinal<a.longitudinal,"light dynamic deck reduces actual tire force");
        check(moving->world().body(90)->velocity().z<0,"opposite reaction on dynamic deck");
    }
}
