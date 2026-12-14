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
    }
}
