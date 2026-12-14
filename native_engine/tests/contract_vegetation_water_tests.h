#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void contract_woodland(std::optional<cv::editor::Workbench>& wb){
    {
        auto woodland=cv::engineering::contract("woodland_trail");
        check(woodland&&valid(*woodland),"woodland map");
        auto data=encode(*woodland);Definition copy;
        check(data&&data->find("\"version\":8")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data,"physical tree canonical v8");
        auto old=*data;old.replace(old.find("\"version\":8"),11,"\"version\":7");
        check(!decode(old,copy),"legacy map cannot hide solid tree kind");
        const auto count=std::count_if(woodland->plants.begin(),woodland->plants.end(),cv::physics::solid_tree);
        check(count>0&&count<=cv::physics::max_solid_trees,"bounded physical trees");
        auto world=compile_world(*woodland);check(bool(world),"woodland authoritative world");
        std::size_t trunks=0;
        for(const auto& [id,shape]:world->obstacles())if(world->tree_obstacle(id)){
            ++trunks;check(shape.kind==ShapeKind::prism24,"cylindrical tree collision");
        }
        check(trunks==static_cast<std::size_t>(count),"all woodland trunks instantiated");
        {
            auto test_map=*woodland;
            if(test_map.goals.empty())test_map.goals.push_back({0,test_map.spawn,0.1,1,100,0});
            Editor preview_editor;check(preview_editor.replace(test_map),"tree preview fixture");
            PreviewCache preview_cache;
            const auto& base=preview_cache.get(preview_editor);
            check(base.pick_instances.size()==base.picks.size()&&base.scene.instances.size()>base.picks.size(),"explicit pick instance mapping");
            auto colored=base.scene;
            tint_picks(colored,base,[](Selection s){return s.kind==Element::goal;},{1,0.65,0.12});
            std::size_t goals=0;
            for(std::size_t i=0;i<base.picks.size();++i){
                const auto index=base.pick_instances[i];
                check(index<colored.instances.size(),"valid pick instance index");
                if(base.picks[i].first.kind==Element::goal){
                    ++goals;check(colored.instances[index].color.x==1&&base.scene.instances[index].color.x==0.2,"goal tint without modifying cache");
                }
            }
            check(goals==test_map.goals.size(),"all goal markers tinted");
            for(const auto& item:colored.instances)if(world->tree_obstacle(item.key.id))
                check(item.color.x==0.25&&item.color.y==0.14,"physical trunk never receives goal tint");
            Editor staged_preview=preview_editor;
            for(int i=0;i<20;++i){preview_cache.get(preview_editor);preview_cache.get(staged_preview);}
            check(preview_cache.builds()==1,"40 unchanged preview reads use one compilation");
            check(!staged_preview.paint({0,0,0},Surface::grass,4)&&preview_cache.get(staged_preview).picks.size()==base.picks.size()&&preview_cache.builds()==1,"refused edit retains cache");
            auto changed_preview=test_map;changed_preview.time_limit=changed_preview.time_limit==0?100:changed_preview.time_limit+1;
            check(staged_preview.replace(std::move(changed_preview)),"preview changed snapshot");
            preview_cache.get(staged_preview);check(preview_cache.builds()==2,"changed snapshot rebuilds preview");
            check(staged_preview.undo(),"preview undo");preview_cache.get(staged_preview);check(preview_cache.builds()==3,"undo refreshes preview");
            check(staged_preview.redo(),"preview redo");preview_cache.get(staged_preview);check(preview_cache.builds()==4,"redo refreshes preview");
            preview_cache.clear();preview_cache.get(preview_editor);check(preview_cache.builds()==5,"explicit preview cache reset");
        }
        auto rover=cv::engineering::preset("offroad");
        auto solo=instantiate(*woodland,*rover);
        check(solo&&solo->world().obstacles().size()==world->obstacles().size(),"solo and LAN trunk parity");
        auto scene=cv::render::capture(*solo);
        std::size_t visible=0;for(const auto& i:scene.instances)if(solo->world().tree_obstacle(i.key.id)&&i.key.kind==cv::render::Kind::obstacle){
            ++visible;check(i.color.x==0.25&&i.color.y==0.14,"always visible bark trunk");
        }
        check(visible==trunks,"scene snapshot contains all trunks");
        auto g=ground(*woodland);auto archive=cv::replay::encode_ground(*g);check(bool(archive),"woodland replay");
        auto replay=cv::replay::decode_ground(*archive);
        check(replay&&replay->vegetation&&replay->vegetation->plants()==woodland->plants,"physical tree replay records");
        check(cv::engineering::career_map_id(*woodland).starts_with("woodland_trail_")&&
            wb->command("map_contract","woodland_trail")=="Official contract selected; choose PLAY","woodland menu identity");
    }
}

static void contract_forest_budget(std::optional<cv::editor::Workbench>& wb){
    {
        auto forest=cv::engineering::contract("forest_expedition"),bare=cv::engineering::contract("highland_basin");
        check(forest&&bare&&valid(*forest)&&!forest->plants.empty()&&forest->plants.size()<=cv::physics::max_plants&&bare->plants.empty(),"forest map budget");
        check(forest->terrain.heights==bare->terrain.heights&&forest->terrain.materials==bare->terrain.materials,"forest preserves terrain");
        auto g=ground(*forest);check(g&&g->vegetation&&g->vegetation->plants()==forest->plants,"forest ground records");
        std::array<unsigned,3> kinds{};
        for(const auto& plant:forest->plants){
            ++kinds[static_cast<unsigned>(plant.kind)];
            const auto p=cv::physics::plant_position(*g,plant);
            check(cv::physics::plant_visible_on_ground(*g,p)&&std::hypot(p.x-forest->spawn.x,p.z-forest->spawn.z)>=25,"forest clear spawn and slope");
        }
        check(kinds[0]>0&&kinds[1]>0&&kinds[2]>0,"all vegetation types");
        auto data=encode(*forest);Definition copy;
        check(data&&data->find("\"version\":7")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data&&
            encode(*cv::engineering::contract("forest_expedition"))==data,"canonical deterministic forest");
        auto invalid=*forest;invalid.plants.push_back(invalid.plants.front());check(!valid(invalid),"duplicate plant coordinate rejected");
        invalid=*forest;invalid.plants.front().variant=16;check(!valid(invalid),"invalid plant variation rejected");
        auto dry=*forest;dry.plants.clear();check(encode(dry)==encode(*bare),"legacy forest-free map bytes unchanged");
        auto archive=cv::replay::encode_ground(*g);check(bool(archive),"forest replay terrain");
        auto replay=cv::replay::decode_ground(*archive);check(replay&&replay->vegetation&&replay->vegetation->plants()==forest->plants,"forest replay parity");
        auto rover=cv::engineering::preset("offroad");
        auto play=cv::play::Session::from_map(*forest,*rover),control=cv::play::Session::from_map(*bare,*rover);
        check(play&&control&&play->sandbox_enabled()&&play->vehicle().world().body_count()==control->vehicle().world().body_count(),"cosmetic vegetation has no bodies");
        check(play->advance(std::chrono::nanoseconds(8333334),{})&&control->advance(std::chrono::nanoseconds(8333334),{}),"forest physics first tick");
        check(cv::engineering::career_map_id(*forest).starts_with("forest_expedition_")&&
            wb->command("map_contract","forest_expedition")=="Official contract selected; choose PLAY","forest menu and identity");
    }
}

static void contract_water(std::optional<cv::editor::Workbench>& wb){
    {
        auto water=cv::engineering::contract("water_proving_ground");
        check(water&&valid(*water)&&water->terrain.nx==65&&water->terrain.nz==65&&water->water.size()==2,"water proving ground");
        auto g=ground(*water);check(bool(g),"water proving ground terrain");
        auto ford=g->water_at({-44,0,8}),lake=g->water_at({48,0,24});
        check(ford&&lake&&std::abs(ford->depth-0.6)<1e-9&&std::abs(lake->depth-5)<1e-9&&!g->water_at(water->spawn),"shallow ford, deep lake, dry spawn");
        auto data=encode(*water);Definition copy;
        check(data&&decode(*data,copy)&&encode(copy)==data&&encode(*cv::engineering::contract("water_proving_ground"))==data,"deterministic wet map exchange");
        check(cv::engineering::career_map_id(*water).starts_with("water_proving_ground_"),"wet map career key");
        auto rover=cv::engineering::preset("offroad");
        auto play=cv::play::Session::from_map(*water,*rover);
        check(play&&play->sandbox_enabled()&&play->advance(std::chrono::nanoseconds(8333334),{}),"water sandbox first tick");
        check(wb->command("map_contract","water_proving_ground")=="Official contract selected; choose PLAY","water map selection");
        auto archive=cv::replay::encode_ground(*g);check(bool(archive),"wet map replay terrain");
        auto replay=cv::replay::decode_ground(*archive);
        check(replay&&replay->water==g->water,"wet map replay parity");
    }
}
