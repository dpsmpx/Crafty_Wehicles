#pragma once

// Included by vehicle_physics_test.cpp after its shared fixtures.
// Keep the original solver settings, assertions and scenario order.

static void ride_height(){
    {
        auto stock=car(),raised=stock;
        for(auto& p:raised.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=30.0;
        auto a=Vehicle::create(stock),b=Vehicle::create(raised);
        check(a&&b,"ride height fixtures");
        for(std::size_t i=0;i<a->wheels().size();++i){
            const auto& base=a->wheels()[i];const auto& high=b->wheels()[i];
            check(base.radius==high.radius&&base.travel==high.travel&&base.spring==high.spring&&base.damping==high.damping,"height independent of tire size and suspension tuning");
            check(std::abs(high.rest-base.rest-0.30)<1e-9&&high.attached&&std::abs(norm(high.mount-high.attachment)-0.5)<1e-9,"physical mount and hub offset");
            check(std::abs(high.center.y-b->body().world_point(high.mount).y+high.rest)<1e-9,"initial hub pose");
        }
        auto ar=run(*a,480),br=run(*b,480);
        check(ar.grounded==6&&br.grounded==6,"raised and stock settled");
        const auto lift=b->body().world_point({0,0,0}).y-a->body().world_point({0,0,0}).y;
        check(lift>0.25&&lift<0.35,"measured clearance gain on flat ground");
    }
}

static void suspension_mounts(){
    {
        auto design_with_mounts=car();
        for(auto& part:design_with_mounts.parts)if(part.kind=="block"&&std::abs(part.anchor.x)==1)part.kind=part.anchor.z==1?"axle_mount":"suspension_mount";
        auto mounted=Vehicle::create(design_with_mounts);check(bool(mounted),"standalone mounts connected");
        for(const auto& wheel:mounted->wheels()){
            const double expected=wheel.mount.z==1?0.45:0.60;
            check(wheel.attached&&std::abs(wheel.rest-expected)<1e-9&&wheel.radius==cv::domain::wheel_radius,"mount type contributes actual hub drop");
        }
        auto rotated=design_with_mounts;
        for(auto& part:rotated.parts)if(part.kind=="axle_mount"||part.kind=="suspension_mount")part.yaw=1;
        check(!Vehicle::create(rotated),"reject unsupported mount orientation");
    }
}

static void paired_axle_mount(){
    {
        auto design_with_axle=car();
        std::erase_if(design_with_axle.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:design_with_axle.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        auto axle_vehicle=Vehicle::create(design_with_axle);
        check(bool(axle_vehicle)&&axle_vehicle->wheels().size()==6,"paired crossmembers physically admitted");
        for(const auto& wheel:axle_vehicle->wheels()){
            check(wheel.attached&&std::abs(wheel.rest-0.45)<1e-9,"paired crossmember physical drop");
            check(wheel.radius==cv::domain::wheel_radius,"paired axle retains tire radius");
        }
        auto settled=run(*axle_vehicle,480);
        check(settled.grounded==6&&norm(axle_vehicle->body().velocity())<0.2,"paired axle heights settle");
        auto rotated=design_with_axle;
        for(auto& p:rotated.parts)if(p.kind=="paired_axle"&&p.anchor.z==0)p.yaw=1;
        check(!Vehicle::create(rotated),"reject rotated crossmember with original wheels");
    }
}

static void fractured_mount(){
    // Destroy the shared support: one wheel has a real alternate face,
    // the other has none. Neither may keep the destroyed crossmember drop.
    {
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.z==-1&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.z==-1&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"block",{2,0,-2})==Fault::none&&
              cv::domain::add_part(draft,"block",{1,0,-2})==Fault::none,"alternate wheel support");
        cv::domain::Index ix;check(cv::domain::index(draft,ix)==Fault::none,"fracture fixture index");
        const auto axle=ix.occupancy.at({0,0,-1}),left=ix.occupancy.at({-2,0,-1}),right=ix.occupancy.at({2,0,-1});
        auto fractured=Vehicle::create(draft);check(bool(fractured),"paired fracture vehicle");
        check(fractured->hit_part(axle,10000),"destroy paired crossmember");
        check(fractured->damage().destroyed().contains(axle)&&fractured->wheels().size()==5,"unsupported wheel becomes debris");
        check(std::none_of(fractured->wheels().begin(),fractured->wheels().end(),[&](const auto& w){return w.id==left;}),"no phantom left suspension");
        auto remaining=std::find_if(fractured->wheels().begin(),fractured->wheels().end(),[&](const auto& w){return w.id==right;});
        check(remaining!=fractured->wheels().end()&&remaining->attached&&std::abs(remaining->rest-0.30)<1e-9,"fallback support removes destroyed mount drop");
        check(norm(remaining->attachment-remaining->mount-Vec3{0,0,-0.5})<1e-9,"fallback uses surviving face");
        check(fractured->part_owner(left)!=fractured->part_owner(right),"debris independent of surviving wheel");
        check(fractured->design()==draft,"fracture preserves source blueprint");
        run(*fractured,120);
    }
}
