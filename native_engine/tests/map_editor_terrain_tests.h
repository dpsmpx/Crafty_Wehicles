#pragma once

// Included by the original test translation unit after check() and aliases.
// Preserve original scenario order and shared Workbench state.

static void map_editor_refinement(){
    {
        maps::Definition source;
        auto& t=source.terrain;t.nx=3;t.nz=2;t.x=-4;t.z=-2;t.spacing=4;
        t.heights={0,3,-2,7,-4,5};t.materials={Surface::sand,Surface::mud};
        auto original_ground=maps::ground(source);check(bool(original_ground),"refine source ground");
        auto refined=maps::refined_terrain(t);
        check(refined&&refined->nx==5&&refined->nz==3&&refined->spacing==2&&refined->heights[6]==5,"diagonal midpoint, not bilinear");
        auto next=source;next.terrain=*refined;
        auto next_ground=maps::ground(next);check(bool(next_ground),"refined ground valid");
        for(int z=0;z<=16;++z)for(int x=0;x<=32;++x){
            const Vec3 p{-4+x*0.25,0,-2+z*0.25};
            const auto before_sample=original_ground->sample(p),after_sample=next_ground->sample(p);
            check(std::abs(before_sample.height-after_sample.height)<1e-8&&before_sample.surface==after_sample.surface,"refined height and material parity");
        }
        maps::Editor refine_editor;check(refine_editor.replace(source),"refinement fixture");
        auto prior=refine_editor.save();check(refine_editor.refine_terrain(),"refinement transaction");
        auto denser=refine_editor.save();
        check(denser&&prior&&denser!=prior&&refine_editor.undo()&&refine_editor.save()==prior&&refine_editor.redo()&&refine_editor.save()==denser,"refinement undo and redo");
        check(refine_editor.paint({-3,0,-1},Surface::grass)&&refine_editor.paint({-3,0,-1},Surface::sand),"sand brush round trip");
        check(!refine_editor.paint({-3,0,-1},static_cast<Surface>(6)),"unknown surface rejected");
        auto bad=t;bad.spacing=0.25;check(!maps::refined_terrain(bad),"minimum spacing guard");
        bad=t;bad.heights.pop_back();check(!maps::refined_terrain(bad),"malformed terrain guard");
        bad=t;bad.materials.clear();check(!maps::refined_terrain(bad),"missing materials guard");
        bad=t;bad.nx=66;check(!maps::refined_terrain(bad),"dimension guard");
    }
}

static void map_editor_vegetation(){
    {
        maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
        d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::grass);
        maps::Editor garden;check(garden.replace(d),"plant editor fixture");
        auto before=garden.save();
        check(!garden.plant_at({0,0,0},PlantKind::tree),"protect spawn");
        check(!garden.plant_at({50,0,0},PlantKind::tree),"reject outside terrain");
        check(garden.plant_at({8,0,8},PlantKind::tree)&&garden.plant_at({12,0,8},PlantKind::bush)&&
            garden.plant_at({16,0,8},PlantKind::grass),"plant all types");
        auto planted=garden.save();check(planted&&planted!=before&&garden.design().plants.size()==3,"plant records");
        check(!garden.plant_at({8,0,8},PlantKind::tree)&&!garden.erase_plant_at({-20,0,-20})&&garden.save()==planted,"no-op plant edits");
        check(garden.erase_plant_at({8,0,8})&&garden.design().plants.size()==2&&garden.undo()&&garden.save()==planted,"erase undo");
        check(garden.redo()&&garden.design().plants.size()==2&&garden.undo(),"erase redo");
        auto coordinates=garden.design().plants;
        check(garden.refine_terrain()&&garden.design().plants==coordinates,"refinement preserves plants");
        check(garden.paint({24,0,24},Surface::sand)&&!garden.plant_at({24.25,0,24.25},PlantKind::tree),"reject unsuitable surface");
        check(garden.set_water({{18,18,22,22,1}})&&!garden.plant_at({20,0,20},PlantKind::bush),"reject flooded ground");
        check(garden.set_plants({})&&garden.design().plants.empty()&&garden.undo()&&garden.design().plants==coordinates,"clear plants undo");
        check(garden.plant_at({-12,0,-12},PlantKind::solid_tree),"plant physical tree");
        auto physical=maps::compile_world(garden.design());check(bool(physical),"compile physical garden");
        check(physical->obstacles().size()==1&&physical->tree_obstacle(physical->obstacles().begin()->first),"physical tree derived collider");
        auto preview=maps::preview(garden.design());check(preview.picks.empty()&&preview.scene.instances.size()==1,"derived trunk not an editable cargo object");
        check(garden.erase_plant_at({-12,0,-12})&&maps::compile_world(garden.design())->obstacles().empty(),"erase removes physical trunk");
        check(garden.undo()&&maps::compile_world(garden.design())->obstacles().size()==1,"undo restores physical trunk");
        check(garden.set_water({{-16,-16,-8,-8,1}})&&maps::compile_world(garden.design())->obstacles().empty(),"flood hides collision and foliage together");
        check(garden.undo()&&maps::compile_world(garden.design())->obstacles().size()==1,"restore dry tree collision");
    }
}

static void map_editor_rock_brush(){
    {
        maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
        d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::grass);
        maps::Editor rocks;check(rocks.replace(d),"rock editor fixture");
        auto before=rocks.save();
        check(!rocks.rock({0,0,0},false)&&!rocks.rock({31,0,31},true)&&rocks.save()==before,"rock protects spawn and map edge");
        check(rocks.rock({16,0,16},false),"outcrop brush");
        auto outcrop=rocks.save();check(outcrop&&outcrop!=before&&maps::ground(rocks.design())->sample({16,0,16}).height>1,"real collision height");
        check(maps::ground(rocks.design())->sample({16,0,16}).surface==Surface::gravel&&
              maps::ground(rocks.design())->sample({0,0,0}).height==0,"rock material and unaffected spawn");
        check(rocks.undo()&&rocks.save()==before&&rocks.redo()&&rocks.save()==outcrop,"atomic height/material undo and redo");
        check(rocks.rock({-16,0,-16},true),"ridge brush");
        auto ridge=rocks.save();check(ridge&&ridge!=outcrop&&maps::ground(rocks.design())->sample({-16,0,-16}).height>2,"ridge profile");
        check(rocks.undo()&&rocks.save()==outcrop,"ridge undo");
        auto protected_map=d;protected_map.water={{12,12,20,20,1}};
        check(!maps::sculpt_rock(protected_map,{16,0,16},false,0)&&protected_map.terrain.heights==d.terrain.heights,"water protected atomically");
        protected_map=d;protected_map.goals={{0,{16,0,16},2,2,100,0}};
        check(!maps::sculpt_rock(protected_map,{16,0,16},false,0),"goal protected");
        protected_map=d;protected_map.objects={{{1000,PropKind::crate,{16,0.5,16},{0.5,0.5,0.5},25,{}},false}};
        check(!maps::sculpt_rock(protected_map,{16,0,16},false,0),"object protected");
        auto first=d,second=d;
        check(maps::sculpt_rock(first,{16,0,16},false,7)&&maps::sculpt_rock(second,{16,0,16},false,7)&&
            maps::encode(first)==maps::encode(second),"deterministic rock shape");
    }
}

static void map_editor_boulders(){
    {
        maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
        d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::gravel);
        maps::Editor stones;check(stones.replace(d),"boulder editor fixture");
        auto before=stones.save();
        check(stones.object(PropKind::boulder,{8,0,8},{0.6,0.45,0.6},2400,false),"place loose rock");
        check(stones.object(PropKind::boulder,{-8,0,-8},{1.5,0.9,1.5},15000,true),"place fixed rock");
        auto scene=maps::preview(stones.design());check(scene.picks.size()==2&&scene.scene.instances.size()==2,"boulder picks");
        for(const auto& i:scene.scene.instances)check(i.visual_id==cv::render::rock_visual,"stone preview marker");
        auto saved=stones.save();
        check(!stones.object(PropKind::boulder,{12,0,8},{0.5,0.4,0.6},2400,false)&&stones.save()==saved,"reject unequal radii atomically");
        check(stones.undo()&&stones.undo()&&stones.save()==before&&stones.redo()&&stones.redo()&&stones.save()==saved,"boulder undo redo");
    }
}
