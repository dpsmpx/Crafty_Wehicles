#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void contract_river_valley(std::optional<cv::editor::Workbench>& wb){
    for(const std::string_view key:{"river_valley","river_valley_freight"}){
        const bool freight=key=="river_valley_freight";
        auto valley=cv::engineering::contract(key);
        check(valley&&valid(*valley)&&valley->terrain.nx==65&&valley->terrain.nz==65&&valley->terrain.spacing==4,"river valley geometry");
        auto river_ground=ground(*valley);check(bool(river_ground),"river valley ground");
        const auto ford=river_ground->water_at({0,0,0}),channel=river_ground->water_at({64,0,0});
        check(ford&&std::abs(ford->depth-0.25)<1e-8&&channel&&std::abs(channel->depth-3)<1e-8,"ford and deep channel");
        check(!river_ground->water_at(valley->spawn)&&river_ground->sample({0,0,-36}).normal.y>0.98,"dry staging and approach");
        check(river_ground->sample({0,0,0}).surface==Surface::gravel&&river_ground->sample({64,0,0}).surface==Surface::sand&&
            river_ground->sample({64,0,20}).surface==Surface::mud,"distinct physical surfaces");
        check(valley->plants.size()>40&&valley->plants.size()<=cv::physics::max_plants,"bounded valley vegetation");
        for(const auto& plant:valley->plants){
            const auto pos=cv::physics::plant_position(*river_ground,plant);
            check(std::abs(pos.x)>=20&&std::abs(pos.z)>=24&&cv::physics::plant_visible_on_ground(*river_ground,pos),"vegetation off freight route and water");
        }
        auto json=encode(*valley);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::contract(key))==json,"deterministic valley map exchange");
        auto rover=cv::engineering::preset(freight?"tow":"offroad");
        check(rover&&instantiate(*valley,*rover),"river valley admission");
        auto session=cv::play::Session::from_map(*valley,*rover);
        check(session&&session->sandbox_enabled()==!freight&&session->advance(std::chrono::nanoseconds(8333334),{}),"river valley first tick and mode");
        if(freight){
            check(valley->goals.size()==5&&valley->goals.front().condition==CargoCondition::attached&&
                valley->goals.back().condition==CargoCondition::released,"valley freight sequence");
            check(valley->spawn.x==valley->goals.front().center.x&&valley->spawn.z==valley->goals.front().center.z+5,"valley loading bay");
            check(session->winch_command("winch_attach")=="Cargo attached"&&session->vehicle().cargo_attached(valley->goals.front().body),"valley reachable pickup at spawn");
        }
        else check(valley->goals.empty()&&valley->time_limit==0,"valley free exploration");
        check(cv::engineering::career_map_id(*valley).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","river valley menu and identity");
        auto bytes=cv::replay::encode_ground(*river_ground);check(bool(bytes),"valley replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->water==valley->water&&decoded->vegetation&&decoded->vegetation->plants()==valley->plants,"valley replay water and vegetation parity");
    }
}

static void contract_alpine(std::optional<cv::editor::Workbench>& wb){
    for(const std::string_view key:{"alpine_pass","alpine_ascent"}){
        const bool ascent=key=="alpine_ascent";
        auto alpine=cv::engineering::contract(key);
        check(alpine&&valid(*alpine)&&alpine->terrain.nx==65&&alpine->terrain.nz==65&&alpine->terrain.spacing==4,"alpine geometry");
        auto alpine_ground=ground(*alpine);check(bool(alpine_ground),"alpine ground");
        const auto extremes=std::minmax_element(alpine->terrain.heights.begin(),alpine->terrain.heights.end());
        check(*extremes.second-*extremes.first>30&&alpine_ground->sample({0,0,104}).height-alpine_ground->sample(alpine->spawn).height>=15.9,"alpine relief and ascent");
        check(alpine_ground->sample({100,0,80}).surface==Surface::ice&&alpine_ground->sample({0,0,-104}).surface==Surface::gravel,"alpine traction contrast");
        check(alpine->objects.size()==8&&alpine->water.empty()&&!alpine->plants.empty(),"alpine environment budget");
        Vec3 prior{0,0,-104};
        for(int z=-100;z<=104;z+=4){
            const Vec3 point{cv::engineering::alpine_lane_x(double(z)),0,double(z)};
            check(alpine_ground->sample(point).surface==Surface::gravel&&
                cv::play::nav_terrain_clear(*alpine_ground,prior,point),"continuous navigable alpine lane");
            for(int offset:{-4,4}){
                const auto edge=point+Vec3{double(offset),0,0};
                check(alpine_ground->sample(edge).normal.y>=cv::play::nav_min_normal_y,"alpine lane shoulder");
            }
            prior=point;
        }
        for(const auto& plant:alpine->plants){
            const auto pos=cv::physics::plant_position(*alpine_ground,plant);
            check(pos.z<=48&&std::abs(pos.x-cv::engineering::alpine_lane_x(pos.z))>=22&&
                cv::physics::plant_visible_on_ground(*alpine_ground,pos),"alpine treeline clearance");
        }
        auto json=encode(*alpine);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::contract(key))==json,"canonical deterministic alpine map");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*alpine,*rover),"alpine vehicle admission");
        auto session=cv::play::Session::from_map(*alpine,*rover);
        check(session&&session->sandbox_enabled()==!ascent&&session->advance(std::chrono::nanoseconds(8333334),{}),"alpine mode and first tick");
        if(ascent){
            check(alpine->goals.size()==7&&alpine->goals.back().max_speed==2&&alpine->goals.back().dwell==1&&alpine->rules.enabled(),"ascent controlled finish and medals");
            for(const auto& goal:alpine->goals)check(goal.body==0&&std::abs(goal.center.y-alpine_ground->sample(goal.center).height-1)<0.001,"ascent terrain-following checkpoints");
        }else check(alpine->goals.empty()&&alpine->time_limit==0,"alpine exploration");
        check(cv::engineering::career_map_id(*alpine).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","alpine menu and identity");
        auto bytes=cv::replay::encode_ground(*alpine_ground);check(bool(bytes),"alpine replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->materials()==alpine->terrain.materials&&
            decoded->vegetation&&decoded->vegetation->plants()==alpine->plants,"alpine replay parity");
    }
}

static void contract_desert(std::optional<cv::editor::Workbench>& wb){
    for(const std::string_view key:{"desert_basin","desert_circuit"}){
        const bool race=key=="desert_circuit";
        auto desert=race?cv::engineering::race_trial(key):cv::engineering::contract(key);
        check(desert&&valid(*desert)&&desert->terrain.nx==65&&desert->terrain.nz==65&&desert->terrain.spacing==6,"desert 384m geometry");
        auto dg=ground(*desert);check(bool(dg),"desert ground");
        const auto extremes=std::minmax_element(desert->terrain.heights.begin(),desert->terrain.heights.end());
        check(*extremes.second-*extremes.first>10&&desert->objects.size()==9&&desert->water.empty(),"desert relief and fixed rocks");
        check(dg->sample({0,0,0}).surface==Surface::sand&&dg->sample(desert->spawn).surface==Surface::gravel,"sand and course traction");
        double length=0;
        const auto& route=cv::engineering::desert_course;
        for(std::size_t i=1;i<route.size();++i){
            const auto delta=route[i]-route[i-1];const double segment=norm(delta);length+=segment;
            const auto steps=static_cast<unsigned>(std::ceil(segment/6));
            Vec3 previous=route[i-1];
            for(unsigned j=1;j<=steps;++j){
                const auto point=route[i-1]+delta*(double(j)/steps);
                check(dg->sample(point).surface==Surface::gravel&&cv::play::nav_terrain_clear(*dg,previous,point),"continuous desert course");
                for(const auto& rock:desert->objects)
                    check(std::hypot(point.x-rock.prop.center.x,point.z-rock.prop.center.z)>12,"clear course rocks");
                previous=point;
            }
        }
        check(length>900&&norm(route.front()-route.back())<1e-8,"closed long desert course");
        if(race){
            check(desert->goals.size()==12&&desert->time_limit==480&&desert->rules.enabled(),"desert race rules");
            for(std::size_t i=0;i<desert->goals.size();++i){
                const auto& goal=desert->goals[i];
                check(goal.body==0&&goal.center.x==route[i+1].x&&goal.center.z==route[i+1].z&&
                    std::abs(goal.center.y-dg->sample(goal.center).height-1)<0.001,"desert ordered checkpoints");
            }
        }else check(desert->goals.empty()&&desert->time_limit==0,"desert exploration rules");
        auto json=encode(*desert);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"canonical deterministic desert");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*desert,*rover),"desert vehicle admission");
        auto session=cv::play::Session::from_map(*desert,*rover);
        check(session&&session->sandbox_enabled()==!race&&session->advance(std::chrono::nanoseconds(8333334),{}),"desert first tick and mode");
        check(cv::engineering::career_map_id(*desert).starts_with((race?"race_":"")+std::string(key)+"_")&&
            wb->command(race?"map_race_trial":"map_contract",key)==(race?"Time trial selected; choose PLAY":"Official contract selected; choose PLAY"),"desert selection and career identity");
        auto bytes=cv::replay::encode_ground(*dg);check(bool(bytes),"desert replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->spacing()==6&&decoded->field->materials()==desert->terrain.materials,"desert replay scale and surface parity");
    }
}

static void contract_quarry(std::optional<cv::editor::Workbench>& wb){
    for(const std::string_view key:{"quarry_terraces","quarry_haul"}){
        const bool haul=key=="quarry_haul";
        auto quarry=cv::engineering::contract(key);
        check(quarry&&valid(*quarry)&&quarry->terrain.nx==65&&quarry->terrain.nz==65&&quarry->terrain.spacing==4,"quarry terrain budget");
        auto qg=ground(*quarry);check(bool(qg),"quarry ground");
        check(std::abs(qg->sample({-48,0,96}).height-qg->sample(quarry->spawn).height-12)<0.001,"quarry terrace elevation");
        const auto west=qg->sample({-48,0,2}),east=qg->sample({48,0,2});
        check(west.normal.y>east.normal.y&&west.normal.y>0.97,"distinct gentle and steep approaches");
        check(qg->sample({-48,0,-84}).surface==Surface::asphalt&&west.surface==Surface::gravel&&qg->sample({72,0,-40}).surface==Surface::mud,"quarry physical materials");
        for(int z=-100;z<=100;z+=4){
            const Vec3 point{-48,0,double(z)},previous{-48,0,double(z-4)};
            check(cv::play::nav_terrain_clear(*qg,previous,point),"continuous west haul road");
            for(const auto& object:quarry->objects)if(object.fixed)
                check(std::hypot(point.x-object.prop.center.x,point.z-object.prop.center.z)>12,"haul road obstacle clearance");
        }
        check(quarry->water.empty()&&quarry->plants.empty(),"dry industrial quarry");
        if(haul){
            check(quarry->objects.size()==10&&quarry->goals.size()==4&&quarry->time_limit==900&&quarry->rules.enabled(),"quarry freight rules");
            check(quarry->goals[0].condition==CargoCondition::attached&&quarry->goals[1].condition==CargoCondition::attached&&
                quarry->goals[2].condition==CargoCondition::released&&quarry->goals[3].body==0,"quarry attach transport unload park");
        }else check(quarry->objects.size()==9&&quarry->goals.empty()&&quarry->time_limit==0,"quarry exploration");
        auto json=encode(*quarry);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"quarry deterministic exchange");
        auto vehicle=cv::engineering::preset(haul?"tow":"offroad");
        check(vehicle&&instantiate(*quarry,*vehicle),"quarry vehicle admission");
        auto session=cv::play::Session::from_map(*quarry,*vehicle);
        check(session&&session->sandbox_enabled()==!haul&&session->advance(std::chrono::nanoseconds(8333334),{}),"quarry first tick and mode");
        if(haul){
            check(quarry->spawn.x==quarry->goals.front().center.x&&quarry->spawn.z==quarry->goals.front().center.z+5,"quarry loading bay");
            check(session->winch_command("winch_attach")=="Cargo attached"&&session->vehicle().cargo_attached(quarry->goals.front().body),"quarry reachable pickup at spawn");
        }
        check(cv::engineering::career_map_id(*quarry).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","quarry selection and record identity");
        auto bytes=cv::replay::encode_ground(*qg);check(bool(bytes),"quarry replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->field->materials()==quarry->terrain.materials&&
            std::abs(decoded->sample({-48,0,96}).height-12)<0.001,"quarry replay terrain parity");
    }
}
