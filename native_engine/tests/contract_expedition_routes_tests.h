#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void contract_crossings(std::optional<cv::editor::Workbench>& wb){
    for(const std::string_view key:{"crossing_basin","crossing_trial"}){
        const bool trial=key=="crossing_trial";
        auto basin=cv::engineering::contract(key);
        check(basin&&valid(*basin)&&basin->terrain.nx==65&&basin->terrain.nz==65&&basin->terrain.spacing==4,"crossing terrain budget");
        auto g=ground(*basin);check(bool(g),"crossing ground");
        const auto channel=g->water_at({-40,0,0}),ford=g->water_at({40,0,0});
        check(channel&&ford&&std::abs(channel->depth-1.95)<0.001&&std::abs(ford->depth-0.2)<0.001,"deep channel and shallow ford");
        check(!g->water_at(basin->spawn)&&!g->water_at({-40,0,-8})&&!g->water_at({-40,0,8}),"dry spawn and bridge approaches");
        check(basin->bridges.size()==1&&basin->bridges.front().segments==8&&basin->bridges.front().width==6,"physical bridge layout");
        const auto& bridge=basin->bridges.front();
        check(bridge.start.x==-40&&bridge.end.x==-40&&bridge.end.z-bridge.start.z==16,"bridge spans channel");
        const double top=bridge.start.y+bridge.thickness*0.5;
        const double underside=bridge.start.y-bridge.thickness*0.5;
        // Real approach slabs, no terrain penetrating the deck underside.
        check(basin->objects.size()==14,"eight rocks, two approaches, four piers");
        auto physical=compile_world(*basin);check(bool(physical),"bridge physical structure");
        for(unsigned i=0;i<2;++i){
            const double sign=i?1.0:-1.0;
            const auto& slab=physical->obstacles().at(1150+i);
            const auto inner=ray_box(slab,{-40,2,sign*8.15},{0,-1,0},4);
            const auto outer=ray_box(slab,{-40,2,sign*15.95},{0,-1,0},4);
            check(inner&&outer&&std::abs(inner->point.y-top)<0.02&&
                outer->point.y<=0.01&&inner->normal.y>0.998,"slab grade and flush deck entry");
            for(double x:{-42.0,-40.0,-38.0}){
                check(g->sample({x,0,sign*8}).height<underside&&
                    std::abs(g->sample({x,0,sign*16}).height)<1e-8,"clear deck and road terrain");
            }
        }
        for(unsigned i=0;i<4;++i){
            const auto& pier=physical->obstacles().at(1152+i);
            check(std::abs(pier.center.y+pier.half.y-(underside-0.025))<1e-8&&
                pier.half.x>=2.8&&pier.half.z>=0.8,"real pier bearing and clearance");
        }
        check(physical->body_count()==8&&physical->pins().size()==9&&physical->ropes().size()==18,
            "all movable deck sections, pins and cables retained");
        check(g->sample({40,0,0}).surface==Surface::gravel&&g->sample({0,0,0}).surface==Surface::sand,"ford and bank materials");
        if(trial)check(basin->goals.size()==7&&basin->goals[1].center.x==-40&&
            basin->goals[4].center.x==40&&basin->goals.back().dwell==1&&basin->rules.enabled(),"ordered crossing objectives");
        else check(basin->goals.empty()&&basin->time_limit==0,"crossing exploration");
        auto json=encode(*basin);Definition copy;
        check(json&&decode(*json,copy)&&encode(copy)==json&&encode(*cv::engineering::expedition_map(key))==json,"crossing deterministic exchange");
        auto rover=cv::engineering::preset("offroad");
        check(rover&&instantiate(*basin,*rover),"crossing bridge vehicle admission");
        auto session=cv::play::Session::from_map(*basin,*rover);
        check(session&&session->sandbox_enabled()==!trial&&session->advance(std::chrono::nanoseconds(8333334),{}),"crossing first tick and mode");
        check(cv::engineering::career_map_id(*basin).starts_with(std::string(key)+"_")&&
            wb->command("map_contract",key)=="Official contract selected; choose PLAY","crossing record and menu identity");
        auto bytes=cv::replay::encode_ground(*g);check(bool(bytes),"crossing replay budget");
        auto decoded=cv::replay::decode_ground(*bytes);
        check(decoded&&decoded->field&&decoded->water==g->water&&
            decoded->field->materials()==basin->terrain.materials,"crossing replay ground parity");
    }
}

static void contract_forest_routes(std::optional<cv::editor::Workbench>& wb){
    {
        const auto reference=cv::engineering::contract("forest_course");
        check(reference&&valid(*reference),"forest course reference");
        std::set<std::string> identities;
        for(const std::string_view key:{"forest_course","forest_range","forest_patrol"}){
            const bool sandbox=key=="forest_course",patrol=key=="forest_patrol";
            auto forest=cv::engineering::contract(key);
            check(forest&&valid(*forest)&&forest->terrain.nx==65&&forest->terrain.nz==65&&
                forest->terrain.spacing==4,"forest course terrain budget");
            check(forest->terrain.heights==reference->terrain.heights&&
                forest->terrain.materials==reference->terrain.materials&&forest->plants==reference->plants,
                "forest variants share environment");
            check(forest->objects.size()==14&&forest->water.empty()&&!forest->plants.empty()&&
                forest->plants.size()<=max_plants,"forest cover and vegetation budget");
            auto g=ground(*forest);check(bool(g),"forest course ground");
            for(int x:{-48,0,48})for(int z=-100;z<=100;z+=4){
                const Vec3 point{double(x),0,double(z)},previous{double(x),0,double(z-4)};
                check(g->sample(point).surface==Surface::gravel&&
                    cv::play::nav_terrain_clear(*g,previous,point),"forest drive corridors");
                for(const auto& o:forest->objects)
                    check(std::hypot(point.x-o.prop.center.x,point.z-o.prop.center.z)>8,"clear drive corridors");
            }
            check(g->sample({96,0,-48}).surface==Surface::mud,"forest off-road mud");
            for(const auto& p:forest->plants){
                const auto pos=plant_position(*g,p);
                check(std::abs(pos.x)>=64&&plant_visible_on_ground(*g,pos),"vegetation outside range");
            }
            check(forest->targets.size()==(sandbox?0u:8u)&&forest->goals.size()==(patrol?5u:0u)&&
                forest->time_limit==(sandbox?0:600),"forest mode objectives");
            unsigned points=0;
            for(const auto& target:forest->targets){
                const auto found=std::find_if(forest->objects.begin(),forest->objects.end(),
                    [&](const auto& o){return o.prop.id==target.body;});
                check(found!=forest->objects.end()&&found->fixed&&found->prop.kind==PropKind::barrel&&
                    std::abs(found->prop.center.x)==12,"actual accessible fixed target");
                check(target.health==50||target.health==75,"target health tiers");
                points+=target.points;
            }
            check(points==(sandbox?0u:1000u),"forest score budget");
            if(patrol)check(forest->goals.back().dwell==1&&forest->rules.enabled(),"patrol finish and medals");
            auto json=encode(*forest);Definition copy;
            check(json&&decode(*json,copy)&&encode(copy)==json&&
                encode(*cv::engineering::expedition_map(key))==json,"forest deterministic exchange");
            auto rover=cv::engineering::preset(sandbox?"offroad":"pulse_rover");
            check(rover&&instantiate(*forest,*rover),"forest vehicle admission");
            auto session=cv::play::Session::from_map(*forest,*rover);
            check(session&&session->sandbox_enabled()==sandbox&&session->training().has_value()==!sandbox&&
                session->combined().has_value()==patrol&&session->advance(std::chrono::nanoseconds(8333334),{}),
                "forest mode and first tick");
            const auto id=cv::engineering::career_map_id(*forest);
            check(id.starts_with(std::string(key)+"_")&&identities.insert(id).second&&
                wb->command("map_contract",key)=="Official contract selected; choose PLAY","forest menu and identity");
            auto bytes=cv::replay::encode_ground(*g);check(bool(bytes),"forest course replay budget");
            auto decoded=cv::replay::decode_ground(*bytes);
            check(decoded&&decoded->field&&decoded->field->materials()==forest->terrain.materials&&
                decoded->vegetation&&decoded->vegetation->plants()==forest->plants,"forest course replay parity");
        }
    }
}

static void contract_large_expeditions(std::optional<cv::editor::Workbench>& wb){
    // Large maps go through the same public map/editor/session paths as
    // existing contracts, rather than a second world format.
    for(const std::string_view key:{"highland_basin","ridge_expedition","dune_rally","ravine_freight","quarry_range","combined_outpost"}){
        const bool race=key=="dune_rally",is_freight=key=="ravine_freight",training=key=="quarry_range",combined=key=="combined_outpost";
        auto expedition=race?cv::engineering::race_trial(key):cv::engineering::contract(key);
        check(expedition&&valid(*expedition),"large map validates");
        const auto& terrain=expedition->terrain;
        check(terrain.nx==33&&terrain.nz==33&&terrain.spacing==8&&terrain.heights.size()==1089&&terrain.materials.size()==1024,"256m terrain budget");
        const auto extremes=std::minmax_element(terrain.heights.begin(),terrain.heights.end());
        check(*extremes.second-*extremes.first>4,"nontrivial relief");
        auto expedition_ground=ground(*expedition);check(expedition_ground.has_value(),"large terrain compiles");
        check(std::abs(expedition_ground->sample(expedition->spawn).height+1-expedition->spawn.y)<0.001,"spawn relative to ground");
        check(expedition->objects.size()<=128&&expedition->goals.size()<=64&&expedition->targets.size()<=32,"object and objective limits");
        auto expedition_json=encode(*expedition);Definition expedition_copy;
        check(expedition_json&&decode(*expedition_json,expedition_copy)&&encode(expedition_copy)==expedition_json,"large map canonical JSON exchange");
        check(encode(*cv::engineering::expedition_map(key))==expedition_json,"deterministic map recipe");
        auto rover=cv::engineering::preset(is_freight?"tow":training||combined?"pulse_rover":"offroad");
        check(rover&&instantiate(*expedition,*rover),"large map vehicle admission");
        auto expedition_session=cv::play::Session::from_map(*expedition,*rover);
        check(expedition_session&&expedition_session->advance(std::chrono::nanoseconds(8333334),{}),"large map first physics tick");
        const std::string expected_id=(race?"race_":"")+std::string(key)+"_";
        check(cv::engineering::career_map_id(*expedition).starts_with(expected_id),"stable expedition record identity");
        check(wb->command(race?"map_race_trial":"map_contract",key)==(race?"Time trial selected; choose PLAY":"Official contract selected; choose PLAY"),"select large map through workbench");
        auto terrain_bytes=cv::replay::encode_ground(*expedition_ground);check(terrain_bytes.has_value(),"large map replay terrain encoding");
        auto terrain_copy=cv::replay::decode_ground(*terrain_bytes);
        check(terrain_copy&&terrain_copy->field&&terrain_copy->field->materials()==terrain.materials,"replay surface parity");
        if(race)check(expedition->goals.size()==8&&std::count(terrain.materials.begin(),terrain.materials.end(),Surface::sand)>0,"dune route and sand");
        if(is_freight)check(expedition->goals.front().condition==CargoCondition::attached&&expedition->goals.back().condition==CargoCondition::released,"freight load and unload");
        if(training||combined)check(expedition->targets.size()==6&&expedition_session->training().has_value(),"damageable target course");
        if(combined)check(expedition_session->combined().has_value(),"combined mission");
        const bool sandbox=key=="highland_basin";
        check(expedition_session->sandbox_enabled()==sandbox,"large map sandbox mode matches recipe");
        if(sandbox){
            // from_map retains a Mission even when the map has no goals.
            const auto& empty_mission=expedition_session->mission();
            check(empty_mission&&empty_mission->total()==0&&empty_mission->completed()==0&&!empty_mission->active_goal(),"sandbox has no objectives");
            check(empty_mission->result()==Result::running&&!empty_mission->career_record(),"sandbox has no terminal career outcome");
            check(!expedition_session->training()&&!expedition_session->combined(),"sandbox has no training or combined goals");
            check(expedition_session->sandbox_command("sandbox_export")=="No temporary objects","sandbox tools accessible");
        }
    }
}
