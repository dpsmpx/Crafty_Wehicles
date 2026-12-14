#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void contract_refinement(){
    {
        // Preserve the published recipe and its career identity. The optional
        // refined version has its own custom fingerprint and exact old shape.
        auto original=cv::engineering::expedition_map("dune_rally");
        check(bool(original),"dense expedition source");
        auto original_json=encode(*original);auto original_id=cv::engineering::career_map_id(*original);
        auto refined=refined_terrain(original->terrain);check(refined&&refined->nx==65&&refined->nz==65&&refined->spacing==4,"256m high resolution terrain");
        auto dense=*original;dense.terrain=std::move(*refined);
        check(valid(dense)&&!can_refine_terrain(dense.terrain),"dense terrain valid and bounded");
        auto dense_json=encode(dense);Definition restored_dense;
        check(dense_json&&dense_json->size()<cv::json::max_bytes&&decode(*dense_json,restored_dense)&&encode(restored_dense)==dense_json,"dense map JSON exchange");
        check(encode(*original)==original_json&&cv::engineering::career_map_id(*original)==original_id&&cv::engineering::career_map_id(dense).starts_with("custom_"),"original career identity preserved");
        auto dense_ground=ground(dense);check(bool(dense_ground),"dense ground");
        auto chunks=cv::render::terrain_chunks(*dense_ground);
        check(chunks&&chunks->size()==16,"dense map chunk count");
        auto terrain_data=cv::replay::encode_ground(*dense_ground);
        check(terrain_data&&terrain_data->size()<cv::replay::ground_limit,"dense replay budget");
        auto replay_ground=cv::replay::decode_ground(*terrain_data);
        check(replay_ground&&replay_ground->field&&replay_ground->field->width()==65&&replay_ground->field->materials()==dense.terrain.materials,"dense replay terrain roundtrip");
        auto rover=cv::engineering::preset("offroad");
        check(bool(rover),"dense test vehicle");
        auto session=cv::play::Session::from_map(dense,*rover);
        check(session&&session->advance(std::chrono::nanoseconds(8333334),{}),"dense first physics tick");
        auto oversized=dense;oversized.terrain.nx=66;check(!valid(oversized),"map resolution cap");
    }
}

static void contract_boulder_yard(){
    {
        auto yard=cv::engineering::expedition_map("boulder_yard");
        check(yard&&valid(*yard)&&yard->objects.size()==12,"boulder yard fixture");
        auto data=encode(*yard);Definition copy;
        check(data&&data->find("\"version\":9")!=std::string::npos&&decode(*data,copy)&&encode(copy)==data,"v9 boulder map round trip");
        auto old=*data;old.replace(old.find("\"version\":9"),11,"\"version\":8");
        check(!decode(old,copy),"legacy schema rejects boulder");
        auto world=compile_world(*yard);check(world&&world->body_count()==6&&world->obstacles().size()==6,"dynamic and fixed boulder budgets");
        for(const auto& object:yard->objects)check(world->rock_object(object.prop.id),"authoritative rock marker");
        auto rover=cv::engineering::preset("offroad");
        auto solo=instantiate(*yard,*rover);check(bool(solo),"boulder solo world");
        auto scene=cv::render::capture(*solo);
        std::size_t count=0;for(const auto& i:scene.instances)if(i.visual_id==cv::render::rock_visual){
            ++count;check(i.shape.kind==ShapeKind::prism24&&cv::net::valid_visual(i),"valid rock snapshot marker");
        }
        check(count==12,"all rock visuals captured");
        auto batches=cv::render::batches(scene);
        check(std::count_if(batches.cylinders.begin(),batches.cylinders.end(),[](const auto& p){return p.material==static_cast<float>(cv::render::Material::gravel);})==12,"stone material batches");
        auto visuals=cv::net::encode_visual(scene);check(bool(visuals),"rock visual encoding");
        auto restored=scene;for(auto& i:restored.instances)i.visual_id={};
        check(cv::net::decode_visual(*visuals,restored),"rock visual roundtrip");
        check(std::count_if(restored.instances.begin(),restored.instances.end(),[](const auto& i){return i.visual_id==cv::render::rock_visual;})==12,"rock identity retained");
        check(cv::engineering::career_map_id(*yard).starts_with("boulder_yard_"),"boulder map identity");
    }
}

static void contract_rock_pass(std::optional<cv::editor::Workbench>& wb){
    {
        auto rock=cv::engineering::contract("rock_pass"),base=cv::engineering::contract("highland_basin");
        check(rock&&base&&valid(*rock)&&rock->terrain.nx==65&&rock->terrain.nz==65&&rock->terrain.spacing==4,"rock pass refined terrain");
        auto prior=refined_terrain(base->terrain);check(bool(prior),"rock pass base refinement");
        std::size_t raised=0;
        for(std::size_t i=0;i<prior->heights.size();++i){
            check(rock->terrain.heights[i]>=prior->heights[i],"rock pass only raises natural formations");
            raised+=rock->terrain.heights[i]>prior->heights[i];
        }
        check(raised>=32&&rock->objects.empty(),"natural formations replace artificial blocks");
        auto g=ground(*rock),original=ground(*base);check(g&&original,"rock pass collision terrain");
        constexpr std::array<Vec3,6> route{{{0,0,-104},{0,0,-64},{-40,0,-16},{0,0,32},{48,0,64},{0,0,104}}};
        for(std::size_t i=1;i<route.size();++i)for(unsigned step=0;step<=20;++step){
            const auto p=route[i-1]+(route[i]-route[i-1])*(double(step)/20);
            check(std::abs(g->sample(p).height-original->sample(p).height)<1e-8,"main route remains unchanged");
        }
        auto data=encode(*rock);Definition copy;
        check(data&&decode(*data,copy)&&encode(copy)==data&&encode(*cv::engineering::contract("rock_pass"))==data,"rock pass canonical round trip");
        auto replay=cv::replay::encode_ground(*g);check(bool(replay),"rock pass replay terrain");
        auto restored=cv::replay::decode_ground(*replay);check(restored&&restored->field->materials()==g->field->materials(),"rock pass replay material parity");
        check(cv::engineering::career_map_id(*rock).starts_with("rock_pass_")&&
            wb->command("map_contract","rock_pass")=="Official contract selected; choose PLAY","rock pass menu identity");
    }
}
