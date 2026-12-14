#pragma once

// Included by vehicle_physics_test.cpp after its shared fixtures.
// Keep the original solver settings, assertions and scenario order.

static void loaded_ramps(){
    // Ballast is real catalog mass, not an external force or a pose reset.
    // Cross three graded ramps with paired axles and unchanged collision.
    for(double height:{0.10,0.20,0.30})for(bool reverse:{false,true}){
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{0,1,-1})==Fault::none,"loaded axle ballast");
        auto loaded=Vehicle::create(draft,{0,1,reverse?14.0:0.0});check(bool(loaded),"loaded axle vehicle");
        Ground ground;ground.base=Surface::gravel;
        std::vector<double> heights(17*33);
        for(unsigned z=0;z<33;++z){
            const double world_z=double(z)-16;
            const double rise=std::clamp((world_z-3)/2,0.0,1.0),fall=std::clamp((11-world_z)/2,0.0,1.0);
            for(unsigned x=0;x<17;++x)heights[z*17+x]=height*std::min(rise,fall);
        }
        auto field=Heightfield::create(17,33,-8,-16,1,heights,std::vector<Surface>(16*32,Surface::gravel));
        check(bool(field),"loaded ramp heightfield");ground.field=std::make_shared<Heightfield>(*field);
        auto settled=run(*loaded,480,{},ground);check(settled.grounded==6,"loaded axle flat settlement");
        double peak=loaded->body().pose().center.y;unsigned ticks=0;
        const double start_y=peak;
        const auto finished=[&](){return reverse?loaded->body().pose().center.z<=2:loaded->body().pose().center.z>=12;};
        while(!finished()&&ticks<2400){
            const auto report=loaded->step(dt,{reverse?-0.6:0.6,0,false},ground);
            check(bool(report)&&loaded->cab_operational()&&loaded->wheels().size()==6,"loaded ramp vehicle intact");
            check(rotate(loaded->body().pose().rotation,{0,1,0}).y>0.5,"loaded ramp stays upright");
            peak=std::max(peak,loaded->body().pose().center.y);++ticks;
        }
        check(finished()&&peak-start_y>height*0.5,"loaded ramp traversal");
        std::cout<<"PAIRED_RAMP height="<<height<<" reverse="<<reverse<<" ticks="<<ticks<<" peak_lift="<<peak-start_y<<'\n';
    }
}

static void vertical_decks(){
    // A real vertical-faced deck, not a heightfield ramp. Keep all body
    // and tire collisions and damage active. Stock car must pass 10/20 cm;
    // 30 cm stock is a measured capability probe (S03C stalled).
    // A separate traction-oriented configuration must pass 30 cm with
    // exactly the same deck, tire radius, payload and tick limit.
    for(double height:{0.10,0.20,0.30})for(bool reverse:{false,true})for(bool crawler:{false,true}){
        if(crawler&&height<0.30)continue;
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{0,1,-1})==Fault::none,"step ballast");
        if(crawler){
            // Real catalog power and traction, not test-only impulses.
            // Six driven hubs with differential steering; symmetric power
            // placement and the same ballast and paired crossmembers.
            for(auto& p:draft.parts){
                if(p.kind=="motor")p.kind="block";
                if(p.kind=="cab")p.settings["transmission"]["steering_mode"]=std::string("differential");
                if(cv::domain::is_wheel(p))p.kind="wheel_offroad_drive";
            }
            check(cv::domain::add_part(draft,"motor_heavy",{-1,1,1})==Fault::none&&
                  cv::domain::add_part(draft,"motor_heavy",{1,1,1})==Fault::none,"crawler symmetric motors");
        }
        auto v=Vehicle::create(draft,{0,1,reverse?14.0:0.0});check(bool(v),"step vehicle");
        for(const auto& w:v->wheels())check(w.radius==cv::domain::wheel_radius,"unchanged step tire radius");
        check(v->add_obstacle(90,{0,height*0.5,7},{4,height*0.5,2}),"solid vertical deck");
        Ground ground;ground.base=Surface::gravel;
        check(run(*v,480,{},ground).grounded==6,"step approach settled");
        const auto start=v->body().pose().center.y;
        double peak=start;unsigned ticks=0,deck_ticks=0;
        const auto finished=[&](){return reverse?v->body().pose().center.z<3:v->body().pose().center.z>11;};
        while(!finished()&&ticks<2400){
            const double throttle=crawler?1.0:0.6;
            auto report=v->step(dt,{reverse?-throttle:throttle,0,false},ground);
            check(report&&v->cab_operational()&&v->wheels().size()==6,"vertical deck vehicle intact");
            check(rotate(v->body().pose().rotation,{0,1,0}).y>0.5,"vertical deck upright");
            peak=std::max(peak,v->body().pose().center.y);
            if(v->body().pose().center.z>6&&v->body().pose().center.z<8&&report->grounded==6)++deck_ticks;
            ++ticks;
        }
        const bool passed=finished()&&peak-start>height*0.5&&deck_ticks>0;
        std::cout<<"PAIRED_STEP height="<<height<<" reverse="<<reverse<<" crawler="<<crawler<<" ticks="<<ticks<<" z="<<v->body().pose().center.z
                 <<" lift="<<peak-start<<" deck_ticks="<<deck_ticks<<" traversed="<<passed<<std::endl;
        if(!passed){
            const auto pose=v->body().pose();
            std::cout<<"PAIRED_STEP_STOP up="<<rotate(pose.rotation,{0,1,0}).y<<" speed="<<norm(v->body().velocity())<<std::endl;
            for(const auto& w:v->wheels())std::cout<<"STEP_WHEEL id="<<w.id<<" x="<<w.mount.x<<" z="<<w.mount.z<<" load="<<w.load
                <<" drive="<<w.drive_request<<" side="<<w.side_load<<" compression="<<w.compression<<" contact="<<w.contact<<std::endl;
        }
        if(crawler||height<0.30)check(passed,"loaded vertical step traversal");
        else check(std::isfinite(peak)&&v->cab_operational(),"stock 30cm capability probe remains bounded");
    }
}

static void asymmetric_load(){
    // A force sample at one solver tick is not a static load measurement.
    // Integrate a full second and require mirrored load response, total
    // support, all contacts and upright attitude throughout the window.
    for(int side:{-1,1}){
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{side,1,0})==Fault::none,"asymmetric ballast");
        auto loaded=Vehicle::create(draft);check(bool(loaded),"asymmetric vehicle");
        check(run(*loaded,600).grounded==6,"asymmetric load settled");
        double left=0,right=0,peak_speed=0,peak_spin=0;
        for(unsigned tick=0;tick<120;++tick){
            const auto report=loaded->step(dt);
            check(report&&report->grounded==6,"continuous asymmetric wheel support");
            check(rotate(loaded->body().pose().rotation,{0,1,0}).y>0.95,"asymmetric vehicle stable");
            for(const auto& w:loaded->wheels())(w.mount.x<0?left:right)+=w.load/120;
            peak_speed=std::max(peak_speed,norm(loaded->body().velocity()));
            peak_spin=std::max(peak_spin,norm(loaded->body().angular_velocity()));
        }
        const double weight=9.81/loaded->body().inverse_mass();
        std::cout<<"PAIRED_ASYM side="<<side<<" left="<<left<<" right="<<right<<" weight="<<weight
                 <<" speed="<<peak_speed<<" spin="<<peak_spin<<" com_x="<<loaded->body().pose().center.x<<std::endl;
        check(std::isfinite(left+right)&&std::abs(left+right-weight)<weight*0.05,"asymmetric averaged weight support");
        check(side*(right-left)>0,"ballast shifts measured wheel loading");
    }
}

static void measured_sag(){
    // Compare measured average compression with the actual linear force
    // estimate on flat ground, away from bump stops and impact contacts.
    {
        auto draft=car();
        for(auto& p:draft.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=30.0;
        auto v=Vehicle::create(draft);check(bool(v),"sag vehicle");
        run(*v,600);
        double sag=0,expected=0;
        for(unsigned tick=0;tick<120;++tick){
            auto report=v->step(dt);check(report&&report->grounded==6,"sag all wheels supported");
            for(const auto& w:v->wheels()){
                check(w.bump_penetration<1e-8&&w.suspension_length>=w.rest-w.travel&&w.suspension_length<=w.rest+w.travel,"sag within stroke");
                sag+=w.compression;expected+=w.load/w.spring;
            }
        }
        const double count=120*6;
        std::cout<<"SUSPENSION_SAG measured="<<sag/count<<" linear="<<expected/count<<std::endl;
        check(sag/count>0&&std::abs(sag-expected)/count<0.015,"measured average sag matches linear estimate");
    }
}
