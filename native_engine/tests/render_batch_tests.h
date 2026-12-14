#pragma once
// Included by render_scene_test.cpp; uses its shared assertion helpers.
static void render_batch_tests(){
    // Resident mirror and scratch batch reuse: same values and ordering,
    // including sparse edits, shrink/grow, empty frames and mode changes.
    {
        std::vector<r::PackedInstance> before(32),next=before;
        before.reserve(64);
        const auto capacity=before.capacity();
        next[3].color[0]=0.5f;next[25].color[1]=0.75f;
        auto plan=r::plan_instance_upload(before,next,false);
        check(plan.count==2&&plan.instances==2,"resident sparse copy plan");
        r::update_resident(before,next,plan);
        check(before==next&&before.capacity()==capacity,"resident sparse copy parity");
        next.resize(8);plan=r::plan_instance_upload(before,next,false);
        check(plan.count==0,"resident shrink no upload");
        r::update_resident(before,next,plan);
        check(before==next&&before.capacity()==capacity,"resident shrink parity");
        next.resize(32);next[31].color[2]=0.9f;
        plan=r::plan_instance_upload(before,next,false);r::update_resident(before,next,plan);
        check(before==next&&before.capacity()==capacity,"resident regrow parity");
        next.clear();r::update_resident(before,next,r::plan_instance_upload(before,next,false));
        check(before.empty()&&before.capacity()==capacity,"resident empty parity");
        r::Scene fixture;
        for(unsigned n=0;n<12;++n)fixture.instances.push_back({{r::Kind::part,n+1,0},0,{{double(n),0,0},{0.5,0.5,0.5}},{0.3,0.5,0.7},"block"});
        r::Batches scratch;
        r::scene_batches_into(scratch,fixture,r::SpringStyle::coil,true);
        const auto boxes_capacity=scratch.boxes.capacity(),lod_capacity=scratch.box_lod.capacity();
        for(bool detailed:{false,true,false,true}){
            const auto expected=r::scene_batches(fixture,r::SpringStyle::coil,detailed);
            r::scene_batches_into(scratch,fixture,r::SpringStyle::coil,detailed);
            check(scratch.boxes==expected.boxes&&scratch.cylinders==expected.cylinders&&scratch.box_lod.size()==expected.box_lod.size(),"scratch batch parity");
            for(std::size_t i=0;i<scratch.box_lod.size();++i){
                const auto& a=scratch.box_lod[i];const auto& b=expected.box_lod[i];
                check(a.first==b.first&&a.count==b.count&&a.proxy==b.proxy&&a.standard_block==b.standard_block,"scratch LOD parity");
            }
            check(scratch.boxes.capacity()==boxes_capacity&&scratch.box_lod.capacity()==lod_capacity,"scratch capacity reused");
        }
        r::scene_batches_into(scratch,r::Scene{},r::SpringStyle::simple,false);
        check(scratch.boxes.empty()&&scratch.cylinders.empty()&&scratch.box_lod.empty()&&scratch.boxes.capacity()==boxes_capacity,"scratch empty clears metadata");
    }
    {
        for(const auto& spec:cv::domain::specs){
            check(cv::domain::find_spec(spec.id)==&spec,"catalog lookup preserves identity");
            check(!cv::domain::find_spec(std::string(spec.id)+"!"),"unknown suffix rejected");
        }
        check(!cv::domain::find_spec("")&&!cv::domain::find_spec("BLOCK")&&!cv::domain::find_spec("unknown"),"unknown catalog IDs");
        r::Scene fixture;
        fixture.ropes.push_back({{0,0,0},{1,0,0}});
        fixture.springs.push_back({{0,0,0},{0,1,0}});
        fixture.actuator_rods.push_back({{0,0,0},{0,0,1}});
        for(bool detailed:{false,true})for(auto style:{r::SpringStyle::simple,r::SpringStyle::coil}){
            const auto result=r::scene_batches(fixture,style,detailed);
            const bool coil=style==r::SpringStyle::coil;
            check(result.boxes.size()==(detailed?(coil?r::coil_steps:0u):(coil?r::coil_steps+3:4u)),"mechanical box count unchanged");
            check(result.cylinders.size()==(detailed?(coil?4u:5u):0u),"mechanical cylinder count unchanged");
        }
    }
}
