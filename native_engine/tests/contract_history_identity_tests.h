#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void contract_career_identity(){
    {
        using namespace cv::engineering;
        // Independent legacy oracle: no dimension or fingerprint filtering.
        const auto legacy=[](const Definition& map){
            const auto bytes=encode(map);if(!bytes)return std::string{};
            std::string label="custom";
            for(const auto& recipe:career_recipes){
                const auto candidate=career_recipe_map(recipe);
                if(candidate&&encode(*candidate)==bytes){label=career_recipe_label(recipe);break;}
            }
            return career_identity(label,career_hash(*bytes));
        };
        Definition unknown;
        CareerLookupWork work;
        check(career_map_id(unknown,&work)==legacy(unknown)&&work.recipe_builds==0&&
            work.index_builds==0&&work.exact_compares==0,"unmatched grid skips catalogue");
        auto invalid=unknown;invalid.terrain.nx=66;
        check(career_map_id(invalid,&work).empty()&&work.recipe_builds==0,"invalid map skips index");
        std::set<std::string> labels;
        for(const auto& recipe:career_recipes){
            check(labels.insert(career_recipe_label(recipe)).second,"unique career recipe label");
            const auto map=career_recipe_map(recipe);
            check(map&&map->terrain.nx==recipe.nx&&map->terrain.nz==recipe.nz,"career grid descriptor parity");
            const auto expected=legacy(*map);
            check(career_map_id(*map,&work)==expected,"indexed career identity legacy parity");
            check(career_map_id(*map,&work)==expected&&work.index_builds==0&&
                work.recipe_builds==1&&work.exact_compares==1,"warm official lookup generates one candidate");
            auto bytes=encode(*map);Definition copy;
            check(bytes&&decode(*bytes,copy)&&career_map_id(copy)==expected,"import identity parity");
        }
        auto edited=contract("forest_patrol");
        check(bool(edited),"edited identity fixture");
        edited->goals.back().radius+=0.125;
        check(career_map_id(*edited,&work)==legacy(*edited)&&
            career_map_id(*edited,&work).starts_with("custom_")&&work.index_builds==0&&
            work.recipe_builds==0&&work.exact_compares==0,"warm custom lookup avoids recipe generation");
        std::cout<<"career catalogue "<<std::size(career_recipes)<<" entries; warm official 1 recipe, custom 0\\n";
    }
}

static void contract_shared_history(){
    {
        Editor history;
        auto map=cv::engineering::contract("forest_course");
        check(map&&history.replace(*map),"large history fixture");
        const auto* original=&history.design();
        const auto original_bytes=history.save();
        check(original_bytes.has_value(),"history original bytes");
        {
            Editor cached=history;
            const auto builds=cached.save_builds();
            for(int i=0;i<8;++i)check(cached.save()==original_bytes,"canonical repeated export");
            check(cached.save_builds()==builds,"staged editor shares warm export cache");
            check(!cached.import("invalid")&&cached.save()==original_bytes&&cached.save_builds()==builds,"failed import keeps export cache");
            check(cached.spawn({0,0,-100})&&cached.save()==encode(cached.design())&&cached.save_builds()==builds+1,"mutation invalidates export cache");
            const auto changed_bytes=cached.save();
            check(changed_bytes!=original_bytes&&cached.undo()&&cached.save()==original_bytes&&cached.save_builds()==builds+2,"undo refreshes canonical bytes");
            check(cached.redo()&&cached.save()==changed_bytes&&cached.save_builds()==builds+3,"redo refreshes canonical bytes");
            check(cached.import(*original_bytes)&&cached.save()==original_bytes&&cached.save_builds()==builds+4,"import retains canonical encoding");
            const auto before_clear=cached.save_builds();
            check(cached.set_plants({})&&cached.save()==encode(cached.design())&&cached.save_builds()==before_clear,"encoded vegetation commit seeds cache");
            check(history.save()==original_bytes,"fork does not mutate source export");
            Definition no_materials;no_materials.terrain.materials.clear();
            check(cached.replace(no_materials)&&!cached.save(),"valid but nonencodable map refused by export");
            const auto failed_builds=cached.save_builds();
            check(!cached.save()&&cached.save_builds()==failed_builds,"negative cache avoids repeated invalid export");
        }
        Editor staged=history;
        check(&staged.design()==original,"staging shares immutable current map");
        {
            Editor brush=history;
            const auto& t=brush.design().terrain;
            const Vec3 point{t.x+t.spacing*0.25,0,t.z+t.spacing*0.25};
            const auto surface=t.materials.front();
            const auto height=t.heights.front();
            const auto other=surface==Surface::gravel?Surface::sand:Surface::gravel;
            check(!brush.paint(point,surface)&&!brush.height(point,height,0,true)&&
                !brush.configure_goal(brush.design().goals.size(),0,Goal{})&&
                !brush.configure_link(brush.design().links.size()+1,Link{}).has_value()&&
                !brush.erase_link(0)&&&brush.design()==original&&brush.save()==original_bytes,
                "no-op brush and invalid indices preserve snapshot");
            check(brush.paint(point,other)&&brush.design().terrain.materials.front()==other&&
                brush.undo()&&&brush.design()==original&&brush.redo(),"lazy paint retains undo redo");
            const auto* painted=&brush.design();
            check(brush.height(point,height+0.125,0,true)&&brush.design().terrain.heights.front()==height+0.125&&
                brush.undo()&&&brush.design()==painted&&brush.redo(),"lazy height retains undo redo");
        }
        auto invalid=*map;invalid.terrain.nx=66;
        check(!staged.replace(std::move(invalid))&&&staged.design()==original&&
            staged.save()==original_bytes,"failed staged replacement is atomic");
        check(staged.spawn({0,0,-100})&&&staged.design()!=original&&
            &history.design()==original&&history.save()==original_bytes,"staged mutation isolates source");
        const auto* edited=&staged.design();
        check(staged.undo()&&&staged.design()==original&&staged.redo()&&
            &staged.design()==edited,"undo redo share original snapshots");
        check(history.can_undo()&&!history.can_redo(),"source history unaffected");
        history=std::move(staged);
        check(&history.design()==edited&&history.undo()&&&history.design()==original,"staged commit retains history");
        check(history.spawn({0,0,-96})&&!history.can_redo(),"new edit invalidates redo");
        for(unsigned i=0;i<30;++i)
            check(history.spawn({0,0,-96.0+double(i)}),"bounded large history edit");
        Editor fork=history;
        const auto* latest=&history.design();
        for(unsigned i=0;i<24;++i)check(fork.undo(),"24 undo snapshots retained");
        check(!fork.undo()&&!fork.can_undo()&&&history.design()==latest,"undo cap and fork isolation");
        for(unsigned i=0;i<24;++i)check(fork.redo(),"24 redo snapshots retained");
        check(!fork.redo()&&&fork.design()==latest,"redo restores exact shared snapshot");
        check(history.undo()&&&history.design()!=latest&&&fork.design()==latest,"fork survives source undo");
        std::cout<<"large map history: 24 shared undo/redo snapshots, isolated staged edits\n";
    }
}
