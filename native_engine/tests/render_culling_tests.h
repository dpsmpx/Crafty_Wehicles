#pragma once
// Included by render_scene_test.cpp; uses its shared assertion helpers.
static void render_culling_tests(){
    // All six homogeneous clip planes, stable ordering and conservative
    // handling of intersecting or malformed instances.
    {
        const r::Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto planes=r::clip_planes(identity);
        r::Instance i{{},0,{{0,0,0},{0.2,0.2,0.2}},{0.6,0.5,0.4}};
        const auto inside=r::pack(i,r::Material::metal);
        for(unsigned axis=0;axis<3;++axis)for(float sign:{-1.f,1.f}){
            auto outside=inside;outside.model[12+axis]=2*sign;
            check(r::outside_detailed_frustum(outside,planes),"outside each clip plane");
            outside.model[12+axis]=1.1f*sign;
            check(!r::outside_detailed_frustum(outside,planes),"retain intersecting bounds");
            outside.model[12+axis]=2*sign;outside.material=0;
            check(!r::outside_detailed_frustum(outside,planes),"legacy not culled");
        }
        auto outside=inside;outside.model[12]=2;
        auto malformed=outside;malformed.normal[0]=std::numeric_limits<float>::quiet_NaN();
        check(!r::outside_detailed_frustum(malformed,planes),"invalid attributes remain for renderer validation");
        auto non_affine=outside;non_affine.model[3]=0.1f;
        check(!r::outside_detailed_frustum(non_affine,planes),"non-affine retained");
        auto rotated=inside;
        i.shape.center={1.2,0,0};i.shape.axes=r::axes(rotation_delta({0,0,1},0.7853981633974483));
        rotated=r::pack(i,r::Material::metal);
        check(!r::outside_detailed_frustum(rotated,planes),"rotated corner crossing plane retained");
        std::vector<r::PackedInstance> source(31,outside),visible;
        check(&r::visible_detailed_instances(source,planes,visible)==&source,"small batch unchanged");
        source.push_back(inside);source.push_back(rotated);source.push_back(inside);
        check(&r::visible_detailed_instances(source,planes,visible)==&visible&&visible==std::vector<r::PackedInstance>{inside,rotated,inside},"stable visible ordering");
        std::vector<r::PackedInstance> all_visible(32,inside);
        check(&r::visible_detailed_instances(all_visible,planes,visible)==&all_visible&&visible.empty(),"no unnecessary copy");
        r::OrbitCamera camera;camera.target={0,0,0};camera.yaw=0;camera.pitch=0;camera.distance=5;
        auto vp=camera.matrix(1);check(bool(vp),"frustum camera");
        const auto perspective_planes=r::clip_planes(*vp);
        i.shape.center={0,0,0};i.shape.axes=r::axes({});
        check(!r::outside_detailed_frustum(r::pack(i,r::Material::metal),perspective_planes),"perspective visible");
        i.shape.center={0,0,8};
        check(r::outside_detailed_frustum(r::pack(i,r::Material::metal),perspective_planes),"behind perspective camera");
        i.shape.center={0,0,4.9};
        check(!r::outside_detailed_frustum(r::pack(i,r::Material::metal),perspective_planes),"near plane intersecting retained");
    }
    // Whole-part solid LOD retains full geometry in CPU batches and
    // only selects an alternative at the final render target.
    {
        r::Scene solids;
        for(const auto id:{"block","reinforced_block","armor","light_block","servo"}){
            r::Instance i{{r::Kind::part,static_cast<unsigned>(solids.instances.size()+1),0},1,
                {{double(solids.instances.size()),0,0},{0.5,0.5,0.5}},{0.3,0.5,0.7},id};
            i.visual_health=0.5;solids.instances.push_back(i);
        }
        const auto full=r::batches(solids,0,true),legacy=r::batches(solids);
        check(full.box_lod.size()==3&&legacy.box_lod.empty(),"only closed solids eligible");
        for(const auto& group:full.box_lod)check(group.count==7,"seven detailed boxes");
        r::Matrix far{0.02f,0,0,0,0,0.02f,0,0,0,0,0.02f,0,0,0,0,1};
        r::Matrix near{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::vector<r::PackedInstance> selected;
        check(&r::select_box_lod(full,near,128,128,selected)==&full.boxes&&selected.empty(),"near full detail");
        check(&r::select_box_lod(full,far,128,128,selected)==&selected&&selected.size()==full.boxes.size()-18,"far closed solids replaced");
        for(std::size_t k=0;k<3;++k)check(selected[k]==full.box_lod[k].proxy,"proxy order and damage");
        check(std::equal(full.boxes.begin()+21,full.boxes.end(),selected.begin()+3),"functional and hollow components unchanged");
        check(&r::select_box_lod(full,far,1080,1080,selected)==&full.boxes,"actual resolution controls LOD");
        auto invalid=full;invalid.boxes[0].normal[0]=std::numeric_limits<float>::quiet_NaN();
        const auto& kept=r::select_box_lod(invalid,far,128,128,selected);
        check(kept.size()==full.boxes.size()-12&&std::isnan(kept[0].normal[0]),"invalid component remains visible to validator");
        invalid=full;invalid.box_lod[1].first=0;
        check(&r::select_box_lod(invalid,far,128,128,selected)==&invalid.boxes,"overlapping ranges rejected");
        auto near_clip=far;near_clip[14]=-1;
        check(&r::select_box_lod(full,near_clip,128,128,selected)==&full.boxes,"near plane retains solid detail");
    }
}
