#include "render_links.h"
#include "replay_timeline.h"
#include "replay_recorder.h"
#include "replay_playback.h"
#include "highland_arena.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace r=cv::render;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
static void terrain_cache_regression(){
    using namespace cv::physics;
    Ground g;g.height=0.25;g.base=Surface::grass;g.boundary=1;g.beyond=Surface::sand;
    std::vector<double> heights;for(int z=0;z<19;++z)for(int x=0;x<19;++x)heights.push_back(double((x+z)%4)*0.1);
    g.field=std::make_shared<const Heightfield>(*Heightfield::create(19,19,-2,-2,0.5,heights));
    g.water={{-2,-2,2,2,0.5}};
    const auto same=[](const r::Mesh& a,const r::Mesh& b){
        check(a.indices==b.indices&&a.vertices.size()==b.vertices.size(),"terrain cache mesh shape");
        for(std::size_t i=0;i<a.vertices.size();++i){
            const auto& v=a.vertices[i];const auto& w=b.vertices[i];
            check(norm(v.position-w.position)==0&&norm(v.normal-w.normal)==0&&norm(v.color-w.color)==0&&v.uv==w.uv&&v.chart==w.chart&&v.texture_strength==w.texture_strength,"terrain cache exact vertex parity");
        }
    };
    r::Mesh reference;
    for(std::size_t z=0;z<18;++z)for(std::size_t x=0;x<18;++x)r::append_terrain_grid_cell(reference,g,x,z);
    auto mesh=r::terrain_mesh(g);check(bool(mesh),"cached mesh");same(*mesh,reference);
    auto chunks=r::terrain_chunks(g);check(chunks&&chunks->size()==4,"cached chunks");
    std::size_t k=0;
    for(std::size_t z=0;z<18;z+=16)for(std::size_t x=0;x<18;x+=16){
        r::Mesh direct;
        for(auto iz=z;iz<std::min(z+16,std::size_t(18));++iz)for(auto ix=x;ix<std::min(x+16,std::size_t(18));++ix)r::append_terrain_grid_cell(direct,g,ix,iz);
        same((*chunks)[k++].mesh,direct);
    }
    for(std::size_t z=0;z<18;++z)for(std::size_t x=0;x<18;++x){
        const auto& f=*g.field;
        check(r::terrain_cell_surface(g,x,z)==g.sample({f.x_origin()+(double(x)+0.5)*f.spacing(),0,f.z_origin()+(double(z)+0.5)*f.spacing()}).surface,"cell surface parity");
    }
}
int main(){
    terrain_cache_regression();
    {
        std::vector<r::PlantInstance> plants{{PlantKind::tree,{}},{PlantKind::solid_tree,{}},{PlantKind::bush,{}},{PlantKind::grass,{}}};
        const auto counts=r::plant_batch_counts(plants);
        check(counts.full_triangles==82&&counts.reduced_triangles==48&&counts.full_records==4&&counts.reduced_records==3,"plant chunk aggregate parity");
        check(r::plant_batch_counts({}).full_records==0,"empty plant aggregate");
    }
    {
        const auto center=[](const r::PackedInstance& p){return Vec3{p.model[12],p.model[13],p.model[14]};};
        const auto length=[](const r::PackedInstance& p){return norm(Vec3{p.model[8],p.model[9],p.model[10]});};
        PulseTrace trace{{0,2,0},{0,2,4},1000,true,25,0.12};
        r::Batches hit;r::PulseEffectBudget budget;
        r::append_pulse_trace(hit,trace,budget);
        check(hit.boxes.size()==4&&budget.remaining==93,"impact trace and bounded burst");
        for(std::size_t k=1;k<hit.boxes.size();++k)check(norm(center(hit.boxes[k])-trace.end)<1e-6,"burst centered on resolved contact");
        auto fresh=length(hit.boxes[1]);
        trace.life=0.03;r::Batches aging;r::append_pulse_trace(aging,trace,budget);
        check(aging.boxes.size()==4&&length(aging.boxes[1])>fresh,"burst expands over lifetime");
        trace.blocked=false;r::Batches miss;r::append_pulse_trace(miss,trace,budget);
        check(miss.boxes.size()==1&&budget.remaining==90,"miss has no contact burst");
        trace.blocked=true;trace.start=trace.end;r::Batches immediate;r::append_pulse_trace(immediate,trace,budget);
        check(immediate.boxes.size()==3,"zero-length contact still visible");
        trace.life=0;r::append_pulse_trace(immediate,trace,budget);
        check(immediate.boxes.size()==3,"expired trace absent");
        PulseOrb orb{{0,2,0},{0,2,1},{0,0,1},10,25};
        for(double alpha:{-1.0,0.0,0.5,1.0,2.0}){
            r::Batches frame;r::append_pulse_orb(frame,orb,alpha,budget);
            check(frame.boxes.size()==3&&norm(center(frame.boxes.front())-Vec3{0,2,std::clamp(alpha,0.0,1.0)})<1e-6,"interpolated orb core and tail");
            for(const auto& instance:frame.boxes)check(r::valid_instance_attributes(instance),"finite effect instances");
        }
        r::Batches stress;r::PulseEffectBudget limit;trace.start={0,2,0};trace.life=0.12;
        for(int i=0;i<128;++i)r::append_pulse_trace(stress,trace,limit);
        for(int i=0;i<64;++i)r::append_pulse_orb(stress,orb,0.5,limit);
        check(stress.boxes.size()==128+64+r::PulseEffectBudget::maximum&&limit.remaining==0,"global extra instance cap preserves base markers");
        r::Batches invalid;r::PulseEffectBudget guard;orb.remaining=0;r::append_pulse_orb(invalid,orb,0.5,guard);
        trace.life=std::numeric_limits<double>::quiet_NaN();r::append_pulse_trace(invalid,trace,guard);
        check(invalid.boxes.empty()&&guard.remaining==r::PulseEffectBudget::maximum,"invalid effects do not consume budget");
    }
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
    Ground g;auto f=Heightfield::create(2,2,10,-3,2,{0,1,2,4},{Surface::mud});
    check(bool(f),"heightfield");g.field=std::make_shared<Heightfield>(*f);g.height=1;
    auto mesh=r::terrain_mesh(g);check(mesh&&mesh->indices.size()==6,"terrain triangles");
    for(unsigned material=0;material<6;++material){
        Ground flat;flat.base=static_cast<Surface>(material);
        auto tile=r::terrain_mesh(flat,8);check(tile&&tile->vertices.size()==6,"flat material fixture");
        for(const auto& vertex:tile->vertices)check(vertex.chart==r::terrain_chart(flat.base)&&
            vertex.uv==r::terrain_uv(vertex.position,vertex.chart),"flat terrain material mapping");
    }
    for(std::size_t i=0;i<mesh->vertices.size();i+=3){
        const auto& a=mesh->vertices[i];const auto& b=mesh->vertices[i+1];const auto& c=mesh->vertices[i+2];
        auto p=(a.position+b.position+c.position)/3;auto sample=g.sample(p);
        check(near(p.y,sample.height)&&dot(a.normal,sample.normal)>0.999,"terrain parity");
    }
    {
        Ground terrain_ground;terrain_ground.height=1.5;
        constexpr std::size_t nx=35,nz=18;
        std::vector<double> heights(nx*nz);
        std::vector<Surface> materials((nx-1)*(nz-1));
        for(std::size_t iz=0;iz<nz;++iz)for(std::size_t ix=0;ix<nx;++ix)
            heights[iz*nx+ix]=std::sin(double(ix)*0.3)*std::cos(double(iz)*0.2)*5;
        for(std::size_t k=0;k<materials.size();++k)materials[k]=static_cast<Surface>(k%6);
        auto field=Heightfield::create(nx,nz,-34,-16,2,heights,materials);
        check(bool(field),"rectangular terrain");
        terrain_ground.field=std::make_shared<Heightfield>(*field);
        auto chunks=r::terrain_chunks(terrain_ground);
        check(chunks&&chunks->size()==6,"partial rectangular terrain chunks");
        std::vector<unsigned> coverage(materials.size());
        std::size_t indices=0;
        for(const auto& chunk:*chunks){
            check(chunk.mesh.vertices.size()<=16*16*6&&chunk.mesh.indices.size()==chunk.mesh.vertices.size(),"bounded chunk mesh");
            indices+=chunk.mesh.indices.size();
            for(const auto& vertex:chunk.mesh.vertices){
                const auto p=vertex.position;
                check(p.x>=chunk.bounds.lower.x&&p.x<=chunk.bounds.upper.x&&p.y>=chunk.bounds.lower.y&&p.y<=chunk.bounds.upper.y&&p.z>=chunk.bounds.lower.z&&p.z<=chunk.bounds.upper.z,"terrain bounds cover vertices");
                check(near(p.y,terrain_ground.sample(p).height),"terrain shared edge height");
            }
            for(std::size_t k=0;k<chunk.mesh.vertices.size();k+=3){
                const auto& a=chunk.mesh.vertices[k];const auto& c=chunk.mesh.vertices[k+1];const auto& e=chunk.mesh.vertices[k+2];
                const auto p=(a.position+c.position+e.position)/3;
                const auto ground_sample=terrain_ground.sample(p);
                check(near(p.y,ground_sample.height)&&dot(a.normal,ground_sample.normal)>0.999,"chunk physics parity");
                for(const auto* vertex:{&a,&c,&e}){
                    const auto vx=static_cast<std::size_t>(std::lround((vertex->position.x+34)/2));
                    const auto vz=static_cast<std::size_t>(std::lround((vertex->position.z+16)/2));
                    const auto style=r::terrain_grid_style(terrain_ground,vx,vz);
                    check(vertex->chart==r::terrain_chart(ground_sample.surface)&&
                        vertex->uv==r::terrain_uv(vertex->position,vertex->chart)&&norm(vertex->color-style.color)<1e-9&&
                        vertex->texture_strength==style.texture_strength,"terrain chart, shared style and UV phase");
                }
                const auto ix=static_cast<std::size_t>((p.x+34)/2),iz=static_cast<std::size_t>((p.z+16)/2);
                check(ix<nx-1&&iz<nz-1,"triangle in expected cell");++coverage[iz*(nx-1)+ix];
            }
        }
        check(indices==materials.size()*6&&std::all_of(coverage.begin(),coverage.end(),[](auto n){return n==2;}),"all cells covered exactly twice");
        const r::Matrix unit_clip{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        auto planes=r::clip_planes(unit_clip);
        check(!r::terrain_outside_frustum({{-1,-1,-1},{1,1,1}},planes)&&!r::terrain_outside_frustum({{1,0,0},{2,1,1}},planes),"touching chunks retained");
        check(r::terrain_outside_frustum({{2,0,0},{3,1,1}},planes)&&r::terrain_outside_frustum({{-1,-1,-4},{1,1,-2}},planes),"offscreen and near-clipped chunks rejected");
        planes[0].v[0]=std::numeric_limits<double>::quiet_NaN();
        check(!r::terrain_outside_frustum({{2,0,0},{3,1,1}},planes),"invalid clip retains terrain");
        auto flat_chunks=r::terrain_chunks(Ground{});
        check(flat_chunks&&flat_chunks->size()==1&&flat_chunks->front().mesh.indices.size()==6,"flat terrain fallback");
        check(!r::terrain_chunks(Ground{},0),"invalid terrain extent rejected");
        auto maximum=Heightfield::create(129,129,0,0,1,std::vector<double>(129*129));
        check(bool(maximum),"maximum heightfield");
        Ground max_ground;max_ground.field=std::make_shared<Heightfield>(*maximum);
        auto max_chunks=r::terrain_chunks(max_ground);
        check(max_chunks&&max_chunks->size()==r::max_terrain_chunks,"maximum chunk budget");
        check(std::all_of(max_chunks->begin(),max_chunks->end(),[](const auto& c){
            return c.coarse&&c.coarse->indices.size()*2==c.mesh.indices.size()&&c.lod_error==0;
        }),"flat field halves terrain triangles");
        check(std::none_of(chunks->begin(),chunks->end(),[](const auto& c){return c.coarse.has_value();}),"mixed materials retain fine triangles");
    }
    {
        Ground lod_ground;std::vector<double> heights(33*33);
        for(std::size_t z=0;z<33;++z)for(std::size_t x=0;x<33;++x)
            heights[z*33+x]=0.1*double(x)-0.07*double(z);
        auto field=Heightfield::create(33,33,-16,-16,1,heights);
        check(bool(field),"LOD planar field");lod_ground.field=std::make_shared<Heightfield>(*field);
        auto chunks=r::terrain_chunks(lod_ground);
        check(chunks&&chunks->size()==4,"LOD chunk count");
        for(const auto& chunk:*chunks){
            check(chunk.coarse&&chunk.coarse->indices.size()*2==chunk.mesh.indices.size()&&chunk.lod_error<1e-9,"planar LOD exact reduction");
            // Every border vertex exists on both sides of any full/coarse seam.
            for(const auto& v:chunk.mesh.vertices){
                const auto p=v.position;
                if(p.x!=chunk.bounds.lower.x&&p.x!=chunk.bounds.upper.x&&p.z!=chunk.bounds.lower.z&&p.z!=chunk.bounds.upper.z)continue;
                check(std::any_of(chunk.coarse->vertices.begin(),chunk.coarse->vertices.end(),[&](const auto& c){return norm(c.position-p)<1e-9;}),"LOD perimeter samples preserved");
            }
            for(std::size_t i=0;i<chunk.coarse->vertices.size();i+=3){
                const auto& a=chunk.coarse->vertices[i];const auto& b=chunk.coarse->vertices[i+1];const auto& c=chunk.coarse->vertices[i+2];
                const auto p=(a.position+b.position+c.position)/3;
                auto sample=lod_ground.sample(p);
                check(near(p.y,sample.height)&&dot(a.normal,sample.normal)>0.999,"planar coarse physics parity");
                for(const auto* vertex:{&a,&b,&c})check(vertex->chart==r::terrain_chart(sample.surface)&&
                    vertex->uv==r::terrain_uv(vertex->position,vertex->chart),"coarse UV parity");
            }
        }
        r::OrbitCamera camera;camera.target={0,0,0};camera.pitch=0.7;camera.distance=180;
        auto far=camera.matrix(1);check(bool(far),"LOD far camera");
        check(r::terrain_lod_allowed(chunks->front().bounds,*far,128,128,0.2),"far low projected error");
        check(!r::terrain_lod_allowed(chunks->front().bounds,*far,8192,8192,0.4),"high resolution error guard");
        camera.distance=5;auto close=camera.matrix(1);check(bool(close)&&!r::terrain_lod_allowed(chunks->front().bounds,*close,128,128,0),"near detail guard");
        const r::Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        check(!r::terrain_lod_allowed(chunks->front().bounds,identity,128,128,0),"orthographic full detail");
        auto invalid=*far;invalid[0]=std::numeric_limits<float>::quiet_NaN();
        check(!r::terrain_lod_allowed(chunks->front().bounds,invalid,128,128,0),"invalid projection full detail");
        r::Mesh patch;double error=0;
        check(!r::append_coarse_terrain_patch(patch,Ground{},0,0,error)&&!r::append_coarse_terrain_patch(patch,lod_ground,32,0,error),"invalid coarse patch rejected");
        heights[2*33+2]+=5;
        field=Heightfield::create(33,33,-16,-16,1,heights);
        check(bool(field),"sharp LOD fixture");lod_ground.field=std::make_shared<Heightfield>(*field);
        check(!r::append_coarse_terrain_patch(patch,lod_ground,0,0,error)&&patch.indices.empty(),"sharp peak retains full mesh");
        heights[2*33+2]-=5;heights[2*33+2]+=0.02;
        field=Heightfield::create(33,33,-16,-16,1,heights);
        check(bool(field),"smooth LOD fixture");lod_ground.field=std::make_shared<Heightfield>(*field);
        check(r::append_coarse_terrain_patch(patch,lod_ground,0,0,error)&&patch.indices.size()==48&&error>=0.02&&error<=0.041,"smooth patch bounded simplification");
    }
    {
        Ground blend;std::vector<Surface> materials(32*32,Surface::sand);
        for(unsigned z=0;z<32;++z)for(unsigned x=0;x<16;++x)materials[z*32+x]=Surface::grass;
        blend.field=std::make_shared<Heightfield>(*Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33),materials));
        auto mesh=r::terrain_mesh(blend);auto chunks=r::terrain_chunks(blend);
        check(mesh&&chunks&&mesh->indices.size()==32u*32u*6u,"transition geometry unchanged");
        const auto edge=r::terrain_grid_style(blend,16,16);
        const auto expected=(r::surface_color(Surface::grass)+r::surface_color(Surface::sand))/2;
        check(norm(edge.color-expected)<1e-9&&edge.texture_strength==0,"shared transition vertex color and contrast");
        check(r::terrain_grid_style(blend,15,16).texture_strength==1&&r::terrain_grid_style(blend,17,16).texture_strength==1,"interior textures retained");
        for(const auto& chunk:*chunks)for(const auto& v:chunk.mesh.vertices)if(v.position.x==0)
            check(norm(v.color-expected)<1e-9&&v.texture_strength==0,"cross-chunk edge exact parity");
        r::Mesh rejected;double error=0;
        check(!r::append_coarse_terrain_patch(rejected,blend,12,12,error)&&rejected.indices.empty(),"LOD preserves transition boundary");
        check(r::append_coarse_terrain_patch(rejected,blend,4,4,error),"uniform distant patch still coarsens");
        check(blend.sample({-0.01,0,0}).surface==Surface::grass&&blend.sample({0.01,0,0}).surface==Surface::sand,"physical surface remains discrete");
    }
    {
        Ground shore;
        std::vector<double> heights(17*17);
        for(unsigned z=0;z<17;++z)for(unsigned x=0;x<17;++x)heights[z*17+x]=(double(x)-8)*0.25;
        shore.field=std::make_shared<Heightfield>(*Heightfield::create(17,17,-8,-8,1,heights,std::vector<Surface>(16*16,Surface::sand)));
        shore.water={{-8,-8,8,8,0}};
        check(r::terrain_wetness(shore,{-2,-0.5,0})==1,"submerged sand full wetness");
        const auto bank=r::terrain_wetness(shore,{0,0,0});
        check(bank>0&&bank<1&&r::terrain_wetness(shore,{4,1,0})==0,"bounded bank fade");
        const auto wet=r::terrain_grid_style(shore,6,8),dry=r::terrain_grid_style(shore,12,8);
        check(norm(wet.color-r::surface_color(Surface::sand)*0.66)<1e-9&&norm(dry.color-r::surface_color(Surface::sand))<1e-9,"wet sand tint");
        check(wet.texture_strength==1&&dry.texture_strength==1,"wetness independent of contrast");
        auto empty=shore;empty.water[0].level=-10;
        check(r::terrain_wetness(empty,{-2,-0.5,0})==0,"dry rectangle does not wet terrain");
        auto finite_pool=shore;finite_pool.water={{-8,-8,-2,8,0}};
        check(r::terrain_wetness(finite_pool,{-1,-0.25,0})>0&&r::terrain_wetness(finite_pool,{0,0,0})==0,"finite water edge fade");
        check(shore.sample({-2,0,0}).surface==Surface::sand&&shore.water_at({-2,0,0})->depth==0.5,"wet rendering never changes physics");
    }
    {
        Ground wet;wet.field=std::make_shared<Heightfield>(*Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33,-2)));
        wet.water={{-3.5,-4.5,4.5,3.5,0}};
        auto chunks=r::terrain_chunks(wet);check(chunks&&chunks->size()==4,"water chunks");
        double area=0;std::size_t water_triangles=0;
        for(const auto& chunk:*chunks){
            check(!chunk.coarse,"water map retains exact shoreline geometry");
            for(std::size_t i=0;i<chunk.mesh.vertices.size();i+=3){
                const auto& a=chunk.mesh.vertices[i];const auto& b=chunk.mesh.vertices[i+1];const auto& c=chunk.mesh.vertices[i+2];
                if(a.position.y!=0||b.position.y!=0||c.position.y!=0)continue;
                ++water_triangles;area+=norm(cross(b.position-a.position,c.position-a.position))*0.5;
                const auto p=(a.position+b.position+c.position)/3;
                check(wet.water_at(p).has_value()&&a.normal.y>0.999,"water surface footprint and normal");
            }
        }
        check(water_triangles>0&&near(area,64),"water footprint exact across chunks");
        auto archive=cv::replay::encode_ground(wet);check(bool(archive),"wet replay ground");
        auto restored=cv::replay::decode_ground(*archive);
        check(restored&&restored->water==wet.water&&restored->water_at({0,0,0})->depth==2,"wet replay ground roundtrip");
        archive->pop_back();check(!cv::replay::decode_ground(*archive),"truncated water extension rejected");
        Ground slope;slope.field=std::make_shared<Heightfield>(*Heightfield::create(2,2,0,0,2,{-1,1,-1,1}));
        slope.water={{0,0,2,2,0}};
        auto shoreline=r::terrain_mesh(slope);check(bool(shoreline),"sloped shoreline mesh");
        double wet_area=0;
        for(std::size_t i=6;i<shoreline->vertices.size();i+=3){
            // Cell terrain is emitted first, followed by water geometry.
            const auto a=shoreline->vertices[i].position,b=shoreline->vertices[i+1].position,c=shoreline->vertices[i+2].position;
            check(a.y==0&&b.y==0&&c.y==0&&a.x<=1&&b.x<=1&&c.x<=1,"no water above dry bank");
            wet_area+=norm(cross(b-a,c-a))*0.5;
        }
        check(near(wet_area,1.998),"shoreline clipped to original terrain");
    }
    {
        Ground g;auto field=Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33,-2),std::vector<Surface>(32*32,Surface::grass));
        check(bool(field),"vegetation field");g.field=std::make_shared<Heightfield>(*field);
        const std::vector<Plant> plants{{PlantKind::tree,16384,16384,3},{PlantKind::bush,49152,16384,6},{PlantKind::grass,49152,49152,8}};
        auto set=PlantSet::create(plants);check(bool(set),"vegetation set");
        g.vegetation=std::make_shared<const PlantSet>(*set);
        auto chunks=r::terrain_chunks(g);check(chunks&&chunks->size()==4,"plant chunk count");
        std::size_t full=0,far=0,occupied=0;
        for(const auto& chunk:*chunks){
            full+=chunk.vegetation.indices.size()/3;far+=chunk.vegetation_far.indices.size()/3;
            if(!chunk.vegetation.vertices.empty())++occupied;
            for(const auto& v:chunk.vegetation.vertices){
                const auto p=v.position;
                check(finite(p)&&finite(v.normal)&&p.x>=chunk.vegetation_bounds.lower.x&&p.x<=chunk.vegetation_bounds.upper.x&&
                    p.y>=chunk.vegetation_bounds.lower.y&&p.y<=chunk.vegetation_bounds.upper.y&&p.z>=chunk.vegetation_bounds.lower.z&&p.z<=chunk.vegetation_bounds.upper.z,"vegetation bounds");
            }
        }
        check(occupied==3&&full==58&&far==32,"unique plant ownership and LOD triangle budget");
        auto instances_only=r::terrain_chunks(g,32,false);
        check(instances_only&&instances_only->size()==chunks->size(),"instance-only chunk layout");
        std::array<std::vector<r::PackedInstance>,r::plant_mesh_count> batches;
        std::size_t placed=0;
        for(const auto& chunk:*instances_only){
            check(chunk.vegetation.vertices.empty()&&chunk.vegetation_far.vertices.empty(),"no duplicated baked vegetation");
            for(const auto& plant:chunk.plants){++placed;r::append_plant_instances(batches,plant,false);}
        }
        check(placed==3&&batches[r::trunk_near].size()==1&&batches[r::canopy_near].size()==1&&
            batches[r::bush_near].size()==1&&batches[r::grass_near].size()==1,"instance grouping");
        std::size_t shared=0;
        for(unsigned slot=0;slot<r::plant_mesh_count;++slot){
            auto proto=r::plant_prototype(static_cast<r::PlantMeshSlot>(slot));
            check(!proto.vertices.empty()&&proto.vertices.size()==proto.indices.size(),"valid shared prototype");
            shared+=proto.vertices.size();
            for(const auto& vertex:proto.vertices)check(std::isfinite(vertex.uv[0])&&std::isfinite(vertex.uv[1]),"plant UV finite");
        }
        check(shared==270,"fixed seven-prototype vertex budget");
        // Compare transformed positions and tinted colors against the
        // old baked geometry for all variants and both detail levels.
        for(unsigned kind=0;kind<4;++kind)for(unsigned variant=0;variant<16;++variant)for(bool reduced:{false,true}){
            Plant plant{static_cast<PlantKind>(kind),0,0,variant};
            const Vec3 origin{7,2,-3};
            r::Mesh baked;r::append_plant(baked,origin,plant,reduced);
            std::array<std::vector<r::PackedInstance>,r::plant_mesh_count> groups;
            r::append_plant_instances(groups,r::plant_instance(origin,plant),reduced);
            std::size_t cursor=0;
            for(unsigned slot=0;slot<r::plant_mesh_count;++slot)for(const auto& instance:groups[slot]){
                auto proto=r::plant_prototype(static_cast<r::PlantMeshSlot>(slot));
                const auto& m=instance.model;
                for(const auto& v:proto.vertices){
                    check(cursor<baked.vertices.size(),"plant prototype cursor");
                    const Vec3 actual{m[0]*v.position.x+m[4]*v.position.y+m[8]*v.position.z+m[12],
                        m[1]*v.position.x+m[5]*v.position.y+m[9]*v.position.z+m[13],
                        m[2]*v.position.x+m[6]*v.position.y+m[10]*v.position.z+m[14]};
                    const Vec3 color{v.color.x*instance.color[0],v.color.y*instance.color[1],v.color.z*instance.color[2]};
                    const auto& ref=baked.vertices[cursor++];
                    check(norm(actual-ref.position)<2e-6&&norm(color-ref.color)<2e-6,"instanced plant geometry and tint parity");
                }
            }
            check(cursor==baked.vertices.size()&&cursor/3==r::plant_triangles(plant.kind,reduced),"plant triangle parity");
        }
        auto bytes=cv::replay::encode_ground(g);check(bool(bytes),"plant replay encoding");
        auto copy=cv::replay::decode_ground(*bytes);check(copy&&copy->vegetation&&copy->vegetation->plants()==plants,"plant replay roundtrip");
        bytes->pop_back();check(!cv::replay::decode_ground(*bytes),"truncated plants rejected");
        g.water={{-16,-16,0,0,0}};
        chunks=r::terrain_chunks(g);check(chunks&&chunks->front().vegetation.indices.empty(),"submerged plant suppressed");
        auto wet=cv::replay::encode_ground(g);check(bool(wet),"combined water plant replay");
        copy=cv::replay::decode_ground(*wet);check(copy&&copy->water==g.water&&copy->vegetation&&copy->vegetation->plants()==plants,"combined extensions");
        auto duplicate=plants;duplicate.push_back(plants.front());check(!PlantSet::create(duplicate),"duplicate plant rejected");
        auto invalid=plants;invalid.front().u=65536;check(!PlantSet::create(invalid),"invalid plant coordinate rejected");
        invalid=plants;invalid.front().kind=static_cast<PlantKind>(4);check(!PlantSet::create(invalid),"invalid plant kind rejected");
        check(!PlantSet::create(std::vector<Plant>(max_plants+1)),"plant budget rejected");
        std::vector<Plant> excessive;
        for(unsigned i=0;i<=max_solid_trees;++i)excessive.push_back({PlantKind::solid_tree,i,0,0});
        check(!PlantSet::create(excessive),"solid tree budget rejected");
        r::Mesh canopy,decorative;
        r::append_plant(canopy,{0,0,0},{PlantKind::solid_tree,0,0,0},false);
        r::append_plant(decorative,{0,0,0},{PlantKind::tree,0,0,0},false);
        check(canopy.indices.size()/3==24&&decorative.indices.size()/3==36,"physical canopy does not duplicate trunk");
    }
    auto b=Body::box({0,3,0},{1,1,1},10);
    check(b&&b->reset({{0,3,0},{}},{12,0,0})&&b->step(1.0/120,{},std::nullopt),"interpolation setup");
    check(near(r::interpolated(*b,0.5).center.x,0.05),"interpolated position");
    cv::domain::Blueprint d;
    auto add=[&](const char* kind,cv::vehicle::Cell p){auto id=d.next_id;check(cv::domain::add_part(d,kind,p)==cv::domain::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0});auto connector=add("block",{0,1,1});auto motor=add("motor",{0,1,2});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});add("wheel_free",{-1,1,2});add("wheel_free",{1,1,2});
    d.parts.front().settings["paint"]={{"value",2.0}};
    auto v=Vehicle::create(d);check(bool(v),"vehicle");
    check(v->add_prop({80,PropKind::barrel,{4,1,4},{0.5,0.7,0.5},20,{}})&&v->add_obstacle(90,{8,1,8},{1,1,1}),"props");
    check(bool(v->add_rope(v->root_id(),80,v->body().pose().center,{4,1,4},8)),"rope");
    auto scene=r::capture(*v);auto batches=r::batches(scene);
    {auto wire=cv::net::encode_visual_snapshot({1,1,scene});check(bool(wire),"mount snapshot encodes");
        auto decoded=cv::net::decode_visual_snapshot(*wire);check(decoded&&decoded->scene.wheel_mounts.size()==scene.wheel_mounts.size(),"mount snapshot roundtrip");
        auto bad=scene;bad.wheel_mounts.front().key.id=100000000;check(!cv::net::encode_visual_snapshot({1,1,bad}),"reject unbound wheel mount");}
    check(scene.wheel_mounts.size()==v->wheels().size(),"one attached visual suspension per wheel");
    for(const auto& mount:scene.wheel_mounts)check(near(norm(mount.attachment-mount.mount),0.5)&&norm(mount.hub-mount.mount)>0,"actual face to hub geometry");
    {auto low=r::scene_batches(scene,r::SpringStyle::simple,false);check(low.boxes.size()>=batches.boxes.size()+scene.wheel_mounts.size()*3,"mounts visible in low detail");}
    {
        for(const auto& spec:cv::domain::specs)for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw){
            const cv::vehicle::Cell anchor{1,2,3};
            std::vector<cv::vehicle::Cell> expected,visited;
            for(int x=-(spec.size.x/2);x<=spec.size.x/2;++x)
                for(int y=0;y<spec.size.y;++y)for(int z=0;z<spec.size.z;++z)
                    expected.push_back(cv::vehicle::add(anchor,cv::vehicle::transform(cv::domain::bases[yaw],{x,y,z})));
            cv::domain::for_each_footprint(spec,anchor,yaw,[&](auto c){visited.push_back(c);});
            check(visited==expected&&cv::domain::footprint(spec,anchor,yaw)==expected,"visitor canonical footprint");
        }
        unsigned visited=0;
        cv::domain::for_each_footprint(cv::domain::specs.front(),{},24,[&](auto){++visited;});
        check(visited==0,"invalid footprint orientation");
        r::Scene scratch;
        scratch.instances.reserve(256);scratch.ropes.reserve(32);scratch.springs.reserve(32);scratch.actuator_rods.reserve(32);
        const auto cap=scratch.instances.capacity(),rope_cap=scratch.ropes.capacity();
        r::OrbitCamera camera;
        r::CaptureScratch lookup;
        lookup.rebuild(v->world(),0);
        const auto pose_capacity=lookup.poses.capacity();
        for(double alpha:{0.0,0.5,1.0}){
            lookup.rebuild(v->world(),alpha);
            const auto prior=r::capture_poses(v->world(),alpha);
            for(const auto& [id,pose]:prior){
                check(lookup.poses.contains(id)&&lookup.poses.get(id)==&lookup.poses.at(id)&&norm(lookup.poses.at(id).center-pose.center)<1e-12,"flat pose parity");
            }
            check(!lookup.poses.contains(0)&&!lookup.poses.get(0)&&!r::pose_if(prior,0)&&lookup.poses.capacity()==pose_capacity,"flat pose reuse and missing ID");
            r::Scene reference;
            std::set<BodyId> owners;
            r::capture_vehicle(reference,*v,prior,alpha,owners);
            r::capture_environment(reference,v->world(),prior,owners);
            r::sort_scene(reference);
            r::capture_into(scratch,*v,alpha,&lookup);
            const auto old_bytes=cv::replay::encode_sample({0,0,0,camera,reference});
            const auto new_bytes=cv::replay::encode_sample({0,0,0,camera,scratch});
            check(old_bytes&&new_bytes&&*old_bytes==*new_bytes,"flat capture reference parity");
            check(lookup.wheels.empty()&&lookup.owned.size()==owners.size(),"no retained wheel pointers");
            // Compare cached bases and positions with direct calculations,
            // not another invocation of the optimized capture.
            for(const auto& part:v->design().parts){
                const auto owner=v->part_owner(part.id);
                check(bool(owner),"fixture owner");
                const auto& pose=prior.at(*owner);
                const auto basis=r::axes(pose.rotation);
                const auto visual=r::part_visual_axes(part.yaw,pose.rotation);
                const auto* spec=cv::domain::find_spec(part.kind);
                if(spec->has(cv::domain::Flag::wheel))continue;
                std::uint32_t piece=0;
                cv::domain::for_each_footprint(*spec,part.anchor,part.yaw,[&](auto cell){
                    const auto key=r::Key{r::Kind::part,part.id,piece++};
                    const auto it=std::find_if(scratch.instances.begin(),scratch.instances.end(),[&](const auto& item){return item.key==key;});
                    check(it!=scratch.instances.end(),"captured footprint piece");
                    check(norm(it->shape.center-r::at_design(*v->world().body(*owner),pose,{double(cell.x),double(cell.y),double(cell.z)}))<1e-12,"direct pose center parity");
                    for(unsigned axis=0;axis<3;++axis){
                        check(norm(it->shape.axes[axis]-basis[axis])<1e-12,"cached rigid basis parity");
                        check(norm(it->visual_axes[axis]-visual[axis])<1e-12,"cached visual basis parity");
                    }
                });
            }
            check(scratch.ropes.size()==1,"captured rope count");
            const auto& rope=v->world().ropes().front();
            check(norm(scratch.ropes[0].a-r::at_local(prior.at(rope.a),rope.local_a))<1e-12&&
                norm(scratch.ropes[0].b-r::at_local(prior.at(rope.b),rope.local_b))<1e-12,"direct rope endpoints parity");
            r::Scene player_scene;
            player_scene.instances.push_back({});
            std::set<BodyId> player_owners;
            r::capture_vehicle(player_scene,*v,prior,alpha,player_owners,42);
            check(player_scene.instances.front().key.player==0&&player_scene.instances.size()>1,"existing scene unaffected");
            for(std::size_t k=1;k<player_scene.instances.size();++k)check(player_scene.instances[k].key.player==42,"player ID assigned at emission");
        }
        for(double alpha:{0.0,0.5,1.0}){
            const auto expected=r::capture(*v,alpha);
            scratch.actuator_rods.push_back({{1,2,3},{4,5,6}});
            r::capture_into(scratch,*v,alpha);
            const auto a=cv::replay::encode_sample({0,0,0,camera,expected});
            const auto b=cv::replay::encode_sample({0,0,0,camera,scratch});
            check(a&&b&&*a==*b,"reused capture replay byte parity");
            check(scratch.actuator_rods.size()==expected.actuator_rods.size()&&scratch.instances.capacity()==cap&&scratch.ropes.capacity()==rope_cap,"capture clears stale data and reuses capacity");
        }
    }
    check(scene.instances.size()==9&&batches.boxes.size()==4&&batches.cylinders.size()==5&&scene.ropes.size()==1,"batches");
    check(std::any_of(scene.instances.begin(),scene.instances.end(),[&](const auto& i){return i.key.kind==r::Kind::part&&i.key.id==cab&&norm(i.color-cv::domain::paint_palette[2])<1e-8;}),"runtime paint color");
    auto detailed=r::batches(scene,0,true);
    check(detailed.boxes.size()>batches.boxes.size()&&detailed.cylinders.size()>batches.cylinders.size(),"detailed local model pack expands geometry");
    check(r::batches(scene).boxes==batches.boxes&&r::batches(scene).cylinders==batches.cylinders,"legacy mode unchanged");
    const auto textures=r::material_pixels_data();
    check(textures==r::material_pixels_data(),"deterministic material pixels");
    std::uint32_t seed=0x5d931a7bu;
    for(std::size_t p=0;p<r::material_pixels;++p){
        seed=1664525u*seed+1013904223u;
        check(textures[p]==64u+(seed>>25),"legacy texture byte parity");
    }
    for(unsigned a=0;a<r::material_layers;++a)for(unsigned b=a+1;b<r::material_layers;++b)
        check(!std::equal(textures.begin()+a*r::material_pixels,textures.begin()+(a+1)*r::material_pixels,textures.begin()+b*r::material_pixels),"distinct material tiles");
    unsigned supported=0;
    std::set<unsigned> used_materials;
    for(const auto& spec:cv::domain::specs){
        r::Instance instance{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec.color,spec.id};
        r::Batches model;
        if(!r::detailed_part(model,instance))continue;
        ++supported;
        check(!model.boxes.empty()||!model.cylinders.empty(),"model nonempty");
        check(model.boxes.size()+model.cylinders.size()<=16,"bounded first model pack");
        for(const auto* group:{&model.boxes,&model.cylinders})for(const auto& p:*group){
            for(float x:p.model)check(std::isfinite(x),"finite model transform");
            for(float x:p.normal)check(std::isfinite(x),"finite normal transform");
            check(p.material>=1&&p.material<r::material_layers&&std::floor(p.material)==p.material,"valid detailed material");
            used_materials.insert(static_cast<unsigned>(p.material));
        }
        // Every supported model must remain inside its complete footprint
        // for every legal orientation. The origin is the first occupied
        // cell, so its local interval is [-0.5,size-0.5] on each axis.
        for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw){
            instance.visual_axes=r::part_visual_axes(yaw);
            r::Batches oriented;
            check(r::detailed_part(oriented,instance),"rotated model");
            for(bool cylinder:{false,true}){
                const auto mesh=r::primitive(cylinder?ShapeKind::prism24:ShapeKind::box);
                for(const auto& p:cylinder?oriented.cylinders:oriented.boxes){
                    for(const auto& v:mesh.vertices){
                        const auto x=v.position;
                        const Vec3 point{p.model[0]*x.x+p.model[4]*x.y+p.model[8]*x.z+p.model[12],
                            p.model[1]*x.x+p.model[5]*x.y+p.model[9]*x.z+p.model[13],
                            p.model[2]*x.x+p.model[6]*x.y+p.model[10]*x.z+p.model[14]};
                        const auto& axes=instance.visual_axes;
                        const Vec3 q{dot(point,axes[0]),dot(point,axes[1]),dot(point,axes[2])};
                        check(q.x>=-0.500001&&q.y>=-0.500001&&q.z>=-0.500001&&
                              q.x<=spec.size.x-0.499999&&q.y<=spec.size.y-0.499999&&q.z<=spec.size.z-0.499999,"model inside footprint envelope");
                    }
                }
            }
        }
    }
    check(supported==cv::domain::specs.size()&&used_materials.size()==static_cast<unsigned>(r::Material::foliage)-1&&!used_materials.contains(static_cast<unsigned>(r::Material::foliage)),"full vehicle catalog material coverage; foliage reserved for terrain");
    // Cache is catalog-bounded, paint independent and produces the same
    // geometry as the direct generator, including arbitrary body rotation.
    {
        const auto& models=r::local_model_catalog();
        unsigned cached=0;
        const auto same=[](const r::Batches& a,const r::Batches& b){
            for(const auto& pair:std::array<std::pair<const std::vector<r::PackedInstance>*,const std::vector<r::PackedInstance>*>,2>{{{&a.boxes,&b.boxes},{&a.cylinders,&b.cylinders}}}){
                if(pair.first->size()!=pair.second->size())return false;
                for(std::size_t k=0;k<pair.first->size();++k){
                    const auto& x=(*pair.first)[k];const auto& y=(*pair.second)[k];
                    if(x.material!=y.material)return false;
                    for(unsigned n=0;n<16;++n)if(!near(x.model[n],y.model[n],2e-6))return false;
                    for(unsigned n=0;n<9;++n)if(!near(x.normal[n],y.normal[n],2e-5))return false;
                    for(unsigned n=0;n<3;++n)if(!near(x.color[n],y.color[n],1e-6))return false;
                }
            }
            return true;
        };
        for(std::size_t k=0;k<cv::domain::specs.size();++k){
            const auto& spec=cv::domain::specs[k];
            check(models[k].valid==r::cacheable_model(spec),"exact static cache coverage");
            if(models[k].valid){++cached;check(models[k].pieces.size()<=16,"bounded local recipe");}
            for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw)for(auto color:{Vec3{0,0,0},Vec3{1,1,1},Vec3{0.12,0.57,0.91}}){
                r::Instance i{{r::Kind::part,1,0},1,{{2.25,-1.7,3.8},{0.5,0.5,0.5}},color,spec.id,
                    r::part_visual_axes(yaw,rotation_delta({0.3,-0.5,0.2},0.8))};
                i.grip_closed=true;i.electrical_level=0.37;i.motion_level=0.81;
                r::Batches direct,cached_model;
                check(r::detailed_part(direct,i)&&r::cached_detailed_part(cached_model,i)&&same(direct,cached_model),"cached/direct geometry and paint parity");
            }
        }
        check(cached>=40&&cached<models.size()&& &models==&r::local_model_catalog(),"one immutable bounded catalog");
    }
    // Compare mechanical models with identical colors/material-independent
    // geometry so that catalog variants do not rely on color alone.
    const auto shape_for=[&](std::string_view id,bool closed=false){
        r::Instance i{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{0.5,0.5,0.5},id};
        i.grip_closed=closed;
        r::Batches b;
        check(r::detailed_part(b,i),"equipment model");
        std::vector<std::array<float,16>> result;
        for(const auto& p:b.boxes)result.push_back(p.model);
        for(const auto& p:b.cylinders)result.push_back(p.model);
        return result;
    };
    // Verify the visible powertrain details without depending on paint.
    const std::array<std::string_view,3> combustion{"motor_light","motor","motor_heavy"};
    const std::array<std::string_view,3> electric{"electric_motor_light","electric_motor","electric_motor_heavy"};
    for(std::size_t k=0;k<combustion.size();++k){
        r::Batches b;
        const auto* spec=cv::domain::find_spec(combustion[k]);
        check(r::detailed_part(b,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec->color,spec->id}),"combustion motor");
        check(b.boxes.size()==5+k&&b.cylinders.size()==4,"combustion rib and shaft count");
        check(std::count_if(b.cylinders.begin(),b.cylinders.end(),[](const auto& p){return std::abs(p.model[12])>0.44;})==2,"combustion exposed shaft ends");
        check(shape_for(combustion[k])!=shape_for(electric[k]),"electric and combustion distinct");
    }
    for(const auto* id:{"battery_light","battery","battery_large"}){
        const auto* spec=cv::domain::find_spec(id);
        r::Batches b;
        check(r::detailed_part(b,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec->color,spec->id}),"battery model");
        check(b.boxes.size()>=2&&b.cylinders.size()==2,"battery terminal geometry");
        const auto& lid=b.boxes[1];
        const double lid_top=lid.model[13]+std::abs(lid.model[5]);
        for(const auto& terminal:b.cylinders)
            check(terminal.model[13]-std::abs(terminal.model[5])<=lid_top+1e-6&&terminal.model[13]+std::abs(terminal.model[5])>lid_top,"battery terminal contacts lid");
    }
    // Generator saddle, filler and terminal seating; radiator port
    // exposure. These tests are geometry assertions, not a visual verdict.
    for(const auto* id:{"generator","generator_heavy"}){
        const auto* spec=cv::domain::find_spec(id);
        r::Batches model;
        check(r::detailed_part(model,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec->color,spec->id}),"generator model");
        const auto bottom=[](const auto& p){return p.model[13]-std::abs(p.model[5]);};
        const auto top=[](const auto& p){return p.model[13]+std::abs(p.model[5]);};
        check(model.boxes.size()>=7&&model.cylinders.size()==5,"generator hardware count");
        check(bottom(model.boxes[1])<top(model.boxes[0])&&top(model.boxes[1])>bottom(model.boxes[2]),"generator saddle joins engine to skid");
        check(model.boxes.size()+model.cylinders.size()<=16,"generator budget");
    }
    {
        const auto* spec=cv::domain::find_spec("radiator");
        r::Batches model;
        check(r::detailed_part(model,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec->color,spec->id}),"radiator model");
        check(model.boxes.size()==11&&model.cylinders.size()==4,"radiator fin rails and ports");
        const auto top=model.boxes[0].model[5];
        for(std::size_t k=2;k<4;++k){
            const auto& port=model.cylinders[k];
            check(std::abs(port.model[13])-std::abs(port.model[5])<top&&std::abs(port.model[13])+std::abs(port.model[5])>top+0.03,"radiator seated visible hose neck");
        }
    }
    {
        // A non-square damper must respect the narrower radial extent.
        r::Batches model;
        r::Instance link{{r::Kind::flex,1,0},0,{{0,0,0},{0.12,0.04,1}},{0.6,0.7,0.8}};
        r::append_editor_flex(model,link,cv::frame::FlexKind::damper);
        check(model.cylinders.size()==3,"damper hardware count");
        for(const auto& p:model.cylinders){
            const auto primitive=r::indexed_primitive(ShapeKind::prism24);
            for(const auto& v:primitive.vertices){
                const auto q=v.position;
                const double y=p.model[1]*q.x+p.model[5]*q.y+p.model[9]*q.z+p.model[13];
                check(std::abs(y)<=0.04+1e-6,"damper narrow cross section");
            }
        }
    }
    const std::array<std::string_view,10> equipment{"cargo","coupler","trailer_hitch","servo","servo_heavy","piston","piston_long","actuator_head","gripper","winch"};
    for(std::size_t i=0;i<equipment.size();++i)for(std::size_t k=i+1;k<equipment.size();++k)
        check(shape_for(equipment[i])!=shape_for(equipment[k]),"equipment distinct geometry");
    check(shape_for("gripper",true)!=shape_for("gripper",false),"grip state changes jaw geometry");
    const std::array<std::string_view,29> electronics{
        "pulse","rapid","heavy_pulse","turret","wire","switch","lamp",
        "sensor_distance","sensor_speed","sensor_tilt","sensor_position","sensor_charge",
        "logic_and","logic_or","logic_not","logic_compare","logic_timer","logic_input",
        "logic_xor","logic_nand","logic_nor","logic_add","logic_subtract","logic_multiply",
        "logic_min","logic_max","logic_latch","logic_edge","logic_constant"};
    for(std::size_t i=0;i<electronics.size();++i)for(std::size_t k=i+1;k<electronics.size();++k)
        check(shape_for(electronics[i])!=shape_for(electronics[k]),"M05 distinct geometry without paint");
    // Audit same-facing coplanar box faces in the canonical structural
    // models. Opposite-facing contact faces are allowed; a positive-area
    // same-facing overlap is a potential depth-buffer conflict.
    {
        const auto no_coplanar_overlap=[](const std::vector<r::PackedInstance>& boxes){
            for(std::size_t i=0;i<boxes.size();++i)for(std::size_t j=i+1;j<boxes.size();++j){
                const auto& first=boxes[i].model;
                const auto& second=boxes[j].model;
                std::array<double,3> c1{first[12],first[13],first[14]},c2{second[12],second[13],second[14]};
                std::array<double,3> h1{std::abs(first[0]),std::abs(first[5]),std::abs(first[10])},
                    h2{std::abs(second[0]),std::abs(second[5]),std::abs(second[10])};
                for(unsigned axis=0;axis<3;++axis)for(double sign:{-1.0,1.0}){
                    if(std::abs(c1[axis]+sign*h1[axis]-c2[axis]-sign*h2[axis])>1e-6)continue;
                    const auto overlap=[&](unsigned k){
                        return std::min(c1[k]+h1[k],c2[k]+h2[k])-std::max(c1[k]-h1[k],c2[k]-h2[k]);
                    };
                    if(overlap((axis+1)%3)>1e-6&&overlap((axis+2)%3)>1e-6)return false;
                }
            }
            return true;
        };
        // Negative control: overlapping equal-depth faces must be detected.
        r::Batches bad;
        const r::Instance fixture{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{0.5,0.5,0.5},"block"};
        bad.boxes.push_back(r::pack(fixture));bad.boxes.push_back(bad.boxes.front());
        check(!no_coplanar_overlap(bad.boxes),"coplanar audit negative control");
        for(const auto* id:{"block","light_block","reinforced_block","armor","armor_long","beam_2","beam_3","beam_5","crossbeam_3","pillar","platform"}){
            const auto* spec=cv::domain::find_spec(id);
            r::Batches model;
            check(r::detailed_part(model,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec->color,spec->id}),"structural audit model");
            check(model.cylinders.empty()&&no_coplanar_overlap(model.boxes),"structural same-facing planes");
            if(spec->id=="platform"){
                check(model.boxes.size()==8,"platform component budget");
                const auto& deck=model.boxes[0].model;
                const double bottom=deck[13]-std::abs(deck[5]);
                for(std::size_t k=5;k<8;++k){
                    const auto& rib=model.boxes[k].model;
                    check(rib[13]+std::abs(rib[5])>bottom,"platform rib contacts deck");
                }
            }
        }
        for(unsigned axis=0;axis<3;++axis){
            std::array<double,3> half{0.12,0.08,0.10};half[axis]=1.7;
            r::Batches beam;
            check(r::detailed_frame_beam(beam,{{r::Kind::beam,1,0},0,{{0,0,0},{half[0],half[1],half[2]}},{0.5,0.5,0.5}}),"freeform structural audit");
            check(beam.boxes.size()==5&&no_coplanar_overlap(beam.boxes),"freeform beam same-facing planes");
        }
    }
    // All occupied-cell proxies remain available in legacy batches. Only
    // the first emits a continuous detailed structural model, regardless
    // of orientation or scene order.
    for(const auto* id:{"beam_2","beam_3","beam_5","crossbeam_3","pillar","platform","armor_long"}){
        const auto& spec=*cv::domain::find_spec(id);
        for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw){
            r::Scene structure;
            const auto footprint=cv::domain::footprint(spec,{0,8,0},yaw);
            std::uint32_t piece=0;
            for(auto c:footprint)structure.instances.push_back({{r::Kind::part,1,piece++},0,
                {{double(c.x),double(c.y),double(c.z)},{0.5,0.5,0.5}},spec.color,spec.id,r::part_visual_axes(yaw)});
            check(footprint.size()>1,"multi-cell model fixture");
            const auto legacy=r::batches(structure);
            check(legacy.boxes.size()==footprint.size()&&legacy.cylinders.empty(),"legacy occupied cells preserved");
            r::Batches first;
            check(r::detailed_part(first,structure.instances.front()),"complete structural model");
            const auto model=r::batches(structure,0,true);
            check(model.boxes==first.boxes&&model.cylinders==first.cylinders,"one model per multi-cell part");
            std::reverse(structure.instances.begin(),structure.instances.end());
            const auto reversed=r::batches(structure,0,true);
            check(reversed.boxes==model.boxes&&reversed.cylinders==model.cylinders,"multi-cell model independent of snapshot order");
        }
    }
    for(unsigned axis=0;axis<3;++axis){
        const auto a=r::axes(rotation_delta({0,1,0},0.47));
        std::array<double,3> h{0.08,0.08,0.08};h[axis]=1.7;
        const r::Instance beam{{r::Kind::beam,1,0},0,{{1,2,3},{h[0],h[1],h[2]},a},{0.6,0.7,0.8}};
        r::Scene frame;frame.instances.push_back(beam);
        const auto simple=r::batches(frame),detailed=r::batches(frame,0,true);
        check(simple.boxes.size()==1&&detailed.boxes.size()==5&&detailed.cylinders.empty(),"freeform beam I-section");
        const auto mesh=r::primitive(ShapeKind::box);
        for(const auto& p:detailed.boxes)for(const auto& v:mesh.vertices){
            const auto x=v.position;
            const Vec3 point{p.model[0]*x.x+p.model[4]*x.y+p.model[8]*x.z+p.model[12]-1,
                p.model[1]*x.x+p.model[5]*x.y+p.model[9]*x.z+p.model[13]-2,
                p.model[2]*x.x+p.model[6]*x.y+p.model[10]*x.z+p.model[14]-3};
            for(unsigned k=0;k<3;++k)check(std::abs(dot(point,a[k]))<=h[k]+1e-6,"frame beam stays within oriented bounds");
        }
    }
    for(bool off:{false,true}){
        const auto wheel=[&](std::string_view id){
            r::Batches result;
            check(r::detailed_part(result,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{0.5,0.5,0.5},id}),"wheel variant");
            // Compare geometry alone, not palette or material.
            std::vector<std::array<float,16>> shape;
            for(const auto& p:result.boxes)shape.push_back(p.model);
            for(const auto& p:result.cylinders)shape.push_back(p.model);
            return shape;
        };
        const auto drive=wheel(off?"wheel_offroad_drive":"wheel_drive");
        const auto steer=wheel(off?"wheel_offroad_steer":"wheel_steer");
        const auto free=wheel(off?"wheel_offroad_free":"wheel_free");
        check(drive!=steer&&steer!=free&&drive!=free,"wheel roles differ in geometry");
    }
    // Tire components must fit inside the physical prism, including
    // corners of each off-road lug. Check all actual mesh vertices
    // against every supporting plane, in every catalog orientation.
    for(const auto& spec:cv::domain::specs)if(spec.has(cv::domain::Flag::wheel)){
        for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw){
            const auto a=r::part_visual_axes(yaw);
            const double radius=0.49,width=tire_half_width;
            r::Instance i{{r::Kind::wheel,1,0},0,{{1,2,3},{radius,width,radius},{a[2],a[0],a[1]},ShapeKind::prism24},spec.color,spec.id,a};
            r::Batches models;check(r::detailed_part(models,i),"physical wheel model");
            for(bool cylinder:{false,true}){
                const auto primitive=r::indexed_primitive(cylinder?ShapeKind::prism24:ShapeKind::box);
                const auto& group=cylinder?models.cylinders:models.boxes;
                for(const auto& p:group)for(const auto& v:primitive.vertices){
                    const auto q=v.position;
                    const Vec3 point{p.model[0]*q.x+p.model[4]*q.y+p.model[8]*q.z+p.model[12]-1,
                        p.model[1]*q.x+p.model[5]*q.y+p.model[9]*q.z+p.model[13]-2,
                        p.model[2]*q.x+p.model[6]*q.y+p.model[10]*q.z+p.model[14]-3};
                    check(std::abs(dot(point,a[0]))<=width+1e-6,"wheel physical width");
                    for(unsigned k=0;k<24;++k){
                        const auto theta=(k+0.5)*std::acos(-1.0)/12;
                        const auto normal=a[1]*std::cos(theta)+a[2]*std::sin(theta);
                        check(dot(point,normal)<=radius*std::cos(std::acos(-1.0)/24)+1e-6,"wheel physical polygon");
                    }
                }
            }
        }
    }
    // Orientation witness must be visible and in a common asymmetric
    // location; all 17 logic parts still fit the 16-component budget.
    for(const auto& spec:cv::domain::specs)if(spec.id.starts_with("logic_")){
        r::Batches b;
        check(r::detailed_part(b,{{r::Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},spec.color,spec.id}),"logic witness model");
        check(b.boxes.size()+b.cylinders.size()<=16,"logic marker budget");
        check(std::any_of(b.boxes.begin(),b.boxes.end(),[](const auto& p){
            return near(p.model[12],-0.285)&&near(p.model[13],0.335)&&near(p.model[14],0.285)&&near(p.color[0],0.89);
        }),"logic asymmetric orientation witness");
    }
    // Damage and repair propagate from the real vehicle to the detailed
    // snapshot. Each subpiece keeps its transform and material.
    const auto damaged_model=[&](const r::Instance& i){r::Scene x;x.instances.push_back(i);return r::batches(x,0,true);};
    const auto instance_for=[&](const r::Scene& x,PartId id){
        const auto it=std::find_if(x.instances.begin(),x.instances.end(),[&](const auto& i){return i.key.kind==r::Kind::part&&i.key.id==id;});
        check(it!=x.instances.end(),"damage fixture part");return *it;
    };
    const auto pristine=instance_for(scene,motor);
    check(pristine.visual_health==1,"pristine snapshot health");
    const auto pristine_model=damaged_model(pristine);
    check(v->hit_part(motor,10),"nonfatal motor damage");
    const auto worn=instance_for(r::capture(*v),motor);
    check(worn.visual_health>0&&worn.visual_health<1&&near(worn.visual_health,v->damage().health(motor)),"actual visual health");
    const auto worn_model=damaged_model(worn);
    for(const auto& pair:std::array<std::pair<const std::vector<r::PackedInstance>*,const std::vector<r::PackedInstance>*>,2>{{{&pristine_model.boxes,&worn_model.boxes},{&pristine_model.cylinders,&worn_model.cylinders}}}){
        check(pair.first->size()==pair.second->size(),"damage keeps component count");
        for(std::size_t k=0;k<pair.first->size();++k){
            const auto& a=(*pair.first)[k];const auto& b=(*pair.second)[k];
            check(a.model==b.model&&a.normal==b.normal&&a.material==b.material,"damage keeps transforms and materials");
            check(a.color!=b.color,"all components reflect wear");
        }
    }
    check(v->repair_attached(100,motor)>0,"repair motor");
    const auto repaired=instance_for(r::capture(*v),motor);
    check(repaired.visual_health==1&&damaged_model(repaired).boxes==pristine_model.boxes&&damaged_model(repaired).cylinders==pristine_model.cylinders,"repair restores visual state");
    // Legacy rendering ignores the added metadata.
    r::Scene legacy_damage;legacy_damage.instances.push_back(pristine);
    const auto old=r::batches(legacy_damage);
    legacy_damage.instances.front().visual_health=0.4;
    check(r::batches(legacy_damage).boxes==old.boxes,"legacy damage metadata ignored");
    // Real electrical runtime, not an invented presentation state.
    {
        auto electrical=d;
        const auto battery=electrical.next_id;
        check(cv::domain::add_part(electrical,"battery",{0,2,0})==cv::domain::Fault::none,"visual battery fixture");
        const auto sw=electrical.next_id;
        check(cv::domain::add_part(electrical,"switch",{0,3,0})==cv::domain::Fault::none,"visual switch fixture");
        const auto lamp=electrical.next_id;
        check(cv::domain::add_part(electrical,"lamp",{0,4,0})==cv::domain::Fault::none,"visual lamp fixture");
        auto car=Vehicle::create(electrical);check(bool(car),"electrical vehicle");
        car->collision_damage(false);
        const auto initial=r::capture(*car);
        check(instance_for(initial,battery).electrical_level==1&&instance_for(initial,sw).electrical_level==1&&instance_for(initial,lamp).electrical_level==0,"initial electrical levels");
        check(bool(car->step(1.0/120)),"power tick");
        const auto powered=r::capture(*car);
        const auto charged=instance_for(powered,battery),closed=instance_for(powered,sw),lit=instance_for(powered,lamp);
        check(charged.electrical_level<1&&charged.electrical_level>0&&near(charged.electrical_level,car->energy().charge(battery)/120),"actual charge");
        check(closed.electrical_level==1&&lit.electrical_level==1,"actual lamp supply");
        check(car->energy().set_switch(sw,false)&&car->step(1.0/120),"open electrical path");
        const auto off=r::capture(*car);
        const auto opened=instance_for(off,sw),unlit=instance_for(off,lamp);
        check(opened.electrical_level==0&&unlit.electrical_level==0,"open switch and unpowered lamp");
        // Physics advances between the two captures. Compare their actual
        // electrical states above, then isolate rendering on one world pose.
        auto off_at_same_pose=lit;off_at_same_pose.electrical_level=unlit.electrical_level;
        const auto a=damaged_model(lit),b=damaged_model(off_at_same_pose);
        check(a.cylinders.size()==b.cylinders.size()&&a.cylinders.back().model==b.cylinders.back().model&&a.cylinders.back().color!=b.cylinders.back().color,"lamp brightness only");
        auto open_at_same_pose=closed;open_at_same_pose.electrical_level=opened.electrical_level;
        const auto closed_model=damaged_model(closed),opened_model=damaged_model(open_at_same_pose);
        check(closed_model.boxes.front()==opened_model.boxes.front()&&closed_model.boxes.back().model!=opened_model.boxes.back().model,"switch lever moves");
        auto empty=charged;empty.electrical_level=0;
        const auto full_model=damaged_model(charged),empty_model=damaged_model(empty);
        check(full_model.boxes.size()==empty_model.boxes.size()&&full_model.boxes.back().model==empty_model.boxes.back().model&&full_model.boxes.back().color!=empty_model.boxes.back().color,"charge bars reflect storage");
        check(car->energy().set_relay(sw,true)&&car->energy().switch_closed(sw),"relay overrides manual");
        check(car->energy().set_switches_enabled(false)&&!car->energy().switch_closed(sw),"global switch override");
        r::Scene l;l.instances={lit};r::Scene u;u.instances={off_at_same_pose};
        check(r::batches(l).boxes==r::batches(u).boxes&&r::batches(l).cylinders==r::batches(u).cylinders,"electrical state legacy parity");
    }
    // Real turret yaw drives only the moving assembly, never the collider.
    {
        auto draft=d;
        const auto id=draft.next_id;
        check(cv::domain::add_part(draft,"turret",{0,2,0})==cv::domain::Fault::none,"turret fixture");
        auto car=Vehicle::create(draft);check(bool(car),"turret vehicle");
        const auto straight=instance_for(r::capture(*car),id);
        check(near(straight.motion_level,0.5),"initial turret yaw");
        check(car->aim_weapon(id,std::acos(-1.0)/2),"turret aim");
        const auto turned=instance_for(r::capture(*car),id);
        check(near(turned.motion_level,0.75)&&turned.electrical_level==-1,"actual turret angle");
        const auto a=damaged_model(straight),b=damaged_model(turned);
        check(a.boxes.front()==b.boxes.front()&&a.cylinders[0]==b.cylinders[0]&&a.cylinders[1]==b.cylinders[1],"fixed turret base");
        const auto axis=Vec3{b.cylinders.back().model[4],b.cylinders.back().model[5],b.cylinders.back().model[6]};
        check(dot(axis,turned.visual_axes[0])>0&&norm(cross(axis,turned.visual_axes[0]))<1e-7,"rotating emitter follows aim");
        r::Scene old_pose;old_pose.instances={straight};r::Scene new_pose;new_pose.instances={turned};
        check(r::batches(old_pose).boxes==r::batches(new_pose).boxes,"turret legacy unchanged");
        for(const auto* spec:{"servo","servo_heavy"}){
            auto marker=straight;marker.visual_id=spec;marker.motion_level=0.5;
            const auto before=damaged_model(marker);
            marker.motion_level=0.75;
            const auto after=damaged_model(marker);
            check(before.boxes.size()==after.boxes.size()&&before.cylinders==after.cylinders&&before.boxes.back().model!=after.boxes.back().model,"servo dial moves only");
        }
    }
    auto before=scene;
    check(v->hit_part(connector,10000),"fracture");
    scene=r::capture(*v);
    auto owner=[&](PartId id){for(const auto& i:scene.instances)if(i.key.kind==r::Kind::part&&i.key.id==id)return i.owner;return BodyId{};};
    check(owner(cab)==v->root_id()&&owner(motor)!=v->root_id()&&owner(motor)!=0&&scene.ropes.empty(),"fragment snapshot");
    check(before.ropes.size()==1&&before.instances.size()==9,"owned snapshot");
    auto packed=r::pack(scene.instances.front());
    check(near(packed.model[15],1),"instance matrix");
    namespace replay=cv::replay;
    r::OrbitCamera camera;camera.target={1,2,3};
    auto encoded=replay::encode_sample({50000,6,cv::play::AudioFrame::impact,camera,scene});
    check(encoded.has_value(),"replay sample encoded");
    auto decoded=replay::decode_sample(*encoded);
    check(decoded&&decoded->tick==6&&decoded->time_us==50000&&decoded->audio==cv::play::AudioFrame::impact&&decoded->scene.instances.size()==scene.instances.size()&&near(decoded->camera.target.y,2),"replay camera and scene roundtrip");
    check(decoded->scene.instances.front().key==scene.instances.front().key,"stable object key");
    for(std::size_t k=0;k<scene.instances.size();++k){
        const auto& a=scene.instances[k];const auto& b=decoded->scene.instances[k];
        check(a.key==b.key&&a.visual_id==b.visual_id&&a.grip_closed==b.grip_closed&&near(a.visual_health,b.visual_health),"visual metadata roundtrip");
        for(unsigned axis=0;axis<3;++axis)check(norm(a.visual_axes[axis]-b.visual_axes[axis])<1e-6,"visual axes roundtrip");
    }
    // Old CRF1 remains readable and must not invent catalog identity.
    auto old_scene=scene;
    for(auto& i:old_scene.instances){i.visual_id={};i.visual_health=1;i.grip_closed=false;}
    old_scene.actuator_rods.clear();
    old_scene.wheel_mounts.clear(); // CRF1 predates both visual link extensions.
    auto old_frame=replay::encode_sample({50000,6,0,camera,old_scene});
    check(old_frame&&cv::net::Reader(*old_frame).u32()==replay::frame_magic,"legacy CRF1 frame");
    auto old_decoded=replay::decode_sample(*old_frame);
    check(old_decoded&&old_decoded->scene.wheel_mounts.empty()&&r::batches(old_decoded->scene,0,true).boxes==r::batches(old_decoded->scene).boxes,"legacy replay fallback for parts");
    check(!scene.wheel_mounts.empty()&&decoded->scene.wheel_mounts.size()==scene.wheel_mounts.size(),"modern replay preserves suspension links");
    for(std::size_t k=0;k<scene.wheel_mounts.size();++k){
        const auto& a=scene.wheel_mounts[k];const auto& b=decoded->scene.wheel_mounts[k];
        check(a.key==b.key&&norm(a.attachment-b.attachment)<1e-5&&norm(a.mount-b.mount)<1e-5&&norm(a.hub-b.hub)<1e-5,"replay suspension endpoint parity");
    }
    {
        auto shifted=scene;
        const Vec3 delta{0.25,0.1,0.4};
        for(auto& i:shifted.instances)i.shape.center=i.shape.center+delta;
        for(auto& w:shifted.wheel_mounts){w.attachment=w.attachment+delta;w.mount=w.mount+delta;w.hub=w.hub+delta;}
        r::Scene blended;
        replay::blend_replay_scene(blended,scene,shifted,0.5);
        check(cv::net::valid_wheel_mounts(blended),"interpolated mount remains attached to interpolated hub");
        for(std::size_t k=0;k<scene.wheel_mounts.size();++k)
            check(norm(blended.wheel_mounts[k].hub-scene.wheel_mounts[k].hub-delta*0.5)<1e-8,"interpolated replay hub");
        // Ownership changes must snap both hub and bracket, not just
        // the rigid instance. Keep the earlier topology in replay.
        const auto key=scene.wheel_mounts.front().key;
        auto fractured=shifted;
        for(auto& i:fractured.instances)if(i.key==key)++i.owner;
        replay::blend_replay_scene(blended,scene,fractured,0.5);
        check(cv::net::valid_wheel_mounts(blended)&&norm(blended.wheel_mounts.front().hub-scene.wheel_mounts.front().hub)<1e-9,"replay fracture mount stays on earlier owner");
        auto legacy=shifted;legacy.wheel_mounts.clear();
        replay::blend_replay_scene(blended,scene,legacy,0.5);
        check(cv::net::valid_wheel_mounts(blended)&&norm(blended.wheel_mounts.front().hub-scene.wheel_mounts.front().hub-delta*0.5)<1e-8,"replay legacy metadata gap remains attached");
        auto turned=scene;
        auto& mount=turned.wheel_mounts.front();
        const auto rotation=rotation_delta({0,0,1},std::acos(-1.0)*0.5);
        mount.mount=mount.hub+rotate(rotation,mount.mount-mount.hub);
        mount.attachment=mount.mount+rotate(rotation,scene.wheel_mounts.front().attachment-scene.wheel_mounts.front().mount);
        for(auto& i:turned.instances)if(i.key==key)for(auto& axis:i.shape.axes)axis=rotate(rotation,axis);
        replay::blend_replay_scene(blended,scene,turned,0.5);
        check(cv::net::valid_wheel_mounts(blended)&&near(norm(blended.wheel_mounts.front().attachment-blended.wheel_mounts.front().mount),0.5),"rotation preserves bracket length");
        check(near(norm(blended.wheel_mounts.front().mount-blended.wheel_mounts.front().hub),norm(scene.wheel_mounts.front().mount-scene.wheel_mounts.front().hub)),"rotation preserves shaft length");
        auto incompatible=shifted;
        for(auto& i:incompatible.instances)if(i.key==key)i.shape.half.x+=0.1;
        replay::blend_replay_scene(blended,scene,incompatible,0.5);
        check(cv::net::valid_wheel_mounts(blended)&&norm(blended.wheel_mounts.front().hub-scene.wheel_mounts.front().hub)<1e-9,"shape discontinuity snaps mount with hub");
        auto malformed=scene;
        malformed.wheel_mounts.push_back(malformed.wheel_mounts.front());
        check(!replay::encode_sample({50000,6,0,camera,malformed}),"duplicate mount rejected in replay");
        malformed=scene;malformed.wheel_mounts.front().hub.y+=0.1;
        check(!replay::encode_sample({50000,6,0,camera,malformed}),"detached mount rejected in replay");
    }
    // Use a reversed scene and multiple player keys, plus a rod and grip
    // state, to test canonical ordering and bounded metadata parsing.
    r::Scene visual;
    for(unsigned player:{2u,1u}){
        r::Instance grip{{r::Kind::part,1,0,player},player,{{double(player),2,0},{0.5,0.5,0.5}},{0.6,0.5,0.3},"gripper",r::part_visual_axes(player),player==2,0.5};
        visual.instances.push_back(grip);
    }
    visual.actuator_rods.push_back({{0,2,0},{0,2,0.75}});
    const auto visual_frame=replay::encode_sample({0,0,0,camera,visual});
    check(visual_frame&&cv::net::Reader(*visual_frame).u32()==replay::frame_visual_magic,"visual CRF2 frame");
    const auto visual_decoded=replay::decode_sample(*visual_frame);
    check(visual_decoded&&visual_decoded->scene.instances[0].key.player==1&&!visual_decoded->scene.instances[0].grip_closed&&
          visual_decoded->scene.instances[1].key.player==2&&visual_decoded->scene.instances[1].grip_closed&&
          near(visual_decoded->scene.instances[1].visual_health,0.5)&&visual_decoded->scene.actuator_rods.size()==1&&
          norm(visual_decoded->scene.actuator_rods.front().b-visual.actuator_rods.front().b)<1e-6,"ordered metadata and rod");
    auto invalid_visual=visual;invalid_visual.instances.front().visual_id="unknown";
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"reject unknown model");
    invalid_visual=visual;invalid_visual.instances.front().visual_axes[0]={};
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"reject invalid visual orientation");
    invalid_visual=visual;invalid_visual.instances.front().visual_axes[2]=invalid_visual.instances.front().visual_axes[2]*(-1);
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"reject left-handed visual basis");
    invalid_visual=visual;invalid_visual.instances.front().visual_axes[1]=invalid_visual.instances.front().visual_axes[0];
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"reject parallel visual axes");
    for(unsigned yaw=0;yaw<cv::domain::bases.size();++yaw){
        auto rotated=visual;
        rotated.instances.front().visual_axes=r::part_visual_axes(yaw,rotation_delta({0.3,0.5,-0.2},0.7));
        const auto frame=replay::encode_sample({0,0,0,camera,rotated});
        check(frame.has_value()&&replay::decode_sample(*frame).has_value(),"CRF2 accepts rotated right-handed bases");
    }
    invalid_visual=visual;invalid_visual.instances.front().visual_health=1.5;
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"reject invalid visual health");
    invalid_visual=visual;invalid_visual.actuator_rods.resize(257);
    check(!replay::encode_sample({0,0,0,camera,invalid_visual}),"bound visual rods");
    // The CRC is not the only check: alter an extension field and repair
    // the checksum, then require semantic rejection.
    auto malformed=*visual_frame;
    cv::net::Reader length(std::span<const std::uint8_t>(malformed).subspan(48,4));
    const auto extension=52+length.u32();
    malformed[extension+4]=255;
    cv::net::Writer crc;crc.u32(replay::crc32(std::span<const std::uint8_t>(malformed).first(malformed.size()-4)));
    const auto suffix=crc.finish();std::copy(suffix.begin(),suffix.end(),malformed.end()-4);
    check(!replay::decode_sample(malformed),"reject malformed extension with valid CRC");
    // CRF3 stores the electrical field without changing old CRF2 bytes.
    r::Scene electric_replay;
    r::Instance light{{r::Kind::part,1,0},1,{{0,1,0},{0.5,0.5,0.5}},{0.7,0.6,0.4},"lamp"};
    light.electrical_level=0.4;electric_replay.instances.push_back(light);
    const auto new_frame=replay::encode_sample({0,0,0,camera,electric_replay});
    check(new_frame&&cv::net::Reader(*new_frame).u32()==replay::frame_state_magic,"CRF3 frame");
    auto new_sample=replay::decode_sample(*new_frame);
    check(new_sample&&std::abs(new_sample->scene.instances[0].electrical_level-0.4)<=0.5/254,"electrical replay roundtrip");
    auto no_state=electric_replay;no_state.instances[0].electrical_level=-1;
    auto prior_frame=replay::encode_sample({0,0,0,camera,no_state});
    check(prior_frame&&cv::net::Reader(*prior_frame).u32()==replay::frame_visual_magic,"CRF2 frame remains available");
    auto prior_sample=replay::decode_sample(*prior_frame);
    check(prior_sample&&prior_sample->scene.instances[0].electrical_level==-1,"old electrical state unknown");
    auto invalid_state=electric_replay;invalid_state.instances[0].electrical_level=1.1;
    check(!replay::encode_sample({0,0,0,camera,invalid_state}),"reject out of range level");
    invalid_state=electric_replay;invalid_state.instances[0].visual_id="switch";
    check(!replay::encode_sample({0,0,0,camera,invalid_state}),"reject fractional contact");
    // Tamper a valid switch frame with a fractional contact and repair CRC.
    invalid_state.instances[0].electrical_level=1;
    auto switch_frame=replay::encode_sample({0,0,0,camera,invalid_state});
    check(switch_frame.has_value(),"valid switch frame");
    (*switch_frame)[switch_frame->size()-9]=127;
    cv::net::Writer state_crc;state_crc.u32(replay::crc32(std::span<const std::uint8_t>(*switch_frame).first(switch_frame->size()-4)));
    const auto state_suffix=state_crc.finish();std::copy(state_suffix.begin(),state_suffix.end(),switch_frame->end()-4);
    check(!replay::decode_sample(*switch_frame),"reject invalid contact with valid CRC");
    auto rotating_replay=electric_replay;
    rotating_replay.instances[0].visual_id="turret";
    rotating_replay.instances[0].electrical_level=-1;
    rotating_replay.instances[0].motion_level=0.75;
    auto rotation_frame=replay::encode_sample({0,0,0,camera,rotating_replay});
    check(rotation_frame&&cv::net::Reader(*rotation_frame).u32()==replay::frame_state_magic,"rotation CRF3 frame");
    auto rotation_sample=replay::decode_sample(*rotation_frame);
    check(rotation_sample&&rotation_sample->scene.instances[0].electrical_level==-1&&std::abs(rotation_sample->scene.instances[0].motion_level-0.75)<=0.5/254,"rotation replay roundtrip");
    rotating_replay.instances[0].electrical_level=1;
    check(!replay::encode_sample({0,0,0,camera,rotating_replay}),"reject mixed state");
    rotating_replay.instances[0].electrical_level=-1;
    rotating_replay.instances[0].visual_id="block";
    check(!replay::encode_sample({0,0,0,camera,rotating_replay}),"reject unrelated angle");
    // The separate network format stays byte-identical.
    check(cv::net::encode(cv::net::Snapshot{1,6,scene})==cv::net::encode(cv::net::Snapshot{1,6,old_scene}),"network unchanged by replay metadata");
    auto corrupt=*encoded;corrupt[20]^=1;check(!replay::decode_sample(corrupt),"reject corrupted camera");
    camera.distance=0;check(!replay::encode_sample({0,0,0,camera,scene}),"reject invalid camera");camera.distance=10;
    {
        replay::Timeline spatial;spatial.start(0);
        check(spatial.observe(0,0,before,camera,0)==replay::Timeline::Append::stored,"spatial replay baseline");
        cv::play::AudioFrame loud;loud.cues=cv::play::AudioFrame::remote_pulse;loud.remote_gain=90;loud.remote_pan=10;loud.remote_equipment=2;loud.equipment_gain=90;loud.equipment_pan=20;
        cv::play::AudioFrame quiet=loud;quiet.remote_gain=20;quiet.remote_pan=90;quiet.equipment_gain=20;quiet.equipment_pan=80;
        cv::play::AudioFrame latest;latest.engine=42;
        check(spatial.observe(10000,1,before,camera,loud.packed())==replay::Timeline::Append::ignored&&spatial.observe(20000,2,before,camera,quiet.packed())==replay::Timeline::Append::ignored&&spatial.observe(50000,6,before,camera,latest.packed())==replay::Timeline::Append::stored,"spatial cues between samples");
        const auto packed=spatial.audio_at(1);
        check((packed&255ull)==cv::play::AudioFrame::remote_pulse&&((packed>>8)&127ull)==42&&((packed>>15)&127ull)==90&&((packed>>22)&127ull)==10&&((packed>>50)&3ull)==2&&((packed>>52)&31ull)==27&&((packed>>57)&31ull)==6,"preserve strongest cue metadata and latest continuous level");
        check(spatial.observe(100000,12,before,camera,latest.packed())==replay::Timeline::Append::stored&&(spatial.audio_at(2)&255ull)==0&&((spatial.audio_at(2)>>50)&3ull)==0,"spatial cues not repeated");
    }
    {
        cv::net::Roster context;context.epoch=77;context.tick=120;context.capacity=2;context.players={1,2};
        context.competition=cv::net::Competition::duel;context.phase=cv::net::MatchPhase::running;context.round=1;context.elapsed=120;
        context.members={{1,1,0,0,true},{2,2,0,0,true}};context.sounds={{1,1,0,0,0},{2,0,0,0,0}};
        replay::Timeline match_timeline;match_timeline.start(0);
        check(match_timeline.observe(0,0,before,camera,0,&context)==replay::Timeline::Append::stored,"record match metadata");
        context.phase=cv::net::MatchPhase::first_wins;context.members[1].alive=false;context.tick=126;context.elapsed=126;
        check(match_timeline.observe(50000,6,scene,camera,0,&context)==replay::Timeline::Append::stored,"record terminal metadata");
        match_timeline.stop();auto encoded_context=match_timeline.finish();check(encoded_context.has_value(),"match archive");
        auto decoded_context=replay::Timeline::decode(*encoded_context);check(decoded_context.has_value(),"match archive roundtrip");
        replay::Playback match_player(std::move(*decoded_context));
        check(match_player.select(49999,true,r::SpringStyle::simple)&&match_player.context()&&match_player.context()->roster&&match_player.context()->roster->phase==cv::net::MatchPhase::running&&match_player.context()->roster->epoch==1&&match_player.context()->roster->sounds.empty(),"no premature result, scrubbed context, no sound counters");
        check(match_player.select(50000,true,r::SpringStyle::simple)&&match_player.context()->roster->phase==cv::net::MatchPhase::first_wins&&!match_player.context()->roster->members[1].alive,"terminal result at timestamp");
        auto wrapped=replay::encode_sample({0,0,0,camera,before,context,{}});check(wrapped.has_value(),"context frame");wrapped->back()^=1;check(!replay::decode_sample(*wrapped),"context CRC rejection");
    }
    {
        Ground marker_ground;marker_ground.height=2.5;
        cv::net::Roster marker_roster;marker_roster.epoch=42;marker_roster.tick=120;marker_roster.elapsed=120;marker_roster.round=1;
        marker_roster.capacity=4;marker_roster.players={1,2,3,4};
        marker_roster.competition=cv::net::Competition::capture;marker_roster.phase=cv::net::MatchPhase::running;
        marker_roster.members={{1,1,0,0,true},{2,2,0,0,true},{3,1,0,0,true},{4,2,0,0,true}};
        marker_roster.capture={30,10,1u|(2u<<2)|(3u<<4)};
        r::Batches first_markers;r::append_match_markers(first_markers,marker_ground,marker_roster);
        check(first_markers.boxes.size()==96&&first_markers.boxes[0].color==std::array<float,3>{0.25f,0.55f,1.f}&&
              first_markers.boxes[32].color==std::array<float,3>{1.f,0.35f,0.25f}&&first_markers.boxes[64].color==std::array<float,3>{1.f,0.8f,0.2f},"capture rings reflect each zone");
        check(std::abs(first_markers.boxes[0].model[13]-2.57f)<0.001f,"marker uses recorded terrain height");
        replay::Timeline marker_timeline;marker_timeline.start(0);
        check(marker_timeline.observe(0,0,before,camera,0,&marker_roster)==replay::Timeline::Append::stored,"record zone markers");
        marker_roster.capture.occupancy=2;marker_roster.tick=126;marker_roster.elapsed=126;
        check(marker_timeline.observe(50000,6,before,camera,0,&marker_roster)==replay::Timeline::Append::stored,"record changed zone");
        marker_timeline.stop();
        auto marker_ground_bytes=replay::encode_ground(marker_ground);check(marker_ground_bytes.has_value(),"marker terrain");
        auto marker_archive=replay::pack_archive(marker_timeline,*marker_ground_bytes);check(marker_archive.has_value(),"marker archive");
        auto marker_decoded=replay::Archive::decode(*marker_archive);check(marker_decoded.has_value(),"decode marker archive");
        replay::Playback marker_player(std::move(*marker_decoded));
        r::Batches plain_scene;r::scene_batches_into(plain_scene,before,r::SpringStyle::simple,false);
        const auto plain_count=plain_scene.boxes.size();
        check(marker_player.select(49999,true,r::SpringStyle::simple)&&marker_player.batches().boxes.size()==plain_count+96&&
              marker_player.batches().boxes[plain_count].color==first_markers.boxes[0].color,"marker state held until recorded timestamp");
        check(marker_player.select(50000,false,r::SpringStyle::simple)&&marker_player.batches().boxes[plain_count].color==std::array<float,3>{1.f,0.35f,0.25f},"free camera shows new zone state");
        check(marker_player.select(0,true,r::SpringStyle::simple)&&marker_player.batches().boxes.size()==plain_count+96&&
              marker_player.batches().boxes[plain_count].color==first_markers.boxes[0].color,"reverse seek restores markers without duplication");
        auto scene_only=replay::Timeline::decode(*marker_timeline.finish());check(scene_only.has_value(),"scene-only context");
        replay::Playback no_ground_player(std::move(*scene_only));
        check(no_ground_player.select(0,true,r::SpringStyle::simple)&&no_ground_player.batches().boxes.size()==plain_count,"no invented terrain marker heights");
        auto large_ground=cv::maps::ground(cv::play::highland_battlefield());check(bool(large_ground),"large capture replay ground");
        marker_roster.competition=cv::net::Competition::highland_capture;
        r::Batches large_markers;r::append_match_markers(large_markers,*large_ground,marker_roster);
        check(large_markers.boxes.size()==96&&large_markers.boxes[0].model[12]>8.8f&&large_markers.boxes[32].model[12]<-18.9f,"explicit Highland capture ring geometry");
        replay::Timeline large_timeline;large_timeline.start(0);
        check(large_timeline.observe(0,0,before,camera,0,&marker_roster)==replay::Timeline::Append::stored,"record explicit capture layout");
        large_timeline.stop();
        auto large_bytes=replay::encode_ground(*large_ground);check(bool(large_bytes),"large capture archive ground");
        auto large_archive=replay::pack_archive(large_timeline,*large_bytes);check(bool(large_archive),"large capture archive");
        auto large_restored=replay::Archive::decode(*large_archive);check(bool(large_restored),"large capture archive decode");
        auto large_sample=large_restored->timeline.sample_at(0);
        check(large_sample&&large_sample->roster&&large_sample->roster->competition==cv::net::Competition::highland_capture,"archived layout identity");
        replay::Playback large_player(std::move(*large_restored));
        check(large_player.select(0,true,r::SpringStyle::simple)&&large_player.batches().boxes.size()==plain_count+96&&
            large_player.batches().boxes[plain_count].model==large_markers.boxes[0].model,"large replay and live ring parity");
        // Identical terrain dimensions must not override explicit offline layout.
        for(const auto layout:{replay::ai_layout_standard,replay::ai_layout_highland}){
            replay::AiMatch offline_ai;offline_ai.mode=6;offline_ai.layout=layout;offline_ai.occupancy=2;
            replay::Sample offline_sample{0,0,0,camera,before,{},{},{},{},{},offline_ai};
            auto offline_frame=replay::encode_sample(offline_sample);check(bool(offline_frame),"offline capture layout frame");
            cv::net::Reader layout_magic(std::span<const std::uint8_t>(*offline_frame).first(4));
            check(layout_magic.u32()==replay::frame_ai_layout_magic,"canonical offline layout envelope");
            auto offline_decoded=replay::decode_sample(*offline_frame);
            check(offline_decoded&&offline_decoded->ai&&offline_decoded->ai->layout==layout,"offline layout roundtrip");
            auto broken=*offline_frame;broken.back()^=1;check(!replay::decode_sample(broken),"offline layout checksum");
            replay::Timeline offline_timeline;offline_timeline.start(0);
            check(offline_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},{},offline_ai)==replay::Timeline::Append::stored,"offline layout record");
            offline_timeline.stop();auto offline_archive=replay::pack_archive(offline_timeline,*large_bytes);check(bool(offline_archive),"offline layout archive");
            auto offline_restored=replay::Archive::decode(*offline_archive);check(bool(offline_restored),"offline layout archive decode");
            replay::Playback offline_player(std::move(*offline_restored));
            r::Batches expected_markers;r::append_capture_markers(expected_markers,*large_ground,cv::net::CaptureState{0,0,2},layout==replay::ai_layout_highland);
            check(offline_player.select(0,true,r::SpringStyle::simple)&&offline_player.batches().boxes.size()==plain_count+96&&
                offline_player.batches().boxes[plain_count].model==expected_markers.boxes[0].model,"offline explicit layout selects geometry independently of terrain dimensions");
        }
        replay::AiMatch invalid_layout;invalid_layout.mode=6;invalid_layout.layout=0;
        check(!replay::valid_ai(invalid_layout),"missing offline layout rejected");
        invalid_layout.layout=3;
        check(!replay::valid_ai(invalid_layout),"unknown offline layout rejected");
        invalid_layout.layout=replay::ai_layout_highland;invalid_layout.mode=8;invalid_layout.gates=3;
        check(!replay::valid_ai(invalid_layout),"race cannot claim Highland layout");
        for(unsigned mode:{0u,1u}){invalid_layout.mode=mode;invalid_layout.gates=0;check(replay::valid_ai(invalid_layout),"Highland duel and teams layout valid");}
        marker_roster.competition=cv::net::Competition::race;marker_roster.members[0].checkpoints=1;
        r::Batches race_neutral,race_live;r::append_match_markers(race_neutral,marker_ground,marker_roster);
        r::append_match_markers(race_live,marker_ground,marker_roster,1u);
        check(race_neutral.boxes.size()==3&&race_live.boxes.size()==3&&race_neutral.boxes[0].color==std::array<float,3>{0.8f,0.65f,0.25f}&&
              race_live.boxes[0].color==std::array<float,3>{0.35f,0.4f,0.4f}&&race_live.boxes[1].color==std::array<float,3>{0.25f,0.85f,0.35f},"neutral replay race and live viewer progress");
        marker_roster.competition=cv::net::Competition::slalom;r::Batches slalom_markers;r::append_match_markers(slalom_markers,marker_ground,marker_roster);
        check(slalom_markers.boxes.size()==5,"slalom markers");
        marker_roster.competition=cv::net::Competition::service_duel;r::Batches service_markers;r::append_match_markers(service_markers,marker_ground,marker_roster);
        check(service_markers.boxes.size()==8,"two service pad outlines");
    }
    {
        cv::net::Roster race_context;race_context.epoch=77;race_context.tick=120;race_context.elapsed=120;race_context.capacity=2;race_context.round=1;
        race_context.players={1,2};race_context.competition=cv::net::Competition::race;race_context.phase=cv::net::MatchPhase::running;
        race_context.members={{1,1,0,0,true},{2,2,0,0,true}};race_context.members[0].checkpoints=1;
        replay::Sample perspective_sample{0,0,0,camera,before,race_context,{},1u,{}};
        auto perspective_bytes=replay::encode_sample(perspective_sample);check(perspective_bytes.has_value(),"CRF5 perspective encode");
        auto perspective_decoded=replay::decode_sample(*perspective_bytes);check(perspective_decoded&&perspective_decoded->viewer==1u,"CRF5 perspective roundtrip");
        perspective_sample.viewer=3u;check(!replay::encode_sample(perspective_sample),"reject unknown recording player");
        perspective_sample.viewer.reset();auto old_context=replay::encode_sample(perspective_sample);
        check(old_context&&replay::decode_sample(*old_context)&&!replay::decode_sample(*old_context)->viewer,"CRF4 retains unknown viewer");
        cv::net::CargoProgress cargo_context{77,120,120,0,0,2,cv::maps::Result::running};
        r::CargoMarker cargo_shape{7,-4,2};
        replay::Sample cargo_sample{0,0,0,camera,before,{},cargo_context,{},cargo_shape};
        auto cargo_bytes=replay::encode_sample(cargo_sample);check(cargo_bytes.has_value(),"CRF5 cargo encode");
        auto cargo_decoded=replay::decode_sample(*cargo_bytes);
        check(cargo_decoded&&cargo_decoded->cargo_marker&&cargo_decoded->cargo_marker->x==7&&cargo_decoded->cargo_marker->z==-4&&cargo_decoded->cargo_marker->radius==2,"cargo marker roundtrip");
        cargo_sample.cargo_marker->radius=101;check(!replay::encode_sample(cargo_sample),"reject oversized cargo marker");
        cargo_sample.cargo_marker=cargo_shape;cargo_sample.cargo.reset();check(!replay::encode_sample(cargo_sample),"reject marker without cargo progress");
        replay::Timeline perspective_timeline;perspective_timeline.start(0);
        check(perspective_timeline.observe(0,0,before,camera,0,&race_context,nullptr,1u)==replay::Timeline::Append::stored,"record race perspective");
        check(perspective_timeline.observe(50000,6,before,camera,0,nullptr,&cargo_context,{},cargo_shape)==replay::Timeline::Append::stored,"record cargo geometry");
        cargo_context.result=cv::maps::Result::success;cargo_context.completed=2;
        check(perspective_timeline.observe(100000,12,before,camera,0,nullptr,&cargo_context)==replay::Timeline::Append::stored,"terminal cargo without marker");
        perspective_timeline.stop();
        Ground perspective_ground;perspective_ground.height=2;
        auto perspective_terrain=replay::encode_ground(perspective_ground);check(perspective_terrain.has_value(),"perspective terrain");
        auto perspective_archive=replay::pack_archive(perspective_timeline,*perspective_terrain);check(perspective_archive.has_value(),"perspective archive");
        auto perspective_restored=replay::Archive::decode(*perspective_archive);check(perspective_restored.has_value(),"perspective archive roundtrip");
        replay::Playback perspective_player(std::move(*perspective_restored));
        r::Batches perspective_plain;r::scene_batches_into(perspective_plain,before,r::SpringStyle::simple,false);
        const auto perspective_count=perspective_plain.boxes.size();
        check(perspective_player.select(0,true,r::SpringStyle::simple)&&perspective_player.batches().boxes.size()==perspective_count+3&&
              perspective_player.batches().boxes[perspective_count].color==std::array<float,3>{0.35f,0.4f,0.4f}&&
              perspective_player.batches().boxes[perspective_count+1].color==std::array<float,3>{0.25f,0.85f,0.35f},"recording player race progress colors");
        check(perspective_player.select(50000,false,r::SpringStyle::simple)&&perspective_player.batches().boxes.size()==perspective_count+4&&
              std::abs(perspective_player.batches().boxes[perspective_count].model[13]-2.07f)<0.001f,"cargo square uses recorded terrain");
        check(perspective_player.select(99999,true,r::SpringStyle::simple)&&perspective_player.batches().boxes.size()==perspective_count+4,"hold cargo geometry until terminal sample");
        check(perspective_player.select(100000,true,r::SpringStyle::simple)&&perspective_player.batches().boxes.size()==perspective_count,"terminal goal marker removed");
        check(perspective_player.select(50000,true,r::SpringStyle::simple)&&perspective_player.batches().boxes.size()==perspective_count+4,"reverse seek restores cargo marker");
    }
    {
        replay::LocalObjective objective{replay::LocalKind::engineering,cv::maps::Result::running,1,2,120,0,cv::maps::Medal::none,r::CargoMarker{4,-7,3}};
        replay::Sample local_sample{0,0,0,camera,before,{},{},{},{},objective};
        auto local_encoded=replay::encode_sample(local_sample);check(local_encoded.has_value(),"CRF6 local objective");
        auto local_decoded=replay::decode_sample(*local_encoded);
        check(local_decoded&&local_decoded->local&&local_decoded->local->completed==1&&local_decoded->local->marker&&local_decoded->local->marker->z==-7,"local objective roundtrip");
        local_sample.local->completed=3;check(!replay::encode_sample(local_sample),"reject impossible progress");
        local_sample.local=objective;local_sample.local->result=cv::maps::Result::success;check(!replay::encode_sample(local_sample),"reject incomplete success");
        local_sample.local=objective;local_sample.local->marker->radius=101;check(!replay::encode_sample(local_sample),"reject invalid local marker");
        auto local_damaged=*local_encoded;local_damaged.back()^=1;check(!replay::decode_sample(local_damaged),"CRF6 checksum");
        replay::Timeline local_timeline;local_timeline.start(0);
        check(local_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},objective)==replay::Timeline::Append::stored,"record local goal");
        objective.completed=2;objective.result=cv::maps::Result::success;objective.medal=cv::maps::Medal::gold;objective.marker.reset();
        check(local_timeline.observe(20000,2,before,camera,0,nullptr,nullptr,{},{},objective)==replay::Timeline::Append::ignored,"terminal still below sample interval");
        check(local_timeline.observe(50000,6,before,camera,0,nullptr,nullptr,{},{},objective)==replay::Timeline::Append::stored,"record terminal local result");
        local_timeline.stop();
        Ground local_ground;local_ground.height=2;
        auto local_terrain=replay::encode_ground(local_ground);check(local_terrain.has_value(),"local terrain");
        auto local_archive=replay::pack_archive(local_timeline,*local_terrain);check(local_archive.has_value(),"local archive");
        auto local_restored=replay::Archive::decode(*local_archive);check(local_restored.has_value(),"local archive roundtrip");
        replay::Playback local_player(std::move(*local_restored));
        r::Batches local_plain;r::scene_batches_into(local_plain,before,r::SpringStyle::simple,false);
        const auto local_count=local_plain.boxes.size();
        check(local_player.select(49999,true,r::SpringStyle::simple)&&local_player.context()->local->result==cv::maps::Result::running&&local_player.batches().boxes.size()==local_count+5,"local marker and progress held until recorded result");
        check(local_player.select(50000,true,r::SpringStyle::simple)&&local_player.context()->local->medal==cv::maps::Medal::gold&&local_player.batches().boxes.size()==local_count,"terminal result removes marker");
        check(local_player.select(0,true,r::SpringStyle::simple)&&local_player.batches().boxes.size()==local_count+5,"reverse local seek");
        replay::LocalObjective target_objective{replay::LocalKind::training,cv::maps::Result::success,3,3,360,300,cv::maps::Medal::none,{}};
        auto target_frame=replay::encode_sample({0,0,0,camera,before,{},{},{},{},target_objective});
        check(target_frame&&replay::decode_sample(*target_frame)->local->score==300,"training score roundtrip");
    }
    {
        replay::LocalObjective convoy_objective{replay::LocalKind::convoy,cv::maps::Result::running,1,3,120,0,cv::maps::Medal::none,r::CargoMarker{4,-7,3}};
        auto convoy_frame=replay::encode_sample({0,0,0,camera,before,{},{},{},{},convoy_objective});
        check(convoy_frame&&replay::decode_sample(*convoy_frame)->local->kind==replay::LocalKind::convoy,"convoy objective roundtrip");
        replay::AiMatch ai;ai.mode=8;ai.ticks=120;ai.friendly=1;ai.enemy=1;ai.gates=3;ai.progress=1;
        replay::Sample ai_sample{0,0,0,camera,before,{},{},{},{},{},ai};
        auto ai_frame=replay::encode_sample(ai_sample);check(ai_frame.has_value(),"CRFA race encode");
        auto ai_decoded=replay::decode_sample(*ai_frame);check(ai_decoded&&ai_decoded->ai&&ai_decoded->ai->progress==1&&ai_decoded->ai->gates==3,"CRFA race roundtrip");
        ai_sample.ai->progress=4;check(!replay::encode_sample(ai_sample),"reject impossible AI gate progress");
        ai_sample.ai=ai;ai_sample.ai->finish=121;check(!replay::encode_sample(ai_sample),"reject future finish");
        ai_sample.ai=ai;ai_sample.local=convoy_objective;check(!replay::encode_sample(ai_sample),"reject conflicting replay contexts");
        check(ai_decoded->ai->layout==replay::ai_layout_standard,"standard layout required for race");
        auto obsolete=*ai_frame;obsolete.erase(obsolete.begin()+96,obsolete.begin()+100);obsolete[3]=0x37;
        const auto old_crc=replay::crc32(std::span<const std::uint8_t>(obsolete).first(obsolete.size()-4));
        for(unsigned byte=0;byte<4;++byte)obsolete[obsolete.size()-4+byte]=static_cast<std::uint8_t>(old_crc>>(8*byte));
        check(!replay::decode_sample(obsolete),"obsolete CRF7 rejected even with valid checksum");
        auto ai_corrupt=*ai_frame;ai_corrupt.back()^=1;check(!replay::decode_sample(ai_corrupt),"AI CRC rejection");
        replay::Timeline ai_timeline;ai_timeline.start(0);
        check(ai_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},{},ai)==replay::Timeline::Append::stored,"AI race capture");
        ai.result=3;ai.ticks=126;
        check(ai_timeline.observe(50000,6,before,camera,0,nullptr,nullptr,{},{},{},ai)==replay::Timeline::Append::stored,"AI draw capture");
        ai_timeline.stop();
        Ground ai_ground;auto ai_terrain=replay::encode_ground(ai_ground);check(ai_terrain.has_value(),"AI terrain");
        auto ai_archive=replay::pack_archive(ai_timeline,*ai_terrain);check(ai_archive.has_value(),"AI archive");
        auto ai_restored=replay::Archive::decode(*ai_archive);check(ai_restored.has_value(),"AI archive roundtrip");
        replay::Playback ai_player(std::move(*ai_restored));
        r::Batches ai_plain;r::scene_batches_into(ai_plain,before,r::SpringStyle::simple,false);
        const auto ai_count=ai_plain.boxes.size();
        check(ai_player.select(49999,true,r::SpringStyle::simple)&&ai_player.context()->ai->result==0&&ai_player.batches().boxes.size()==ai_count+3&&
              ai_player.batches().boxes[ai_count].color==std::array<float,3>{0.35f,0.4f,0.4f},"AI gates and no premature draw");
        check(ai_player.select(50000,true,r::SpringStyle::simple)&&ai_player.context()->ai->result==3,"AI draw at recorded timestamp");
        check(ai_player.select(0,true,r::SpringStyle::simple)&&ai_player.context()->ai->result==0,"reverse AI seek");
        replay::AiMatch long_match;long_match.mode=5;long_match.ticks=72000;long_match.result=3;long_match.friendly=1;long_match.enemy=2;
        check(replay::valid_ai(long_match),"ten minute free for all");
        long_match.ticks=72001;check(!replay::valid_ai(long_match),"bounded match duration");
    }
    {
        Ground parity_ground;parity_ground.height=2;
        r::Batches circuit_initial,circuit_next,circuit_final,service_one,service_two;
        r::append_circuit_markers(circuit_initial,parity_ground,0);
        r::append_circuit_markers(circuit_next,parity_ground,5);
        r::append_circuit_markers(circuit_final,parity_ground,12);
        r::append_offline_service_markers(service_one,false);
        r::append_offline_service_markers(service_two,true);
        const std::array<float,3> active_gate{0.25f,0.85f,0.35f},inactive_gate{0.8f,0.65f,0.25f};
        check(circuit_initial.boxes.size()==8&&circuit_initial.boxes[0].color==active_gate&&circuit_initial.boxes[1].color==active_gate,"circuit gate and direction active");
        check(circuit_next.boxes.size()==8&&circuit_next.boxes[0].color==inactive_gate&&circuit_next.boxes[2].color==active_gate&&circuit_next.boxes[3].color==active_gate,"next lap wraps gate index");
        check(std::all_of(circuit_final.boxes.begin(),circuit_final.boxes.end(),[&](const auto& box){return box.color==inactive_gate;}),"completed circuit has no active gate");
        check(std::abs(circuit_initial.boxes[0].model[13]-2.07f)<0.001f,"circuit terrain elevation");
        check(service_one.boxes.size()==24&&service_two.boxes.size()==48&&std::equal(service_one.boxes.begin(),service_one.boxes.end(),service_two.boxes.begin()),"offline service duel and resource pads");
        check(service_two.boxes[0].color==std::array<float,3>{0.2f,0.9f,0.4f}&&service_two.boxes[24].color==std::array<float,3>{1.f,0.45f,0.2f},"team service pad colors");
        replay::Timeline parity_timeline;parity_timeline.start(0);
        replay::AiMatch marker_ai;marker_ai.mode=11;marker_ai.gates=12;marker_ai.ticks=120;marker_ai.friendly=1;marker_ai.enemy=1;
        check(parity_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},{},marker_ai)==replay::Timeline::Append::stored,"circuit initial sample");
        marker_ai.progress=5;marker_ai.ticks=126;
        check(parity_timeline.observe(50000,6,before,camera,0,nullptr,nullptr,{},{},{},marker_ai)==replay::Timeline::Append::stored,"circuit next lap sample");
        marker_ai.progress=12;marker_ai.ticks=132;marker_ai.finish=132;marker_ai.result=1;
        check(parity_timeline.observe(100000,12,before,camera,0,nullptr,nullptr,{},{},{},marker_ai)==replay::Timeline::Append::stored,"circuit completed sample");
        marker_ai={};marker_ai.mode=2;marker_ai.ticks=138;marker_ai.friendly=1;marker_ai.enemy=1;
        check(parity_timeline.observe(150000,18,before,camera,0,nullptr,nullptr,{},{},{},marker_ai)==replay::Timeline::Append::stored,"service sample");
        marker_ai.mode=7;marker_ai.ticks=144;
        check(parity_timeline.observe(200000,24,before,camera,0,nullptr,nullptr,{},{},{},marker_ai)==replay::Timeline::Append::stored,"resource sample");
        parity_timeline.stop();
        auto parity_terrain=replay::encode_ground(parity_ground);check(parity_terrain.has_value(),"parity terrain");
        auto parity_archive=replay::pack_archive(parity_timeline,*parity_terrain);check(parity_archive.has_value(),"parity archive");
        auto parity_restored=replay::Archive::decode(*parity_archive);check(parity_restored.has_value(),"parity decode");
        replay::Playback parity_player(std::move(*parity_restored));
        r::Batches parity_plain;r::scene_batches_into(parity_plain,before,r::SpringStyle::simple,false);
        const auto parity_count=parity_plain.boxes.size();
        const auto matches=[&](const r::Batches& expected){
            const auto& boxes=parity_player.batches().boxes;
            return boxes.size()==parity_count+expected.boxes.size()&&std::equal(expected.boxes.begin(),expected.boxes.end(),boxes.begin()+static_cast<std::ptrdiff_t>(parity_count));
        };
        check(parity_player.select(49999,true,r::SpringStyle::simple)&&matches(circuit_initial),"circuit state held until sample");
        check(parity_player.select(50000,false,r::SpringStyle::simple)&&matches(circuit_next),"free camera circuit parity");
        check(parity_player.select(100000,true,r::SpringStyle::simple)&&matches(circuit_final),"circuit completion parity");
        check(parity_player.select(150000,true,r::SpringStyle::simple)&&matches(service_one),"service duel replay parity");
        check(parity_player.select(200000,true,r::SpringStyle::simple)&&matches(service_two),"resource duel replay parity");
        check(parity_player.select(0,true,r::SpringStyle::simple)&&matches(circuit_initial),"reverse seek restores circuit without stale markers");
    }
    {
        using Detail=replay::ConvoyDetail;
        replay::LocalObjective convoy_goal{replay::LocalKind::convoy,cv::maps::Result::running,1,3,120,0,cv::maps::Medal::none,r::CargoMarker{4,-7,3}};
        Detail detail;detail.flags=Detail::route|Detail::supply|Detail::supplied;detail.selected=1;detail.credits=75;detail.services=2;detail.switches=1;
        detail.states=3u|(11u<<4)|(1u<<8);detail.waypoints[1]=replay::ConvoyPoint{8,-9};detail.casualties[2]=replay::ConvoyPoint{10,12};
        replay::Sample convoy_sample{0,0,0,camera,before,{},{},{},{},convoy_goal,{},detail};
        auto convoy_bytes=replay::encode_sample(convoy_sample);check(convoy_bytes.has_value(),"CRF8 encode");
        auto convoy_read=replay::decode_sample(*convoy_bytes);
        check(convoy_read&&convoy_read->convoy&&convoy_read->convoy->credits==75&&convoy_read->convoy->state(2)==1&&convoy_read->convoy->waypoints[1]->z==-9,"CRF8 convoy roundtrip");
        convoy_sample.convoy->selected=2;check(!replay::encode_sample(convoy_sample),"reject selected vehicle waypoint");
        convoy_sample.convoy=detail;convoy_sample.convoy->waypoints[1]->x=29;check(!replay::encode_sample(convoy_sample),"reject out of range waypoint");
        convoy_sample.convoy=detail;convoy_sample.convoy->flags|=Detail::maintenance|Detail::pending|Detail::repair_gate;check(!replay::encode_sample(convoy_sample),"reject cargo marker while repair blocked");
        convoy_sample.convoy=detail;convoy_sample.local.reset();check(!replay::encode_sample(convoy_sample),"reject detached convoy context");
        auto convoy_corrupt=*convoy_bytes;convoy_corrupt.back()^=1;check(!replay::decode_sample(convoy_corrupt),"CRF8 CRC");
        convoy_sample.local=convoy_goal;convoy_sample.convoy.reset();
        auto legacy_convoy=replay::encode_sample(convoy_sample);check(legacy_convoy&&replay::decode_sample(*legacy_convoy)->local&&!replay::decode_sample(*legacy_convoy)->convoy,"legacy CRF6 convoy remains readable");
        Ground convoy_ground;convoy_ground.height=2;
        r::Batches convoy_expected;r::append_convoy_station(convoy_expected,convoy_ground);
        r::append_convoy_recovery(convoy_expected,convoy_ground,{10,0,12},true);r::append_convoy_waypoint(convoy_expected,convoy_ground,{8,1,-9},2);r::append_cargo_marker(convoy_expected,convoy_ground,*convoy_goal.marker);
        check(convoy_expected.boxes.size()==48,"convoy station recovery waypoint and cargo geometry");
        replay::Timeline convoy_timeline;convoy_timeline.start(0);
        check(convoy_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},convoy_goal,{},detail)==replay::Timeline::Append::stored,"convoy detail capture");
        detail.waypoints[1].reset();detail.casualties[2].reset();detail.staging=2;detail.states=3u|(9u<<4)|(13u<<8);
        detail.flags|=Detail::maintenance|Detail::pending|Detail::repair_gate;convoy_goal.marker.reset();
        check(convoy_timeline.observe(50000,6,before,camera,0,nullptr,nullptr,{},{},convoy_goal,{},detail)==replay::Timeline::Append::stored,"convoy repair and staging capture");
        convoy_timeline.stop();
        auto convoy_terrain=replay::encode_ground(convoy_ground);check(convoy_terrain.has_value(),"convoy terrain");
        auto convoy_archive=replay::pack_archive(convoy_timeline,*convoy_terrain);check(convoy_archive.has_value(),"convoy archive");
        auto convoy_restored=replay::Archive::decode(*convoy_archive);check(convoy_restored.has_value(),"convoy archive roundtrip");
        replay::Playback convoy_player(std::move(*convoy_restored));
        r::Batches convoy_plain;r::scene_batches_into(convoy_plain,before,r::SpringStyle::simple,false);
        const auto convoy_count=convoy_plain.boxes.size();
        const auto convoy_matches=[&](const r::Batches& expected){
            const auto& boxes=convoy_player.batches().boxes;
            return boxes.size()==convoy_count+expected.boxes.size()&&std::equal(expected.boxes.begin(),expected.boxes.end(),boxes.begin()+static_cast<std::ptrdiff_t>(convoy_count));
        };
        r::Batches staging_expected;r::append_convoy_station(staging_expected,convoy_ground);r::append_convoy_staging(staging_expected,convoy_ground);
        check(convoy_player.select(49999,true,r::SpringStyle::simple)&&convoy_matches(convoy_expected),"convoy marker parity before repair");
        check(convoy_player.select(50000,false,r::SpringStyle::simple)&&convoy_matches(staging_expected),"repair gate hides cargo and restores staging");
        check(convoy_player.select(0,true,r::SpringStyle::simple)&&convoy_matches(convoy_expected),"reverse seek restores convoy markers");
    }
    {
        replay::LocalObjective target_goal{replay::LocalKind::training,cv::maps::Result::running,0,2,120,0,cv::maps::Medal::none,{}};
        replay::ReplayDetails extras;extras.targets={{{1,2,3},0.5},{{4,2,3},1}};
        replay::Sample target_sample{0,0,0,camera,before,{},{},{},{},target_goal,{},{},extras};
        auto health_bytes=replay::encode_sample(target_sample);check(health_bytes.has_value(),"CRF9 training encode");
        auto health_read=replay::decode_sample(*health_bytes);
        check(health_read&&health_read->details.targets.size()==2&&health_read->details.targets[0].health==0.5,"target health roundtrip");
        target_sample.details.targets[0].health=1.1;check(!replay::encode_sample(target_sample),"reject invalid health ratio");
        target_sample.details=extras;target_sample.details.targets[0].left.y=10001;check(!replay::encode_sample(target_sample),"reject invalid bar position");
        target_sample.details=extras;target_sample.local.reset();check(!replay::encode_sample(target_sample),"reject detached details");
        auto broken_health=*health_bytes;broken_health.back()^=1;check(!replay::decode_sample(broken_health),"CRF9 CRC");
        target_sample.local=target_goal;target_sample.local->total=32;target_sample.details.targets.assign(32,extras.targets[0]);
        auto maximum_bars=replay::encode_sample(target_sample);check(maximum_bars&&replay::decode_sample(*maximum_bars)->details.targets.size()==32,"maximum target bars");
        target_sample.details.targets.push_back(extras.targets[0]);check(!replay::encode_sample(target_sample),"reject excessive bars");
        replay::Timeline health_timeline;health_timeline.start(0);
        check(health_timeline.observe(0,0,before,camera,0,nullptr,nullptr,{},{},target_goal,{},{},extras)==replay::Timeline::Append::stored,"record target bars");
        extras.targets.erase(extras.targets.begin());target_goal.completed=1;target_goal.score=100;
        check(health_timeline.observe(50000,6,before,camera,0,nullptr,nullptr,{},{},target_goal,{},{},extras)==replay::Timeline::Append::stored,"record target destruction");
        extras.targets.clear();target_goal.completed=2;target_goal.result=cv::maps::Result::success;
        check(health_timeline.observe(100000,12,before,camera,0,nullptr,nullptr,{},{},target_goal)==replay::Timeline::Append::stored,"record no surviving bars");
        health_timeline.stop();
        Ground health_ground;auto health_terrain=replay::encode_ground(health_ground);check(health_terrain.has_value(),"health terrain");
        auto health_archive=replay::pack_archive(health_timeline,*health_terrain);check(health_archive.has_value(),"health archive");
        auto health_restored=replay::Archive::decode(*health_archive);check(health_restored.has_value(),"health archive decode");
        replay::Playback health_player(std::move(*health_restored));
        r::Batches health_plain;r::scene_batches_into(health_plain,before,r::SpringStyle::simple,false);
        const auto health_count=health_plain.boxes.size();
        check(health_player.select(49999,true,r::SpringStyle::simple)&&health_player.batches().boxes.size()==health_count+4,"bars held before destruction");
        check(health_player.select(50000,false,r::SpringStyle::simple)&&health_player.batches().boxes.size()==health_count+2,"one bar after destruction");
        check(health_player.select(100000,true,r::SpringStyle::simple)&&health_player.batches().boxes.size()==health_count,"no destroyed target bars");
        check(health_player.select(0,true,r::SpringStyle::simple)&&health_player.batches().boxes.size()==health_count+4,"reverse health seek");
        replay::LocalObjective repair_goal{replay::LocalKind::convoy,cv::maps::Result::running,0,3,120,0,cv::maps::Medal::none,{}};
        replay::ConvoyDetail repair_detail;repair_detail.selected=1;repair_detail.flags=replay::ConvoyDetail::maintenance|replay::ConvoyDetail::pending|replay::ConvoyDetail::overhaul;
        replay::ReplayDetails repair_extras;repair_extras.condition=replay::ConvoyCondition{{1,0.5,0.75},25,80};
        replay::Sample repair_sample{0,0,0,camera,before,{},{},{},{},repair_goal,{},repair_detail,repair_extras};
        auto repair_bytes=replay::encode_sample(repair_sample);check(repair_bytes.has_value(),"CRF9 convoy condition");
        auto repair_read=replay::decode_sample(*repair_bytes);check(repair_read&&repair_read->details.condition&&repair_read->details.condition->integrity[1]==0.5&&repair_read->details.condition->overhaul_price==80,"condition roundtrip");
        repair_sample.details.condition->integrity[0]=-1;check(!replay::encode_sample(repair_sample),"reject negative integrity");
        repair_sample.details=repair_extras;repair_sample.convoy.reset();check(!replay::encode_sample(repair_sample),"reject condition without convoy");
    }
    {
        const std::array<std::uint8_t,9> crc_reference{'1','2','3','4','5','6','7','8','9'};
        check(replay::crc32(crc_reference)==0xcbf43926u&&replay::crc32({})==0,"IEEE CRC32 reference");
        replay::Recorder mixed_recorder;
        Ground mixed_ground;mixed_ground.height=2;
        check(mixed_recorder.start(0,false,mixed_ground),"mixed format recording");
        check(mixed_recorder.observe(50000,6,old_scene,camera,0)==replay::Timeline::Append::stored,"mixed CRF1");
        check(mixed_recorder.observe(100000,6,visual,camera,0)==replay::Timeline::Append::stored,"mixed CRF2");
        check(mixed_recorder.observe(150000,6,electric_replay,camera,0)==replay::Timeline::Append::stored,"mixed CRF3");
        cv::net::Roster mixed_roster;mixed_roster.epoch=77;mixed_roster.tick=120;mixed_roster.elapsed=120;mixed_roster.capacity=2;mixed_roster.round=1;
        mixed_roster.players={1,2};mixed_roster.competition=cv::net::Competition::race;mixed_roster.phase=cv::net::MatchPhase::running;
        mixed_roster.members={{1,1,0,0,true},{2,2,0,0,true}};
        check(mixed_recorder.observe(200000,6,before,camera,0,&mixed_roster)==replay::Timeline::Append::stored,"mixed CRF4");
        check(mixed_recorder.observe(250000,6,before,camera,0,&mixed_roster,nullptr,1u)==replay::Timeline::Append::stored,"mixed CRF5");
        replay::LocalObjective mixed_local{replay::LocalKind::training,cv::maps::Result::running,0,2,120,0,cv::maps::Medal::none,{}};
        check(mixed_recorder.observe(300000,6,before,camera,0,nullptr,nullptr,{},{},mixed_local)==replay::Timeline::Append::stored,"mixed CRF6");
        replay::AiMatch mixed_ai;mixed_ai.mode=8;mixed_ai.gates=3;mixed_ai.ticks=120;mixed_ai.friendly=1;mixed_ai.enemy=1;
        check(mixed_recorder.observe(350000,6,before,camera,0,nullptr,nullptr,{},{},{},mixed_ai)==replay::Timeline::Append::stored,"mixed CRFA");
        replay::LocalObjective mixed_convoy{replay::LocalKind::convoy,cv::maps::Result::running,0,3,120,0,cv::maps::Medal::none,{}};
        replay::ConvoyDetail mixed_detail;mixed_detail.selected=1;mixed_detail.flags=replay::ConvoyDetail::route;
        check(mixed_recorder.observe(400000,6,before,camera,0,nullptr,nullptr,{},{},mixed_convoy,{},mixed_detail)==replay::Timeline::Append::stored,"mixed CRF8");
        replay::ReplayDetails mixed_extras;mixed_extras.targets={{{1,2,3},0.5}};
        check(mixed_recorder.observe(450000,6,before,camera,cv::play::AudioFrame::impact,nullptr,nullptr,{},{},mixed_local,{},{},mixed_extras)==replay::Timeline::Append::stored,"mixed CRF9");
        const auto mixed_serial=mixed_recorder.serial();
        auto mixed_chunk=mixed_recorder.checkpoint(mixed_serial,0);
        check(mixed_chunk.has_value(),"mixed recovery chunk");
        cv::net::Reader mixed_header(std::span<const std::uint8_t>(*mixed_chunk).first(16));
        check(mixed_header.u32()==0x314a5243u&&mixed_header.u32()==0&&mixed_header.u32()==9,"all versions in checkpoint");
        const auto mixed_terrain_size=mixed_header.u32();
        std::size_t mixed_offset=16+mixed_terrain_size;
        constexpr std::array<std::uint32_t,9> mixed_formats{{replay::frame_magic,replay::frame_visual_magic,replay::frame_state_magic,
            replay::frame_context_magic,replay::frame_perspective_magic,replay::frame_local_magic,replay::frame_ai_layout_magic,
            replay::frame_convoy_magic,replay::frame_detail_magic}};
        for(unsigned version=1;version<=mixed_formats.size();++version){
            cv::net::Reader frame_length(std::span<const std::uint8_t>(*mixed_chunk).subspan(mixed_offset,4));
            const auto mixed_length=frame_length.u32();mixed_offset+=4;
            const auto mixed_data=std::span<const std::uint8_t>(*mixed_chunk).subspan(mixed_offset,mixed_length);
            check(cv::net::Reader(mixed_data).u32()==mixed_formats[version-1]&&replay::decode_sample(mixed_data).has_value(),"checkpoint version and decode");
            if(version==9){
                const auto resign_mixed=[](replay::Bytes& bytes){
                    cv::net::Writer checksum;checksum.u32(replay::crc32(std::span<const std::uint8_t>(bytes).first(bytes.size()-4)));
                    const auto tail=checksum.finish();std::copy(tail.begin(),tail.end(),bytes.end()-4);
                };
                replay::Bytes malformed_count(mixed_data.begin(),mixed_data.end());malformed_count[8]=33;resign_mixed(malformed_count);
                check(!replay::decode_sample(malformed_count),"CRF9 rejects oversized count with valid CRC");
                replay::Bytes nested_detail(mixed_data.begin(),mixed_data.end());nested_detail[32+3]='9';resign_mixed(nested_detail);
                check(!replay::decode_sample(nested_detail),"CRF9 rejects recursive envelope with valid CRC");
            }
            mixed_offset+=mixed_length;
        }
        check(mixed_offset==mixed_chunk->size(),"no trailing checkpoint bytes");
        mixed_recorder.stop();auto mixed_archive=mixed_recorder.archive(mixed_serial);check(mixed_archive.has_value(),"mixed archive");
        auto mixed_restored=replay::Archive::decode(*mixed_archive);check(mixed_restored&&mixed_restored->timeline.count()==9,"mixed archive validated");
        auto mixed_inner=mixed_restored->timeline.finish();check(mixed_inner.has_value(),"mixed CRP1");
        check(std::equal(mixed_chunk->begin()+static_cast<std::ptrdiff_t>(16+mixed_terrain_size),mixed_chunk->end(),mixed_inner->begin()+8,mixed_inner->end()-4),"journal frame bytes equal normal archive");
        replay::Playback mixed_viewer(std::move(*mixed_restored));
        check(mixed_viewer.step(0,1)==50000&&mixed_viewer.step(50000,1)==100000,"delayed first sample stepping");
        for(unsigned version=9;version>0;--version){
            check(mixed_viewer.select(version*50000ull,true,r::SpringStyle::simple),"mixed reverse seek");
            const auto* context=mixed_viewer.context();
            check(context&&context->time_us==version*50000ull,"exact mixed sample");
            check(context->roster.has_value()==(version==4||version==5)&&context->viewer.has_value()==(version==5)&&
                context->local.has_value()==(version==6||version==8||version==9)&&context->ai.has_value()==(version==7)&&
                context->convoy.has_value()==(version==8)&&context->details.targets.size()==(version==9?1u:0u),"no stale mixed context");
        }
        check(mixed_viewer.audio_track(400000,450000).size()==2,"clip excludes terminal audio at end");
        auto invalid_mixed=*mixed_inner;
        invalid_mixed[12]=0xff; // unsupported frame magic, even if archive CRC is valid
        cv::net::Writer mixed_crc;mixed_crc.u32(replay::crc32(std::span<const std::uint8_t>(invalid_mixed).first(invalid_mixed.size()-4)));
        const auto mixed_suffix=mixed_crc.finish();std::copy(mixed_suffix.begin(),mixed_suffix.end(),invalid_mixed.end()-4);
        check(!replay::Timeline::decode(invalid_mixed),"reject corrupt mixed archive with recomputed outer CRC");
        check(mixed_recorder.acknowledge(mixed_serial),"mixed archive acknowledgement");
    }
    replay::Timeline timeline;
    timeline.start(100000);
    check(timeline.observe(100000,0,before,camera,0)==replay::Timeline::Append::stored,"first snapshot");
    check(timeline.observe(120000,2,before,camera,cv::play::AudioFrame::pulse)==replay::Timeline::Append::ignored,"rate cap");
    check(timeline.observe(250000,18,scene,camera,cv::play::AudioFrame::impact)==replay::Timeline::Append::stored&&timeline.missed()==2,"real timestamps and missed intervals");
    auto early=timeline.at(149999),late=timeline.at(150000);
    check(early&&late&&early->scene.ropes.size()==1&&late->scene.ropes.empty()&&late->audio==(cv::play::AudioFrame::impact|cv::play::AudioFrame::pulse),"seek across fracture and accumulated cues");
    check(!timeline.finish(),"cannot export active timeline");timeline.stop();
    auto archive=timeline.finish();check(archive&&archive->size()==timeline.bytes(),"exact archive byte count");
    auto imported=replay::Timeline::decode(*archive);check(imported&&imported->count()==2&&imported->duration()==150000&&imported->missed()==2,"archive roundtrip");
    replay::Playback playback(std::move(*imported));
    check(playback.audio_between(-1,0)==0&&playback.audio_between(0,149999)==0,"replay cues do not precede timestamp");
    check((playback.audio_between(149999,150000)&255)==(cv::play::AudioFrame::impact|cv::play::AudioFrame::pulse),"replay crossed cues");
    check((playback.audio_between(150000,150000)&255)==0&&playback.audio_between(150000,0)==0,"no repeated or reverse cues");
    {
        replay::Timeline sounds;sounds.start(0);
        const auto motor=std::uint64_t(70)<<8;
        check(sounds.observe(0,0,before,camera,motor|cv::play::AudioFrame::pulse)==replay::Timeline::Append::stored&&
            sounds.observe(50000,6,before,camera,motor|cv::play::AudioFrame::impact)==replay::Timeline::Append::stored&&
            sounds.observe(400000,48,scene,camera,cv::play::AudioFrame::success)==replay::Timeline::Append::stored,"sound recording");
        sounds.stop();auto sound_bytes=sounds.finish();check(sound_bytes.has_value(),"sound archive");
        auto decoded_sounds=replay::Timeline::decode(*sound_bytes);check(decoded_sounds.has_value(),"decode sound archive");
        replay::Playback sound_player(std::move(*decoded_sounds));
        check(sound_player.audio_between(-1,0)==(motor|cv::play::AudioFrame::pulse),"start sound");
        check(sound_player.audio_between(0,50000)==(motor|cv::play::AudioFrame::impact),"cross sound");
        check(sound_player.audio_between(50000,100000)==motor&&sound_player.audio_between(100000,200000)==0,"fresh loops and silent gaps");
        check(sound_player.audio_between(0,400000)==0,"discard old cues after long stall");
        check(sound_player.audio_between(350000,400000)==cv::play::AudioFrame::success,"terminal sound");
        const auto audio_clip=sound_player.audio_track(25000,400000);
        check(audio_clip==std::vector<std::uint64_t>{0,motor|cv::play::AudioFrame::pulse,50000,motor|cv::play::AudioFrame::impact},"offline audio exact timestamps and preceding state");
        check(sound_player.audio_track(50000,400000)==std::vector<std::uint64_t>{50000,motor|cv::play::AudioFrame::impact},"exclusive end and exact start");
        check(sound_player.audio_track(400000,400000).empty(),"empty audio range");
    }
    check(playback.count()==2&&playback.duration()==150000,"playback metadata");
    check(playback.step(0,1)==150000&&playback.step(150000,-1)==0&&playback.step(149999,-1)==0,"exact sample stepping");
    check(playback.select(0,true,cv::render::SpringStyle::simple),"original camera");
    const auto original=playback.camera().target;
    const auto legacy_batches=playback.batches();
    check(playback.select(0,true,r::SpringStyle::simple,0,0,1,0,0,true),"toggle detailed replay same sample");
    check(playback.batches().boxes.size()>legacy_batches.boxes.size(),"replay expands model geometry");
    check(playback.select(0,true,r::SpringStyle::simple)&&playback.batches().boxes==legacy_batches.boxes&&playback.batches().cylinders==legacy_batches.cylinders,"toggle replay restores lightweight geometry");
    check(playback.select(150000,false,cv::render::SpringStyle::coil,0.2,0,1,2,3)&&playback.camera().target.x==original.x+2,"independent adjustable camera");
    check(playback.select(0,true,cv::render::SpringStyle::simple)&&playback.camera().target.x==original.x,"return original camera");
    // Short, regular replay intervals interpolate only stable geometry
    // and recorded camera; discrete states and link topology stay earlier.
    {
        r::Scene start_scene,end_scene,expected_scene;
        r::Instance item{{r::Kind::part,101,0},7,{{0,2,0},{0.5,0.5,0.5}},{1,0,0}};
        item.visual_id="block";
        start_scene.instances.push_back(item);
        auto detached=item;detached.key.id=102;detached.shape.center={0,3,0};
        start_scene.instances.push_back(detached);
        auto removed=item;removed.key.id=103;removed.shape.center={0,4,0};start_scene.instances.push_back(removed);
        start_scene.ropes.push_back({{0,2,0},{0,3,0}});
        end_scene=start_scene;
        end_scene.instances[0].shape.center.x=2;
        end_scene.instances[0].shape.axes=r::axes(rotation_delta({0,1,0},1.0));
        end_scene.instances[0].color={0,1,0};end_scene.instances[0].visual_health=0.5;
        end_scene.instances[1].owner=8;end_scene.instances[1].shape.center.x=4;
        end_scene.instances.pop_back();
        auto spawned=item;spawned.key.id=104;end_scene.instances.push_back(spawned);end_scene.ropes.clear();
        replay::blend_replay_scene(expected_scene,start_scene,end_scene,0.5);
        check(expected_scene.instances.size()==3&&expected_scene.instances[2].key.id==103&&expected_scene.ropes.size()==1,"replay topology held before timestamp");
        check(near(expected_scene.instances[0].shape.center.x,1)&&norm(expected_scene.instances[0].shape.axes[0]-r::axes(rotation_delta({0,1,0},0.5))[0])<1e-8,"replay rigid midpoint");
        check(expected_scene.instances[0].color.x==1&&expected_scene.instances[0].visual_health==1&&expected_scene.instances[1].shape.center.x==0,"replay damage and changed owner held");
        replay::blend_replay_scene(expected_scene,start_scene,end_scene,1);
        check(expected_scene.instances[2].key.id==104&&expected_scene.ropes.empty(),"exact recorded topology at endpoint");
        r::OrbitCamera from_camera,to_camera;from_camera.yaw=3.0;to_camera.yaw=-3.0;to_camera.target={2,0,0};to_camera.distance=20;
        replay::Timeline smooth;
        smooth.start(0);
        check(smooth.observe(0,0,start_scene,from_camera,0)==replay::Timeline::Append::stored&&
            smooth.observe(50000,6,end_scene,to_camera,0)==replay::Timeline::Append::stored&&
            smooth.observe(250000,30,start_scene,from_camera,0)==replay::Timeline::Append::stored,"smooth timeline");
        smooth.stop();
        replay::Playback viewer(std::move(smooth));
        check(viewer.select(0,true,r::SpringStyle::simple),"smooth start");
        const auto start_batches=viewer.batches();
        check(viewer.select(25000,true,r::SpringStyle::simple)&&near(viewer.camera().target.x,1)&&near(viewer.camera().distance,15)&&
            near(std::abs(viewer.camera().yaw),std::acos(-1.0))&&viewer.batches().boxes!=start_batches.boxes,"interpolated camera and geometry");
        const auto mid_batches=viewer.batches();
        check(viewer.select(25000,false,r::SpringStyle::simple,0,0,1,2,0)&&near(viewer.camera().target.x,3),"free camera begins at displayed pose");
        check(viewer.select(50000,false,r::SpringStyle::simple)&&near(viewer.camera().target.x,3),"free camera independent of scene time");
        const auto end_batches=viewer.batches();
        check(viewer.select(150000,true,r::SpringStyle::simple)&&viewer.batches().boxes==end_batches.boxes&&near(viewer.camera().target.x,2),"large gap held without extrapolation");
        check(viewer.select(25000,true,r::SpringStyle::simple)&&viewer.batches().boxes==mid_batches.boxes&&near(viewer.camera().target.x,1),"backward seek same interpolation");
        check(viewer.select(0,true,r::SpringStyle::simple)&&viewer.batches().boxes==start_batches.boxes&&viewer.step(25000,1)==50000&&viewer.step(25000,-1)==0,"exact sample stepping unchanged");
    }
    auto bad=*archive;bad.back()^=1;check(!replay::Timeline::decode(bad),"archive integrity");
    bad=*archive;bad.pop_back();check(!replay::Timeline::decode(bad),"truncated archive");
    replay::Timeline tiny(16);tiny.start(0);
    check(tiny.observe(0,0,scene,camera,0)==replay::Timeline::Append::stopped&&tiny.state()==replay::Timeline::State::limit&&!tiny.finish(),"bounded memory");
    timeline.start(0);check(timeline.count()==0&&timeline.state()==replay::Timeline::State::recording,"explicit new capture");
    check(timeline.observe(0,0,before,camera,0)==replay::Timeline::Append::stored,"restart");
    check(timeline.observe(50,0,before,camera,0)==replay::Timeline::Append::ignored&&timeline.observe(49,0,before,camera,0)==replay::Timeline::Append::stopped,"reject backwards time");
    replay::LanRoundCapture round_capture;
    check(!round_capture.eligible(false,true,true,false,1)&&!round_capture.eligible(true,false,true,false,1)&&!round_capture.eligible(true,true,false,false,1),"LAN auto opt-in and synchronized running phase");
    check(round_capture.eligible(true,true,true,false,1),"first round eligible");round_capture.mark(1);
    check(round_capture.matches(1)&&!round_capture.eligible(true,true,true,false,1),"manual stop or limit prevents restarting the same round");
    check(!round_capture.matches(2)&&!round_capture.eligible(true,true,true,true,2)&&round_capture.eligible(true,true,true,false,2),"new round waits for previous archive acknowledgment");
    round_capture.mark(2);round_capture.reset();check(round_capture.eligible(true,true,true,false,2),"new room resets round policy");
    replay::Recorder recording;
    check(recording.start(100000,true)&&recording.active()&&!recording.start(100001,false),"one active recorder");
    recording.observe(100000,1,before,camera,0);
    auto chunk0=recording.checkpoint(recording.serial(),0);
    check(chunk0&&chunk0->size()<1024u*1024u,"bounded active checkpoint");
    cv::net::Reader chunk_head(std::span<const std::uint8_t>(*chunk0).first(16));
    check(chunk_head.u32()==0x314a5243u&&chunk_head.u32()==0&&chunk_head.u32()==1&&chunk_head.u32()>=8,"first checkpoint carries terrain");
    recording.observe(150000,6,scene,camera,0);
    auto chunk1=recording.checkpoint(recording.serial(),1);
    check(chunk1.has_value(),"next checkpoint");
    cv::net::Reader next_head(std::span<const std::uint8_t>(*chunk1).first(16));
    check(next_head.u32()==0x314a5243u&&next_head.u32()==1&&next_head.u32()==1&&next_head.u32()==0,"subsequent chunk has only new frames");
    check(!recording.checkpoint(recording.serial()+1,0)&&!recording.checkpoint(recording.serial(),2),"reject stale and empty checkpoint");
    recording.stop();
    auto saved=recording.archive(recording.serial());
    check(saved&&recording.pending()&&!recording.start(200000,false)&&!recording.acknowledge(recording.serial()+1),"retain unsaved archive");
    check(recording.acknowledge(recording.serial())&&!recording.pending()&&recording.start(200000,false),"new fragment after durable acknowledgment");
    replay::Recorder terrain_recording;
    check(terrain_recording.start(0,false,g),"record with terrain");
    terrain_recording.observe(0,1,before,camera,0);terrain_recording.observe(50000,6,scene,camera,0);terrain_recording.stop();
    auto with_ground=terrain_recording.archive(terrain_recording.serial());check(with_ground.has_value(),"v2 archive");
    auto restored=replay::Archive::decode(*with_ground);
    check(restored&&restored->has_terrain&&restored->timeline.count()==2&&restored->timeline.duration()==50000&&restored->ground.field&&near(restored->ground.sample({11,0,-2}).height,g.sample({11,0,-2}).height)&&restored->ground.sample({11,0,-2}).surface==Surface::mud,"terrain parity");
    auto damaged=*with_ground;damaged[14]^=1;check(!replay::Archive::decode(damaged),"terrain integrity");
    auto legacy=replay::Archive::decode(*archive);check(legacy&&!legacy->has_terrain,"v1 explicitly scene only");
    replay::Playback terrain_playback(std::move(*restored));
    check(terrain_playback.has_terrain()&&terrain_playback.select(50000,true,r::SpringStyle::simple)&&near(terrain_playback.ground().sample({11,0,-2}).height,g.sample({11,0,-2}).height),"playback owns terrain");
    Ground flat;flat.height=2.5;flat.base=Surface::ice;flat.boundary=4;flat.beyond=Surface::mud;
    auto flat_bytes=replay::encode_ground(flat);check(flat_bytes.has_value(),"flat terrain encode");
    auto flat_decoded=replay::decode_ground(*flat_bytes);
    check(flat_decoded&&flat_decoded->height==2.5&&flat_decoded->at({0,0,5})==Surface::mud&&flat_decoded->at({0,0,0})==Surface::ice,"flat material boundary");
    flat_bytes->pop_back();check(!replay::decode_ground(*flat_bytes),"reject truncated terrain");
    std::cout<<"render scene and replay timeline checks passed\n";
}
