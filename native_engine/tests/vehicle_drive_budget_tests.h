#pragma once

// Included by vehicle_physics_test.cpp after its shared fixtures.
// Keep the original solver settings, assertions and scenario order.

static void drive_force_budget(){
    // Same motor, three different driven-wheel counts. More tire contacts
    // improve traction, but must not multiply the engine force budget.
    for(unsigned count:{2u,4u,6u}){
        auto d=car();unsigned driven=0;
        for(auto& p:d.parts)if(cv::domain::is_wheel(p))p.kind=driven++<count?"wheel_drive":"wheel_free";
        auto t=Vehicle::create(d);check(bool(t),"variable drive layout");
        run(*t,360);
        auto report=run(*t,1,{0.8,0,false});
        check(report.grounded==6&&report.motor_force>0,"settled drive budget fixture");
        double requested=0;unsigned active=0;
        for(const auto& w:t->wheels()){
            requested+=w.drive_request;
            if(w.driven){++active;check(std::abs(w.drive_request-report.motor_force*0.8/count)<1e-8,"equal intact driven-wheel share");}
            else check(w.drive_request==0,"free wheel has no motor force");
        }
        check(active==count&&std::abs(requested-report.motor_force*0.8)<1e-8,"engine force conserved across driven-wheel counts");
        report=run(*t,1,{-0.5,0,false});requested=0;
        for(const auto& w:t->wheels())requested+=w.drive_request;
        check(std::abs(requested+report.motor_force*0.5)<1e-8,"reverse force budget");
        run(*t,1,{1,0,true});
        for(const auto& w:t->wheels())check(w.drive_request==0,"braking cancels drive request");
    }
}

static void individual_drive_share(){
    {
        auto d=car();unsigned disabled=0;
        for(auto& p:d.parts)if(p.kind=="wheel_drive"&&disabled++==0)p.settings["wheel_config"]={{"drive",0.0}};
        auto t=Vehicle::create(d);check(bool(t),"individual drive setting");
        run(*t,360);
        const auto report=run(*t,1,{1,0,false});
        double requested=0;unsigned zero=0;
        for(const auto& w:t->wheels())if(w.driven){requested+=w.drive_request;if(w.drive==0&&w.drive_request==0)++zero;}
        check(zero==1&&std::abs(requested-report.motor_force*0.75)<1e-8,"disabled wheel share is not redistributed");
    }
}

static void differential_drive(){
    // Differential mode is opt-in. Test steering sign, centreline and
    // preservation of the force budget, including reverse and braking.
    check(Transmission::differential_share(-2,-2,2,1)==1&&Transmission::differential_share(2,-2,2,1)==0,"right turn inner side");
    check(Transmission::differential_share(-2,-2,2,-1)==0&&Transmission::differential_share(2,-2,2,-1)==1,"left turn inner side");
    check(Transmission::differential_share(0,-2,2,1)==1&&Transmission::differential_share(0,0,0,1)==1,"centreline and narrow drive");
    {
        auto d=car();
        for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"steering_mode",std::string("differential")}};
        auto t=Vehicle::create(d);check(bool(t),"differential layout");
        run(*t,360);
        run(*t,30,{0,1,true});
        const auto report=run(*t,1,{0.8,1,false});
        double left=0,right=0;
        for(const auto& w:t->wheels()){
            check(w.angle==0,"differential does not steer axles");
            check(w.friction_utilization>=0&&w.friction_utilization<=1,"bounded friction utilization");
            if(w.mount.x<0)left+=w.drive_request;else right+=w.drive_request;
        }
        check(left>0&&std::abs(right)<1e-8&&left+right<=report.motor_force*0.8+1e-8,"inner drive cut without force multiplication");
        run(*t,1,{-0.5,1,false});
        for(const auto& w:t->wheels())check(w.drive_request<=0,"differential reverse");
        run(*t,1,{1,1,true});
        for(const auto& w:t->wheels())check(w.drive_request==0,"differential brake");
        run(*t,1,{0,1,false});
        for(const auto& w:t->wheels())check(w.drive_request==0,"legacy differential requires throttle");
    }
}

static void tracked_drive(){
    const auto build=[](Blueprint d,bool rotational,bool manual=false){
        for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={
            {"steering_mode",std::string("tracked")},{"tire_model",std::string(rotational?"rotational":"force")},
            {"mode",std::string(manual?"manual":"direct")}};
        auto v=Vehicle::create(d);
        check(v&&v->tracked(),"tracked cab setting");
        run(*v,240);
        return v;
    };
    for(bool rotational:{false,true})for(double turn:{-1.0,1.0}){
        auto v=build(car(),rotational);
        const auto start=v->body().pose().center;
        const auto r=run(*v,120,{0,turn,false});
        double total=0,left=0,right=0;
        for(const auto& w:v->wheels()){
            check(w.angle==0&&w.friction_utilization<=1,"fixed hubs and bounded traction");
            total+=std::abs(w.drive_request);
            (w.mount.x<0?left:right)+=w.drive_request;
            for(const auto& other:v->wheels())if(other.mount.x==w.mount.x)
                check(std::abs(w.angular_speed*w.radius-other.angular_speed*other.radius)<1e-8,"passive rollers follow the belt");
        }
        check(left*turn>0&&right*turn<0&&std::abs(left+right)<1e-8&&total<=r.motor_force+1e-8,"pivot uses one motor budget");
        const auto delta=v->body().pose().center-start;
        check(v->body().angular_velocity().y*turn>0.1&&std::hypot(delta.x,delta.z)<0.3,"pivot without throttle");
        run(*v,120,{0,turn,true});
        for(const auto& w:v->wheels())check(w.drive_request==0,"braking cancels pivot");
        check(std::abs(v->body().angular_velocity().y)<0.1,"brake stops spin");
    }
    auto manual=build(car(),true,true);
    check(manual->shift(-1),"tracked neutral");
    run(*manual,60,{0,1,false});
    for(const auto& w:manual->wheels())check(w.drive_request==0,"no neutral pivot");
    for(bool battery:{true,false}){
        auto v=build(car(true,battery),true);
        const auto r=run(*v,60,{0,1,false});
        check(r.requested_energy>0&&(r.delivered_energy>0)==battery,"opposing motors consume energy");
        if(!battery)for(const auto& w:v->wheels())check(w.drive_request==0,"no unpowered pivot");
    }
    const TrackInput reverse{-1,1};
    check(reverse.peak()==-1&&reverse.share(-2,-2,2)==0&&reverse.share(2,-2,2)==1,"reverse retains turn direction");
    check(TrackInput{0,1}.share(2,2,2)==0,"single drive line cannot pivot");
    WheelState a,b;
    a.radius=0.5;b.radius=0.25;a.angular_speed=6;b.angular_speed=-1;
    WheelState* row[]={&a,&b};
    couple_track_row(row,dt);
    check(std::abs(a.angular_speed*2+b.angular_speed*4-8)<1e-8&&
          a.angular_speed*a.angular_speed+b.angular_speed*b.angular_speed<=37,"belt conserves momentum without gaining energy");
}
