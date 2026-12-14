#pragma once
// Included by render_scene_test.cpp; uses its shared assertion helpers.
static void render_gallery_tests(){
    // Authored compound mesh preserves the old UV/material mapping and
    // removes exactly the six hidden panel faces (12 triangles).
    {
        const auto m=r::standard_block_mesh();
        check(m.vertices.size()==168&&m.indices.size()==216&&m.baked.size()==m.vertices.size(),"compound mesh budget");
        unsigned painted=0,metal=0;
        for(std::size_t k=0;k<m.indices.size();k+=3){
            const auto a=m.indices[k],b=m.indices[k+1],c=m.indices[k+2];
            const auto& v=m.vertices[a];
            check(dot(cross(m.vertices[b].position-v.position,m.vertices[c].position-v.position),v.normal)>0,"compound winding");
            const auto layer=m.baked[a][3];
            check(layer==m.baked[b][3]&&layer==m.baked[c][3],"flat material per face");
            if(layer==static_cast<float>(r::Material::painted))++painted;
            else if(layer==static_cast<float>(r::Material::metal))++metal;
            for(auto n:{a,b,c})check(std::abs(m.vertices[n].position.x)<=1.000001&&std::abs(m.vertices[n].position.y)<=1.000001&&std::abs(m.vertices[n].position.z)<=1.000001,"compound bounds");
        }
        check(painted==12&&metal==60,"hidden panel face removal");
        // The compound positions, normals and baked UVs must match the
        // original component vertices, not only the aggregate bounds.
        const auto unit=r::indexed_primitive(ShapeKind::box);
        r::Instance original{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{1,1,1},"block"};
        r::Batches original_batches;
        check(r::detailed_part(original_batches,original)&&original_batches.boxes.size()==7,"direct block recipe");
        for(std::size_t n=0;n<m.vertices.size();++n){
            const auto& v=unit.vertices[n%unit.vertices.size()];
            const auto& p=original_batches.boxes[n/unit.vertices.size()];
            const auto apply=[&](const auto& a,Vec3 x,unsigned stride){
                return Vec3{a[0]*x.x+a[stride]*x.y+a[stride*2]*x.z,
                    a[1]*x.x+a[stride+1]*x.y+a[stride*2+1]*x.z,
                    a[2]*x.x+a[stride+2]*x.y+a[stride*2+2]*x.z};
            };
            const auto direct=apply(p.model,v.position,4)+Vec3{p.model[12],p.model[13],p.model[14]};
            check(norm(direct-m.vertices[n].position*0.5)<1e-6,"compound position parity");
            check(norm(apply(p.normal,v.normal,3)-m.vertices[n].normal*2)<1e-5,"compound normal parity");
            const auto local=apply(p.model,v.position,4);
            const auto& baked=m.baked[n];
            check(norm(local-Vec3{baked[0],baked[1],baked[2]})<1e-6,"compound procedural phase parity");
            const unsigned axis=static_cast<unsigned>(v.chart)-1;
            const std::array<double,3> half{p.model[0],p.model[5],p.model[10]};
            check(near(m.vertices[n].uv[0],(v.uv[0]-0.5)*4*half[(axis+1)%3]+0.5)&&
                  near(m.vertices[n].uv[1],(v.uv[1]-0.5)*4*half[(axis+2)%3]+0.5),"compound UV parity");
            check(baked[3]==p.material&&near(m.vertices[n].color.x,p.color[0]),"compound material and tint parity");
        }
        r::Scene fixture;
        for(unsigned k=0;k<8;++k)fixture.instances.push_back({{r::Kind::part,k+1,0},1,{{double(k),0,0},{0.5,0.5,0.5}},{0.3,0.6,0.8},"block"});
        const auto full=r::batches(fixture,0,true);
        r::Matrix near{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::vector<r::PackedInstance> selected,merged;
        check(r::select_box_lod(full,near,128,128,selected,&merged).empty()&&merged.size()==8&&full.boxes.size()==56,"compound group selection");
        auto seven=full;seven.box_lod.pop_back();
        check(&r::select_box_lod(seven,near,128,128,selected,&merged)==&seven.boxes&&merged.empty(),"small compound batch fallback");
        auto invalid=full;invalid.boxes[0].normal[0]=std::numeric_limits<float>::quiet_NaN();
        check(&r::select_box_lod(invalid,near,128,128,selected,&merged)==&invalid.boxes&&merged.empty(),"malformed compound fallback");
        auto far=near;far[0]=far[5]=far[10]=0.02f;
        check(r::select_box_lod(full,far,128,128,selected,&merged).size()==8&&merged.empty(),"distant proxy takes priority");
    }
    // Catalog inspection fixture: all IDs, centered footprint, both
    // render modes, no invalid index or duplicate cell proxy.
    {
        check(!r::gallery_scene(cv::domain::specs.size()),"gallery invalid index");
        for(std::size_t k=0;k<cv::domain::specs.size();++k){
            const auto& spec=cv::domain::specs[k];
            auto scene=r::gallery_scene(k);check(scene&&!scene->instances.empty(),"gallery catalog coverage");
            Vec3 center{};
            for(const auto& i:scene->instances){center=center+i.shape.center;check(i.visual_id==spec.id,"gallery catalog identity");}
            check(norm(center)<1e-8,"gallery footprint centered");
            auto legacy=r::batches(*scene),detail=r::batches(*scene,0,true);
            check(!legacy.boxes.empty()||!legacy.cylinders.empty(),"gallery legacy geometry");
            check(!detail.boxes.empty()||!detail.cylinders.empty(),"gallery detailed geometry");
            check(detail.boxes.size()+detail.cylinders.size()<=16,"gallery bounded geometry");
            for(const auto* group:{&detail.boxes,&detail.cylinders})
                for(const auto& p:*group)check(r::valid_instance_attributes(p),"gallery valid packed geometry");
        }
    }
    // Full gallery orientation/state coverage, including hybrid fixtures.
    {
        check(r::gallery_hybrid.size()==6&&r::gallery_count==cv::domain::specs.size()+6&&!r::gallery_models(r::gallery_count,0,1,-1,true),"gallery hybrid bounds");
        check(!r::gallery_models(0,24,1,-1,true)&&!r::gallery_models(0,0,-0.1,-1,true),"gallery invalid parameters");
        for(std::size_t k=0;k<r::gallery_count;++k){
            check(r::gallery_extent(k)>0,"gallery extent");
            for(unsigned orientation=0;orientation<24;++orientation){
                for(double state:{-1.0,0.0,0.5,1.0}){
                    for(double health:{0.0,0.5,1.0}){
                        auto detailed=r::gallery_models(k,orientation,health,state,true);
                        check(detailed&&detailed->box_lod.empty()&&detailed->boxes.size()+detailed->cylinders.size()>0&&detailed->boxes.size()+detailed->cylinders.size()<=16,"gallery state geometry budget");
                        for(const auto* group:{&detailed->boxes,&detailed->cylinders})
                            for(const auto& p:*group)check(r::valid_instance_attributes(p),"gallery state valid geometry");
                    }
                }
                auto legacy=r::gallery_models(k,orientation,1,-1,false);
                check(legacy&&legacy->boxes.size()+legacy->cylinders.size()>0,"gallery legacy orientation");
            }
        }
        check(r::gallery_extent(r::gallery_count)==0,"gallery extent invalid index");
        for(std::size_t k=0;k<cv::domain::specs.size();++k)if(cv::domain::specs[k].id=="switch"||cv::domain::specs[k].id=="gripper"||cv::domain::specs[k].id=="lamp"){
            auto off=r::gallery_models(k,0,1,0,true),on=r::gallery_models(k,0,1,1,true);
            check(off&&on&&(off->boxes!=on->boxes||off->cylinders!=on->cylinders),"gallery functional state visible");
        }
    }
    {
        check(r::gallery_capture_side(2400,1080)==512&&r::gallery_capture_side(250,320)==250&&r::gallery_capture_side(0,320)==0,"gallery capture bounded side");
        std::vector<std::uint8_t> rgba{255,0,0,255,0,255,0,255,0,0,255,255,255,255,255,255};
        std::vector<std::uint32_t> argb;
        check(r::gallery_argb(rgba,2,argb)&&argb==std::vector<std::uint32_t>{0xff0000ffu,0xffffffffu,0xffff0000u,0xff00ff00u},"gallery readback row flip and ARGB");
        check(!r::gallery_argb(rgba,3,argb)&&!r::gallery_argb(rgba,513,argb)&&!r::gallery_argb(rgba,0,argb),"gallery readback invalid size");
    }
}
