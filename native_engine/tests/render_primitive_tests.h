#pragma once
// Included by render_scene_test.cpp; uses its shared assertion helpers.
static void render_primitive_tests(){
    for(auto kind:{ShapeKind::box,ShapeKind::prism24}){
        auto m=r::primitive(kind);
        check(m.indices.size()==(kind==ShapeKind::box?36u:288u),"primitive triangles");
        for(std::size_t i=0;i<m.indices.size();i+=3){
            const auto& a=m.vertices[m.indices[i]];
            const auto& b=m.vertices[m.indices[i+1]];
            const auto& c=m.vertices[m.indices[i+2]];
            check(near(norm(a.normal),1)&&dot(a.normal,(a.position+b.position+c.position)/3)>0,"outward winding");
            const auto area=(b.uv[0]-a.uv[0])*(c.uv[1]-a.uv[1])-(c.uv[0]-a.uv[0])*(b.uv[1]-a.uv[1]);
            check(std::abs(area)>1e-8,"nondegenerate primitive UV triangle");
            check(a.chart==b.chart&&b.chart==c.chart&&a.chart!=r::UvChart::none,"consistent UV chart");
            if(kind==ShapeKind::box){
                const unsigned axis=std::abs(a.normal.x)>0.9?1u:std::abs(a.normal.y)>0.9?2u:3u;
                check(static_cast<unsigned>(a.chart)==axis,"face chart matches normal");
            }else check(a.chart==(i%12<6?r::UvChart::cylinder_side:r::UvChart::cylinder_cap),"cylinder side/cap charts");
            for(const auto* v:{&a,&b,&c})check(v->uv[0]>=0&&v->uv[0]<=4&&v->uv[1]>=0&&v->uv[1]<=1,"UV range");
            if(kind==ShapeKind::prism24&&i%12<6)
                check(std::max({a.uv[0],b.uv[0],c.uv[0]})-std::min({a.uv[0],b.uv[0],c.uv[0]})<=4.0/24+1e-8,"no long interpolation at cylinder seam");
        }
    }
    {
        const auto cylinder=r::primitive(ShapeKind::prism24);
        const auto& first=cylinder.vertices[cylinder.indices.front()];
        const auto& last=cylinder.vertices[cylinder.indices[cylinder.indices.size()-7]];
        check(norm(first.position-last.position)<1e-8&&near(first.uv[0],0)&&near(last.uv[0],4)&&near(first.uv[1],last.uv[1]),"duplicated wrap seam");
    }
    // Indexed upload must preserve every GPU attribute and triangle.
    for(const auto kind:{ShapeKind::box,ShapeKind::prism24}){
        const auto original=r::primitive(kind),compact=r::indexed_primitive(kind);
        check(original.indices.size()==compact.indices.size()&&compact.vertices.size()<original.vertices.size(),"indexed primitive reduces vertices");
        check(compact.vertices.size()<=(kind==ShapeKind::box?24u:160u),"indexed vertex budget");
        for(std::size_t k=0;k<original.indices.size();++k)
            check(r::gpu_vertex_key(original.vertices[original.indices[k]])==r::gpu_vertex_key(compact.vertices[compact.indices[k]]),"indexed GPU attribute parity");
    }
    {
        const auto low=r::indexed_primitive(ShapeKind::prism24,2);
        check(low.indices.size()==144&&low.vertices.size()<=80,"12-sided LOD mesh budget");
        for(std::size_t k=0;k<low.indices.size();k+=3){
            const auto& a=low.vertices[low.indices[k]],&b=low.vertices[low.indices[k+1]],&c=low.vertices[low.indices[k+2]];
            check(dot(a.normal,(a.position+b.position+c.position)/3)>0,"LOD outward winding");
            const auto area=(b.uv[0]-a.uv[0])*(c.uv[1]-a.uv[1])-(b.uv[1]-a.uv[1])*(c.uv[0]-a.uv[0]);
            check(std::abs(area)>1e-8,"LOD UV island");
        }
        const r::Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        r::Instance i{{},0,{{0,0,0},{0.025,0.025,0.025}}, {1,1,1}};
        auto small=r::pack(i,r::Material::metal),legacy=r::pack(i);
        i.shape.half={0.25,0.25,0.25};auto big=r::pack(i,r::Material::metal);
        check(r::small_detailed_cylinder(small,identity,128,128)&&!r::small_detailed_cylinder(big,identity,128,128)&&!r::small_detailed_cylinder(legacy,identity,128,128),"screen size and legacy LOD");
        check(!r::small_detailed_cylinder(small,identity,1080,1080),"higher resolution retains detail");
        auto near=small;near.model[14]=-1;
        check(!r::small_detailed_cylinder(near,identity,128,128),"near-plane conservative LOD");
        std::vector<r::PackedInstance> source(7,small),full,reduced;
        source.push_back(big);
        check(!r::partition_cylinder_lod(source,identity,128,128,full,reduced),"avoid tiny extra draw call");
        source.push_back(small);source.push_back(legacy);
        check(r::partition_cylinder_lod(source,identity,128,128,full,reduced)&&reduced.size()==8&&full.size()==2&&full[0]==big&&full[1]==legacy,"LOD partition preserves instances and order within batches");
    }
    {
        const auto p=r::pack(r::Instance{{},0,{{0,0,0},{0.5,0.5,0.5}},{0.2,0.3,0.4}});
        std::vector<r::PackedInstance> before(64,p),next=before;
        const auto plan=[&](bool allocation=false){return r::plan_instance_upload(before,next,allocation);};
        check(plan().count==0,"unchanged slots reuse");
        next[3].color[0]=0.7f;next[6].color[0]=0.8f;next[25].color[0]=0.9f;
        const auto sparse=plan();
        check(sparse.count==2&&sparse.instances==5&&sparse.ranges[0].first==3&&sparse.ranges[0].count==4&&sparse.ranges[1].first==25&&sparse.ranges[1].count==1,"merge small gaps only");
        auto reconstructed=before;
        for(std::size_t k=0;k<sparse.count;++k){
            const auto range=sparse.ranges[k];
            std::copy_n(next.begin()+range.first,range.count,reconstructed.begin()+range.first);
        }
        check(reconstructed==next,"exact sparse reconstruction");
        check(plan(true).count==1&&plan(true).instances==64,"allocation requires full transfer");
        next=before;next.resize(20);check(plan().count==0,"shrink unchanged prefix");
        next=before;next.resize(65,p);
        check(plan().count==1&&plan().ranges[0].first==64&&plan().instances==1,"append within existing allocation");
        next=before;for(unsigned k=0;k<9;++k)next[k*5].color[1]=0.9f;
        check(plan().count==1&&plan().instances==64,"fragmented changes bounded full transfer");
        next=before;for(unsigned k=0;k<48;++k)next[k].color[2]=0.9f;
        check(plan().count==1&&plan().instances==64,"dense changes full transfer");
        next.clear();check(plan().count==0&&plan(true).count==0,"empty transfer");
        // Compare exact ranges against the original full-scan algorithm,
        // including threshold rounding, short prefixes and dense tails.
        const auto reference=[](const auto& old,const auto& fresh){
            const auto all=[&](){r::UploadPlan x;if(!fresh.empty()){x.ranges[0]={0,fresh.size()};x.count=1;x.instances=fresh.size();}return x;};
            r::UploadPlan x;
            for(std::size_t k=0;k<fresh.size();++k){
                if(k<old.size()&&old[k]==fresh[k])continue;
                if(x.count){
                    auto& prev=x.ranges[x.count-1];const auto end=prev.first+prev.count;
                    if(k-end<=2){const auto add=k+1-end;prev.count+=add;x.instances+=add;continue;}
                }
                if(x.count==r::UploadPlan::max_ranges)return all();
                x.ranges[x.count++]={k,1};++x.instances;
            }
            return x.count&&x.instances*4>=fresh.size()*3?all():x;
        };
        for(unsigned size=0;size<=40;++size)for(unsigned old_size=0;old_size<=40;++old_size)
            for(unsigned pattern=0;pattern<8;++pattern){
                std::vector<r::PackedInstance> old(old_size,p),fresh(size,p);
                for(unsigned k=0;k<size;++k)if((k*17+pattern*13)%11<pattern)fresh[k].color[1]=0.99f;
                const auto expected=reference(old,fresh),actual=r::plan_instance_upload(old,fresh,false);
                check(expected.count==actual.count&&expected.instances==actual.instances,"early full upload parity");
                for(std::size_t i=0;i<actual.count;++i)
                    check(expected.ranges[i].first==actual.ranges[i].first&&expected.ranges[i].count==actual.ranges[i].count,"exact range parity");
                r::update_resident(old,fresh,actual);check(old==fresh,"mirror parity across growth and shrink");
            }
    }
}
