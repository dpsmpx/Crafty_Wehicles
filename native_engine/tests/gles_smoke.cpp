#include "gles_renderer.h"
#include "gpu_timer.h"
#include <EGL/egl.h>
#include <cstdlib>
#include <algorithm>
#include <iostream>
#include <limits>
#include <utility>
namespace r=cv::render;
using namespace cv::physics;
void check(bool pass,const char* message){if(!pass){std::cerr<<message<<'\n';std::exit(1);}}
int main(int argc,char** argv){
    const bool require_compound_parity=argc==2&&std::string_view(argv[1])=="--require-compound-parity";
    constexpr int width=128,height=128;
    EGLDisplay display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    check(display!=EGL_NO_DISPLAY&&eglInitialize(display,nullptr,nullptr),"EGL initialization");
    check(eglBindAPI(EGL_OPENGL_ES_API)==EGL_TRUE,"EGL API");
    const EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x0040,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};
    EGLConfig config{};EGLint count=0;
    check(eglChooseConfig(display,ca,&config,1,&count)==EGL_TRUE&&count==1,"ES3 config");
    const EGLint sa[]={EGL_WIDTH,width,EGL_HEIGHT,height,EGL_NONE};
    const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,sa);
    auto context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctx);
    check(surface!=EGL_NO_SURFACE&&context!=EGL_NO_CONTEXT&&eglMakeCurrent(display,surface,surface,context)==EGL_TRUE,"EGL context");
    std::cout<<"GLES renderer: "<<glGetString(GL_RENDERER)<<'\n';
    r::GpuTimer timer;
    const bool timing=timer.initialize();
    r::GlesRenderer renderer;
    check(renderer.initialize(),renderer.error().c_str());
    check(renderer.initialize(),"idempotent init");
    auto mesh=r::terrain_mesh(Ground{},10);
    check(mesh&&renderer.set_terrain(*mesh),renderer.error().c_str());
    r::Scene scene;
    scene.instances.push_back({{r::Kind::prop,1,0},1,{{-1,0.75,0},{0.6,0.75,0.6}},{1,0.05,0.05}});
    scene.instances.push_back({{r::Kind::prop,2,0},2,{{1,0.75,0},{0.6,0.75,0.6},{{{1,0,0},{0,1,0},{0,0,1}}},ShapeKind::prism24},{0.05,1,0.05}});
    scene.springs.push_back({{-1,1.7,0},{1,1.7,0}});
    scene.ropes.push_back({{-1,1.6,0},{1,1.6,0}});
    r::OrbitCamera camera;camera.target={0,0.9,0};camera.yaw=0;camera.pitch=0.25;camera.distance=5;
    auto matrix=camera.matrix(1);check(bool(matrix),"camera");
    auto simple=r::scene_batches(scene,r::SpringStyle::simple);
    if(timing)check(timer.begin(),"GPU query begin");
    auto stats=renderer.render(simple,*matrix,width,height);
    timer.end();
    check(stats&&stats->base_shader&&stats->draws==3&&stats->instances==7,renderer.error().c_str());
    std::vector<unsigned char> pixels(width*height*4);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    check(glGetError()==GL_NO_ERROR,"pixel read");
    unsigned red=0,green=0;
    for(std::size_t i=0;i<pixels.size();i+=4){
        if(pixels[i]>70&&pixels[i]>3*int(pixels[i+1])&&pixels[i]>3*int(pixels[i+2]))++red;
        if(pixels[i+1]>70&&pixels[i+1]>3*int(pixels[i])&&pixels[i+1]>3*int(pixels[i+2]))++green;
    }
    check(red>100&&green>100,"box and cylinder pixels visible");
    // Default and explicit base remain pixel-identical.
    auto repeat=renderer.render(simple,*matrix,width,height,100,true,false);
    check(stats->uploaded_bytes==stats->instances*sizeof(r::PackedInstance)&&stats->upload_batches==3,"initial uploads");
    check(repeat&&repeat->uploaded_bytes==0&&repeat->reused_bytes==stats->uploaded_bytes&&repeat->reused_batches==3,"unchanged geometry reused");
    std::vector<unsigned char> baseline(pixels.size());
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(baseline==pixels,"base pixel parity");
    auto changed=simple;changed.boxes.front().color={0.05f,0.05f,1.0f};
    auto changed_stats=renderer.render(changed,*matrix,width,height);
    check(changed_stats&&changed_stats->upload_batches==1&&changed_stats->uploaded_bytes==sizeof(r::PackedInstance)&&changed_stats->reused_bytes==(changed_stats->instances-1)*sizeof(r::PackedInstance)&&changed_stats->reused_batches==2,"only changed batch uploaded");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(baseline!=pixels,"changed tint not stale");
    auto restored=renderer.render(simple,*matrix,width,height);
    check(restored&&restored->upload_batches==1,"restore changed batch");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(baseline==pixels,"restored pixels");
    auto empty=renderer.render(r::Batches{},*matrix,width,height);
    check(empty&&empty->draws==1&&empty->uploaded_bytes==0,"empty batches not drawn");
    auto reappear=renderer.render(simple,*matrix,width,height);
    check(reappear&&reappear->draws==3&&reappear->uploaded_bytes==0,"unchanged batches reappear");
    auto invalid_batch=simple;invalid_batch.boxes.front().model[0]=std::numeric_limits<float>::quiet_NaN();
    check(!renderer.render(invalid_batch,*matrix,width,height),"invalid changed batch rejected");
    auto after_invalid=renderer.render(simple,*matrix,width,height);
    check(after_invalid&&after_invalid->uploaded_bytes==0,"valid resident cache survives invalid input");
    auto moved_camera=camera;moved_camera.yaw+=0.1;auto moved_matrix=moved_camera.matrix(1);
    check(moved_matrix.has_value(),"moved camera matrix");
    auto camera_only=renderer.render(simple,*moved_matrix,width,height);
    check(camera_only&&camera_only->uploaded_bytes==0,"camera-only movement reuses geometry");
    for(bool linear:{false,true}){
        auto low=renderer.render(simple,*matrix,width,height,50,linear,false);
        check(low&&low->render_width==64&&low->render_height==64&&!low->scale_fallback,"scaled target");
        check(low->draws==stats->draws&&low->instances==stats->instances&&low->triangles==stats->triangles,"scale preserves scene");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
        check(glGetError()==GL_NO_ERROR,"scaled presentation read");
        unsigned visible=0;for(std::size_t i=0;i<baseline.size();i+=4)if(baseline[i]>70&&baseline[i]>3*int(baseline[i+1]))++visible;
        check(visible>50,"scaled scene visible");
    }
    auto high=renderer.render(simple,*matrix,width,height,100,true,true);
    check(high&&!high->base_shader&&high->render_width==width&&high->render_height==height,"high returns to full target");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(glGetError()==GL_NO_ERROR&&baseline!=pixels,"material option changes pixels");
    auto textured=renderer.render(simple,*matrix,width,height,100,true,false,false,true,100);
    check(textured&&!textured->base_shader&&textured->texture&&textured->draws==stats->draws&&textured->post_draws==0,"texture resource without post");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(glGetError()==GL_NO_ERROR&&baseline!=pixels,"texture affects pixels");
    std::array<std::vector<unsigned char>,4> variant_pixels;
    for(unsigned pass=0;pass<2;++pass)for(unsigned mask:{3u,1u,0u,2u}){
        auto variant=renderer.render(simple,*matrix,width,height,100,true,bool(mask&1),false,bool(mask&2));
        check(variant&&variant->base_shader==(mask==0)&&variant->texture==bool(mask&2)&&variant->draws==stats->draws,"specialized shader selection");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
        check(glGetError()==GL_NO_ERROR,"variant pixels");
        if(!pass)variant_pixels[mask]=baseline;
        else check(variant_pixels[mask]==baseline,"variant switching pixel parity");
    }
    check(variant_pixels[0]==pixels&&variant_pixels[1]!=pixels&&variant_pixels[2]!=pixels&&variant_pixels[3]!=variant_pixels[1]&&variant_pixels[3]!=variant_pixels[2],"all effects remain visible");
    auto bright=renderer.render(simple,*matrix,width,height,100,true,false,false,false,120);
    check(bright&&bright->brightness==120&&bright->post_draws==1&&!bright->post_fallback,"brightness composite");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(glGetError()==GL_NO_ERROR,"brightness pixels");
    unsigned increases=0;
    for(std::size_t i=0;i<pixels.size();i+=4)for(std::size_t c=0;c<3;++c){
        check(int(baseline[i+c])+1>=pixels[i+c],"brightening monotonic");
        if(baseline[i+c]>pixels[i+c]+1)++increases;
    }
    check(increases>100,"brightness visibly changes midtones");
    for(int scale:{50,100}){
        auto aa=renderer.render(simple,*matrix,width,height,scale,true,false,true,false,100);
        check(aa&&aa->fxaa&&aa->post_draws==1&&!aa->post_fallback&&aa->draws==stats->draws,"FXAA at both scales");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
        check(glGetError()==GL_NO_ERROR&&baseline!=pixels,"FXAA pixels");
    }
    // GLES may expose 4x but round a 2x request upward. Compare against exact format support.
    auto supports=[](GLenum format,int samples){
        GLint n=0;glGetInternalformativ(GL_RENDERBUFFER,format,GL_NUM_SAMPLE_COUNTS,1,&n);
        if(n<=0||n>64)return false;
        std::vector<GLint> counts(static_cast<std::size_t>(n));
        glGetInternalformativ(GL_RENDERBUFFER,format,GL_SAMPLES,n,counts.data());
        return std::find(counts.begin(),counts.end(),samples)!=counts.end();
    };
    for(int count:{2,4})for(int scale:{50,100}){
        bool expected=supports(GL_RGBA8,count)&&supports(GL_DEPTH_COMPONENT24,count);
        auto aa=renderer.render(simple,*matrix,width,height,scale,true,false,true,false,100,count);
        check(aa&&aa->draws==stats->draws&&aa->fxaa&&aa->post_draws==1,"MSAA combined with FXAA");
        check(aa->samples==(expected?count:0)&&aa->msaa_fallback!=expected,"exact supported sample count or fallback");
        check(aa->single_sample_depth!=expected,"resolve-only framebuffer has no redundant depth; fallback retains depth");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
        check(glGetError()==GL_NO_ERROR,"MSAA resolved pixels");
        unsigned visible=0;for(std::size_t i=0;i<baseline.size();i+=4)if(baseline[i]>70&&baseline[i]>3*int(baseline[i+1]))++visible;
        check(visible>50,"MSAA scene visible");
    }
    // At fixed dimensions, toggle single-sample depth off/on without changing
    // the color texture or losing depth testing on the non-MSAA path.
    auto single=renderer.render(simple,*matrix,width,height,100,true,false,true,false);
    check(single&&single->single_sample_depth&&single->fxaa,"single-sample depth attached");
    std::vector<unsigned char> single_pixels(pixels.size());
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,single_pixels.data());
    for(int pass=0;pass<2;++pass){
        auto multi=renderer.render(simple,*matrix,width,height,100,true,false,true,false,100,4);
        check(multi&&multi->single_sample_depth==(multi->samples==0),"MSAA depth ownership");
        auto again=renderer.render(simple,*matrix,width,height,100,true,false,true,false);
        check(again&&again->single_sample_depth&&again->fxaa&&!again->post_fallback,"single-sample depth restored");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
        check(glGetError()==GL_NO_ERROR&&baseline==single_pixels,"same-size depth toggle pixel parity");
    }
    auto direct=renderer.render(simple,*matrix,width,height);
    check(direct&&!direct->single_sample_depth,"return to direct path releases optional depth");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(baseline==pixels,"optional effects preserve default pixels");
    auto coil=r::scene_batches(scene,r::SpringStyle::coil);
    auto detailed=renderer.render(coil,*matrix,width,height);
    check(detailed&&detailed->draws==3&&detailed->instances==stats->instances+47&&detailed->triangles>stats->triangles,"coil uses same batch");
    // Large terrain deliberately references an index above uint16 range.
    auto large=*mesh;
    large.vertices.resize(65537,large.vertices.front());
    large.vertices.back()=large.vertices[large.indices[0]];
    large.indices[0]=65536;
    check(renderer.set_terrain(large),"32-bit index mesh");
    auto large_stats=renderer.render(simple,*matrix,width,height);
    check(large_stats&&large_stats->upload_batches==2&&large_stats->draws==3,"new terrain and changed spring batch uploaded");
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline.data());
    check(baseline==pixels,"large index pixel parity");
    check(renderer.set_terrain(*mesh),"restore compact terrain");
    auto invalid=*mesh;invalid.indices[0]=999999;
    check(!renderer.set_terrain(invalid),"invalid terrain rejected");
    check(bool(renderer.render(simple,*matrix,width,height)),"terrain retained");
    check(!renderer.render(simple,*matrix,0,height),"invalid viewport");
    renderer.release();check(!renderer.ready()&&renderer.initialize(),"resource recreation");
    auto fresh=renderer.render(simple,*matrix,width,height);
    check(fresh&&fresh->upload_batches==2&&fresh->reused_batches==0,"draw after recreate uploads fresh buffers");
    auto recreated=renderer.render(simple,*matrix,width,height,75,true,true,true,true,90);
    check(recreated&&recreated->texture&&recreated->fxaa&&recreated->brightness==90,"optional resources recreated");
    if(timing){
        glFinish(); // test only; never in production timer path
        timer.poll();
        if(auto ms=timer.latest())check(*ms>=0,"GPU time valid");
        timer.reset_samples();check(!timer.latest(),"timer reset");
    }
    // Isolate a part against a constant clear color, and move the camera
    // with it. Its projected image must retain its material pattern.
    renderer.release();check(renderer.initialize(),"material motion test initialization");
    r::Scene part_scene;
    part_scene.instances.push_back({{r::Kind::prop,1,0},1,{{0,0,0},{0.5,0.375,0.25}},{0.8,0.7,0.6}});
    auto part=r::batches(part_scene);
    r::Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    auto shifted=part;
    shifted.boxes.front().model[12]=0.375f;
    shifted.boxes.front().model[13]=-0.25f;
    auto inverse_shift=identity;inverse_shift[12]=-0.375f;inverse_shift[13]=0.25f;
    auto rotated=part;
    auto& rp=rotated.boxes.front();
    for(unsigned i:{0u,1u}){
        for(unsigned j=0;j<3;++j)rp.model[i*4+j]*=-1;
        for(unsigned j=0;j<3;++j)rp.normal[i*3+j]*=-1;
    }
    auto inverse_rotation=identity;inverse_rotation[0]=-1;inverse_rotation[5]=-1;
    auto capture=[&](const r::Batches& b,const r::Matrix& m,bool material,bool texture){
        auto result=renderer.render(b,m,width,height,100,true,material,false,texture);
        check(result&&result->texture==texture,"material motion render");
        std::vector<unsigned char> data(width*height*4);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
        check(glGetError()==GL_NO_ERROR,"material motion pixels");
        return data;
    };
    const auto plain=capture(part,identity,false,false);
    for(const auto& effect:std::array<std::pair<bool,bool>,3>{{{true,false},{false,true},{true,true}}}){
        const auto initial=capture(part,identity,effect.first,effect.second);
        const auto translated=capture(shifted,inverse_shift,effect.first,effect.second);
        const auto turned=capture(rotated,inverse_rotation,effect.first,effect.second);
        unsigned detailed_pixels=0;
        // Interior of the front face; exclude edges and rasterization ties.
        for(int y=44;y<84;++y)for(int x=36;x<92;++x){
            auto i=static_cast<std::size_t>((y*width+x)*4);
            for(unsigned channel=0;channel<3;++channel){
                const auto k=i+channel;
                if(std::abs(int(initial[k])-int(plain[k]))>1)++detailed_pixels;
                check(std::abs(int(initial[k])-int(translated[k]))<=1,"material stays attached during translation");
                check(std::abs(int(initial[k])-int(turned[k]))<=1,"material stays attached during rotation");
            }
        }
        check(detailed_pixels>100,"visible material, not disabled");
    }
    // All specialized materials must render distinctly on the same
    // geometry without increasing draw count or changing untextured pixels.
    std::vector<std::vector<unsigned char>> layers;
    for(unsigned layer=1;layer<r::material_layers;++layer){
        auto model=part;
        model.boxes.front().material=static_cast<float>(layer);
        check(capture(model,identity,false,false)==plain,"UV material ignored by lightweight shader");
        const auto textured=capture(model,identity,false,true);
        check(textured!=plain&&std::find(layers.begin(),layers.end(),textured)==layers.end(),"distinct UV material pixels");
        auto moved=model;moved.boxes.front().model=shifted.boxes.front().model;
        const auto translated=capture(moved,inverse_shift,false,true);
        for(int y=44;y<84;++y)for(int x=36;x<92;++x)for(unsigned channel=0;channel<3;++channel){
            const auto k=static_cast<std::size_t>((y*width+x)*4+channel);
            check(std::abs(int(textured[k])-int(translated[k]))<=1,"UV stays attached during motion");
        }
        layers.push_back(textured);
    }
    // Same physical face region, different part sizes: phase and texel
    // density remain equal. Use the same camera and material.
    auto small=part;
    small.boxes.front().material=static_cast<float>(r::Material::wood);
    auto bigger_scene=part_scene;
    bigger_scene.instances.front().shape.half={0.75,0.60,0.25};
    auto bigger=r::batches(bigger_scene);
    bigger.boxes.front().material=static_cast<float>(r::Material::wood);
    const auto small_pixels=capture(small,identity,false,true);
    const auto big_pixels=capture(bigger,identity,false,true);
    for(int y=44;y<84;++y)for(int x=36;x<92;++x)for(unsigned channel=0;channel<3;++channel){
        const auto k=static_cast<std::size_t>((y*width+x)*4+channel);
        check(std::abs(int(small_pixels[k])-int(big_pixels[k]))<=2,"physical UV density independent of box dimensions");
    }
    // Both primitive types exercise the detailed UV shader in one batch.
    auto uv_scene=simple;uv_scene.cylinders.front().material=static_cast<float>(r::Material::rubber);
    uv_scene.boxes.front().material=static_cast<float>(r::Material::wood);
    auto uv_stats=renderer.render(uv_scene,*matrix,width,height,100,true,false,false,true);
    check(uv_stats&&uv_stats->texture&&uv_stats->draws==2&&uv_stats->post_draws==0,"UV path keeps existing batches");
    // Many small detailed cylinders use one 12-sided instanced draw.
    // Large and legacy cylinders retain the 24-sided primitive.
    r::Batches lod;
    for(int k=0;k<8;++k){
        r::Instance i{{},0,{{-0.7+0.2*k,0,0},{0.025,0.025,0.025}},{0.8,0.6,0.2}};
        lod.cylinders.push_back(r::pack(i,r::Material::metal));
    }
    auto compact=renderer.render(lod,identity,width,height,100,true,false,false,true);
    check(compact&&compact->draws==1&&compact->instances==8&&compact->triangles==8*48&&compact->source_components==8&&compact->cylinder_lod_components==8,"small cylinders halve triangles");
    auto compact_again=renderer.render(lod,identity,width,height,100,true,false,false,true);
    check(compact_again&&compact_again->uploaded_bytes==0&&compact_again->reused_batches==1,"LOD resident batch reuse");
    auto mixed=lod;mixed.cylinders.push_back(simple.cylinders.front());
    auto mixed_stats=renderer.render(mixed,identity,width,height,100,true,false,false,true);
    check(mixed_stats&&mixed_stats->draws==2&&mixed_stats->instances==9&&mixed_stats->triangles==8*48+96,"mixed LOD and legacy");
    auto full=lod;for(auto& i:full.cylinders)i.material=0;
    auto full_stats=renderer.render(full,identity,width,height);
    check(full_stats&&full_stats->draws==1&&full_stats->triangles==8*96,"legacy cylinder triangles unchanged");
    // Real GPU sparse writes, nonzero offset, validation and prefix reuse.
    r::Batches sparse_boxes;
    for(int k=0;k<16;++k){
        r::Instance i{{},0,{{-0.75+0.5*(k%4),-0.75+0.5*(k/4),0},{0.14,0.14,0.1}},{0.7,0.3,0.1}};
        sparse_boxes.boxes.push_back(r::pack(i,r::Material::painted));
    }
    const auto old_pixels=capture(sparse_boxes,identity,false,false);
    auto edited=sparse_boxes;edited.boxes[7].color={0.1f,0.8f,0.2f};
    const auto sparse_stats=renderer.render(edited,identity,width,height);
    check(sparse_stats&&sparse_stats->uploaded_bytes==sizeof(r::PackedInstance)&&sparse_stats->reused_bytes==15*sizeof(r::PackedInstance),"sparse GPU upload bytes");
    std::vector<unsigned char> edited_pixels(old_pixels.size());
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,edited_pixels.data());
    check(edited_pixels!=old_pixels&&glGetError()==GL_NO_ERROR,"nonzero GPU offset changes pixels");
    auto invalid_sparse=edited;invalid_sparse.boxes[3].color[0]=0.9f;
    invalid_sparse.boxes[12].material=std::numeric_limits<float>::quiet_NaN();
    check(!renderer.render(invalid_sparse,identity,width,height),"reject all writes before partial upload");
    check(capture(edited,identity,false,false)==edited_pixels,"invalid sparse update preserves resident pixels");
    auto prefix=edited;prefix.boxes.resize(8);
    auto prefix_stats=renderer.render(prefix,identity,width,height);
    check(prefix_stats&&prefix_stats->uploaded_bytes==0&&prefix_stats->instances==8,"shrink prefix reuse");
    auto appended=renderer.render(edited,identity,width,height);
    check(appended&&appended->uploaded_bytes==8*sizeof(r::PackedInstance)&&appended->reused_bytes==8*sizeof(r::PackedInstance),"reappend only tail");
    check(capture(edited,identity,false,false)==edited_pixels,"reappend exact pixels");
    check(capture(sparse_boxes,identity,false,false)==old_pixels,"restore original sparse pixels");
    auto grown=edited;grown.boxes.resize(512,edited.boxes.front());
    const auto grow_stats=renderer.render(grown,identity,width,height);
    check(grow_stats&&grow_stats->uploaded_bytes==grown.boxes.size()*sizeof(r::PackedInstance)&&grow_stats->reused_bytes==0,"allocation growth full upload");
    // Detailed frustum filtering reduces actual submitted instances while
    // preserving the visible image, including a partially clipped box.
    r::Batches visible_fixture;
    r::Instance clip{{},0,{{0,0,0},{0.22,0.22,0.22}},{0.6,0.4,0.2}};
    visible_fixture.boxes.push_back(r::pack(clip,r::Material::painted));
    clip.shape.center={0.95,0.45,0};
    visible_fixture.boxes.push_back(r::pack(clip,r::Material::painted));
    clip.shape.center={-0.45,0,0};
    visible_fixture.cylinders.push_back(r::pack(clip,r::Material::metal));
    const auto visible_pixels=capture(visible_fixture,identity,false,true);
    auto crowded=visible_fixture;
    for(int k=0;k<40;++k){
        clip.shape.center={3.0+k,0,0};
        crowded.boxes.push_back(r::pack(clip,r::Material::painted));
        crowded.cylinders.push_back(r::pack(clip,r::Material::metal));
    }
    auto culled=renderer.render(crowded,identity,width,height,100,true,false,false,true);
    check(culled&&culled->instances==3&&culled->draws==2&&culled->triangles==2*12+96&&culled->source_components==83&&culled->culled_components==80&&culled->box_lod_saved==0,"offscreen components not submitted");
    std::vector<unsigned char> culled_pixels(visible_pixels.size());
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,culled_pixels.data());
    check(culled_pixels==visible_pixels&&glGetError()==GL_NO_ERROR,"frustum pixel parity");
    auto culled_again=renderer.render(crowded,identity,width,height,100,true,false,false,true);
    check(culled_again&&culled_again->uploaded_bytes==0,"visible resident cache retained");
    auto malformed_outside=crowded;malformed_outside.boxes.back().normal[0]=std::numeric_limits<float>::quiet_NaN();
    check(!renderer.render(malformed_outside,identity,width,height),"offscreen invalid data still rejected");
    auto legacy_outside=crowded;for(auto& x:legacy_outside.boxes)x.material=0;
    for(auto& x:legacy_outside.cylinders)x.material=0;
    auto legacy_stats=renderer.render(legacy_outside,identity,width,height);
    check(legacy_stats&&legacy_stats->instances==83,"legacy submission unchanged");
    // Closed structural models use one proxy per part at small screen
    // size; source geometry, legacy path and near detail stay unchanged.
    r::Scene solid_lod;
    for(const auto id:{"block","reinforced_block","armor"}){
        r::Instance i{{r::Kind::part,static_cast<unsigned>(solid_lod.instances.size()+1),0},1,
            {{double(solid_lod.instances.size())-1,0,0},{0.5,0.5,0.5}},{0.6,0.4,0.2},id};
        solid_lod.instances.push_back(i);
    }
    const auto solid_batches=r::batches(solid_lod,0,true);
    const r::Matrix zoomed_out{0.03f,0,0,0,0,0.03f,0,0,0,0,0.03f,0,0,0,0,1};
    auto close_solids=renderer.render(solid_batches,identity,width,height,100,true,false,false,true);
    check(close_solids&&close_solids->instances==21&&close_solids->triangles==252,"solid close full geometry");
    auto far_solids=renderer.render(solid_batches,zoomed_out,width,height,100,true,false,false,true);
    check(far_solids&&far_solids->instances==3&&far_solids->triangles==36&&far_solids->draws==1&&far_solids->source_components==21&&far_solids->box_lod_saved==18&&far_solids->culled_components==0,"solid far LOD");
    auto far_repeat=renderer.render(solid_batches,zoomed_out,width,height,100,true,false,false,true);
    check(far_repeat&&far_repeat->uploaded_bytes==0,"solid proxy resident reuse");
    auto returned=renderer.render(solid_batches,identity,width,height,100,true,false,false,true);
    check(returned&&returned->instances==21&&solid_batches.boxes.size()==21,"solid zoom restores detailed instances");
    // A physically coherent rotated grid and separated blocks. Rotate
    // centers with the common basis, rather than intersecting neighboring
    // cubes by rotating each one independently in place.
    bool compound_accepted=true;
    unsigned compound_cases=0,compound_failed=0;
    for(double angle:{0.0,0.3})for(double spacing:{1.0,1.25}){
        r::Scene compound_scene;
        const auto q=rotation_delta({0,1,0},angle);
        for(unsigned k=0;k<8;++k){
            const auto center=rotate(q,{spacing*(double(k%4)-1.5),spacing*(double(k/4)-0.5),0});
            r::Instance i{{r::Kind::part,k+1,0},1,{center,{0.5,0.5,0.5}},
                {0.25+0.04*k,0.55,0.7},"block",r::axes(q)};
            i.visual_health=0.7;compound_scene.instances.push_back(i);
        }
        auto compound=r::batches(compound_scene,0,true),reference=compound;reference.box_lod.clear();
        const r::Matrix block_view{0.36f,0,0,0,0,0.36f,0,0,0,0,0.36f,0,0,0,0,1};
        // Add an ordinary textured cylinder after the compound draw in
        // the same frame; its material path must not inherit baked state.
        r::Instance ordinary{{},0,{{0,-2.0,0},{0.18,0.18,0.18}},{0.3,0.65,0.2}};
        compound.cylinders.push_back(r::pack(ordinary,r::Material::rubber));
        reference.cylinders=compound.cylinders;
        for(unsigned mask=0;mask<4;++mask){
            const bool detail=bool(mask&1),texture=bool(mask&2);
            renderer.set_experimental_compound(false);
            const auto original_pixels=capture(reference,block_view,detail,texture);
            // Strict regression: the shipped path must remain pixel-identical
            // with or without candidate metadata, even after an experiment.
            const auto baseline=renderer.render(compound,block_view,width,height,100,true,detail,false,texture);
            check(baseline&&baseline->instances==57&&baseline->merged_components_saved==0&&baseline->box_lod_saved==0,"default compound fallback budget");
            std::vector<unsigned char> baseline_pixels(original_pixels.size());
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,baseline_pixels.data());
            check(glGetError()==GL_NO_ERROR&&baseline_pixels==original_pixels,"default compound fallback exact parity");
            renderer.set_experimental_compound(true);
            auto optimized=renderer.render(compound,block_view,width,height,100,true,detail,false,texture);
            check(optimized&&optimized->instances==9&&optimized->triangles==8*72+96&&optimized->merged_components_saved==48&&optimized->box_lod_saved==0,"compound draw budget");
            std::vector<unsigned char> result(original_pixels.size());
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,result.data());
            unsigned changed=0;std::uint64_t error=0;
            for(std::size_t k=0;k<result.size();++k){
                const auto diff=std::abs(int(result[k])-int(original_pixels[k]));
                changed+=diff>3;error+=diff;
            }
            check(glGetError()==GL_NO_ERROR,"compound candidate GL validity");
            const bool pass=changed<result.size()/30&&error<result.size()*2;
            ++compound_cases;compound_failed+=!pass;compound_accepted&=pass;
            std::cout<<"compound angle="<<angle<<" spacing="<<spacing<<" shader_mask="<<mask<<" changed_channels="<<changed
                     <<" total_error="<<error<<" channels="<<result.size()<<" parity="<<(pass?"PASS":"REJECTED")<<'\n';
            auto again=renderer.render(compound,block_view,width,height,100,true,detail,false,texture);
            check(again&&again->uploaded_bytes==0,"compound resident reuse");
            renderer.set_experimental_compound(false);
            check(capture(compound,block_view,detail,texture)==original_pixels,"restore exact fallback after candidate");
        }
    }
    std::cout<<"COMPOUND_ACCEPTANCE "<<(compound_accepted?"PASS":"REJECTED")
             <<" cases="<<compound_cases<<" failed="<<compound_failed
             <<" production=disabled"<<'\n';
    // The production CTest proves exact safe fallback. The explicitly
    // requested acceptance gate remains strict and returns nonzero for
    // the rejected experiment; a green baseline never promotes it.
    if(require_compound_parity)check(compound_accepted,"compound visual parity");
    {
        // Real GLES comparison between the monolithic reference and the
        // production chunked terrain; only invisible triangles may vanish.
        Ground landscape;
        std::vector<double> heights(33*33);
        std::vector<Surface> materials(32*32);
        for(std::size_t iz=0;iz<33;++iz)for(std::size_t ix=0;ix<33;++ix)
            heights[iz*33+ix]=2*std::sin(double(ix)*0.25)*std::cos(double(iz)*0.3);
        for(std::size_t k=0;k<materials.size();++k)materials[k]=static_cast<Surface>(k%6);
        auto field=Heightfield::create(33,33,-64,-64,4,heights,materials);
        check(bool(field),"large terrain fixture");
        landscape.field=std::make_shared<Heightfield>(*field);
        auto monolithic=r::terrain_mesh(landscape);check(bool(monolithic),"reference terrain");
        r::OrbitCamera terrain_camera;terrain_camera.target={-44,0,-44};terrain_camera.distance=9;terrain_camera.pitch=0.65;
        const auto terrain_view=terrain_camera.matrix(1);check(bool(terrain_view),"terrain camera");
        r::Batches empty_scene;
        for(bool detail:{false,true}){
            check(renderer.set_terrain(*monolithic),"reference upload");
            auto reference_stats=renderer.render(empty_scene,*terrain_view,width,height,100,true,detail,false,detail);
            check(reference_stats&&reference_stats->terrain_triangles==2048,"reference triangle budget");
            std::vector<unsigned char> expected_pixels(static_cast<std::size_t>(width*height*4));
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,expected_pixels.data());
            check(glGetError()==GL_NO_ERROR,"reference terrain pixels");
            check(renderer.set_terrain(landscape),"chunked terrain upload");
            auto chunk_stats=renderer.render(empty_scene,*terrain_view,width,height,100,true,detail,false,detail);
            check(chunk_stats&&chunk_stats->terrain_chunks==4&&chunk_stats->terrain_culled_chunks>0&&chunk_stats->terrain_triangles>0&&
                  chunk_stats->terrain_triangles+chunk_stats->terrain_culled_triangles==2048,"chunk culling triangle budget");
            std::vector<unsigned char> actual_pixels(expected_pixels.size());
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,actual_pixels.data());
            check(glGetError()==GL_NO_ERROR&&actual_pixels==expected_pixels,"chunk pixel parity");
            auto again=renderer.render(empty_scene,*terrain_view,width,height,100,true,detail,false,detail);
            check(again&&again->uploaded_bytes==0,"chunk resident reuse");
            check(!renderer.set_terrain(landscape,0),"invalid ground replacement");
            auto retained=renderer.render(empty_scene,*terrain_view,width,height,100,true,detail,false,detail);
            check(retained&&retained->terrain_chunks==4,"failed replacement retains chunks");
        }
        check(renderer.set_terrain(Ground{}),"replace chunks with flat ground");
        auto flat_stats=renderer.render(empty_scene,*terrain_view,width,height);
        check(flat_stats&&flat_stats->terrain_chunks==1&&flat_stats->terrain_triangles==2,"flat replacement releases chunks");
        check(renderer.set_terrain(landscape),"recreate terrain chunks");
    }
    {
        // Equal geometry and tint: only the terrain texture layer may differ.
        r::OrbitCamera camera;camera.target={0,0,0};camera.pitch=0.9;camera.distance=8;
        auto view=camera.matrix(1);check(bool(view),"terrain material camera");
        r::Batches empty;
        std::vector<unsigned char> plain_pixels,previous;
        for(unsigned surface=0;surface<6;++surface){
            Ground flat;flat.base=static_cast<Surface>(surface);
            auto mesh=r::terrain_mesh(flat,10);check(bool(mesh),"terrain material mesh");
            for(auto& vertex:mesh->vertices)vertex.color={0.65,0.65,0.65};
            check(renderer.set_terrain(*mesh),"terrain material upload");
            auto plain=renderer.render(empty,*view,width,height);
            check(plain&&plain->terrain_triangles==2,"terrain lightweight material path");
            std::vector<unsigned char> pixels(width*height*4);
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            if(surface==0)plain_pixels=pixels;
            else check(plain_pixels==pixels,"terrain chart ignored without textures");
            auto textured=renderer.render(empty,*view,width,height,100,true,false,false,true);
            check(textured&&textured->texture&&textured->draws==plain->draws,"terrain texture without extra draw");
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            check(glGetError()==GL_NO_ERROR&&pixels!=plain_pixels&&(surface==0||pixels!=previous),"surface-specific terrain texture pixels");
            previous=std::move(pixels);
        }
    }
    {
        // With identical vertex tint and zero contrast, distinct terrain
        // texture charts converge to the same image. No extra pass.
        r::OrbitCamera camera;camera.target={0,0,0};camera.pitch=0.9;camera.distance=8;
        auto view=camera.matrix(1);check(bool(view),"blend camera");
        r::Batches empty;
        std::vector<unsigned char> expected;
        for(auto surface:{Surface::grass,Surface::sand}){
            Ground flat;flat.base=surface;
            auto mesh=r::terrain_mesh(flat,10);check(bool(mesh),"blend fixture");
            for(auto& v:mesh->vertices){v.color={0.55,0.55,0.55};v.texture_strength=0;}
            check(renderer.set_terrain(*mesh),"blend mesh upload");
            auto stats=renderer.render(empty,*view,width,height,100,true,false,false,true);
            check(stats&&stats->texture&&stats->terrain_triangles==2,"transition texture path");
            std::vector<unsigned char> pixels(width*height*4);
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            if(expected.empty())expected=pixels;
            else check(glGetError()==GL_NO_ERROR&&pixels==expected,"zero contrast chart parity");
            mesh->vertices.front().texture_strength=1.5f;
            check(!renderer.set_terrain(*mesh),"invalid texture strength rejected");
        }
    }
    {
        Ground flat_field;auto field=Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33),std::vector<Surface>(32*32,Surface::sand));
        check(bool(field),"LOD flat fixture");flat_field.field=std::make_shared<Heightfield>(*field);
        auto full=r::terrain_mesh(flat_field);check(bool(full),"LOD reference");
        r::OrbitCamera camera;camera.target={0,0,0};camera.pitch=0.7;camera.distance=60;
        auto distant=camera.matrix(1);check(bool(distant),"LOD distant matrix");
        r::Batches empty;
        check(renderer.set_terrain(*full),"LOD reference upload");
        auto reference=renderer.render(empty,*distant,width,height);
        check(reference&&reference->terrain_triangles==2048,"LOD full triangle count");
        std::vector<unsigned char> expected(static_cast<std::size_t>(width*height*4)),actual(expected.size());
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,expected.data());
        check(renderer.set_terrain(flat_field),"LOD chunk upload");
        auto coarse=renderer.render(empty,*distant,width,height);
        check(coarse&&coarse->terrain_lod_chunks>0&&coarse->terrain_lod_saved>0&&
            coarse->terrain_triangles+coarse->terrain_lod_saved+coarse->terrain_culled_triangles==2048,"LOD saves triangles");
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,actual.data());
        std::size_t changed=0;
        for(std::size_t i=0;i<actual.size();i+=4)
            if(std::abs(int(actual[i])-int(expected[i]))>2||std::abs(int(actual[i+1])-int(expected[i+1]))>2||std::abs(int(actual[i+2])-int(expected[i+2]))>2)++changed;
        check(glGetError()==GL_NO_ERROR&&changed<=4,"planar LOD pixel parity");
        auto again=renderer.render(empty,*distant,width,height);
        check(again&&again->uploaded_bytes==0,"LOD resident reuse");
        camera.distance=5;auto close=camera.matrix(1);check(bool(close),"LOD close matrix");
        auto near=renderer.render(empty,*close,width,height);
        check(near&&near->terrain_lod_chunks==0&&near->terrain_lod_saved==0&&near->terrain_triangles>0,"close camera restores detail");
        auto back=renderer.render(empty,*distant,width,height);
        check(back&&back->terrain_lod_saved==coarse->terrain_lod_saved&&back->uploaded_bytes==0,"deterministic LOD return");
        check(renderer.set_terrain(Ground{}),"release coarse and fine meshes on replacement");
    }
    {
        Ground wet;auto field=Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33,-2));
        check(bool(field),"water render fixture");wet.field=std::make_shared<Heightfield>(*field);
        r::OrbitCamera camera;camera.target={0,0,0};camera.pitch=1.35;camera.distance=8;
        auto view=camera.matrix(1);check(bool(view),"water view");
        r::Batches empty;
        check(renderer.set_terrain(wet),"dry reference upload");
        auto dry=renderer.render(empty,*view,width,height);check(bool(dry),"dry reference render");
        wet.water={{-4,-4,4,4,0}};
        check(renderer.set_terrain(wet),"water surface upload");
        auto flooded=renderer.render(empty,*view,width,height);
        check(flooded&&flooded->terrain_triangles>dry->terrain_triangles&&flooded->terrain_lod_chunks==0,"water geometry submitted");
        std::array<unsigned char,4> center{};
        glReadPixels(width/2,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,center.data());
        check(glGetError()==GL_NO_ERROR&&center[2]>center[0]+30&&center[1]>center[0]+30,"visible water color");
        check(renderer.set_terrain(Ground{}),"remove water geometry");
    }
    {
        Ground g;auto field=Heightfield::create(33,33,-16,-16,1,std::vector<double>(33*33),std::vector<Surface>(32*32,Surface::grass));
        check(bool(field),"plant GLES field");g.field=std::make_shared<Heightfield>(*field);
        auto set=PlantSet::create({{PlantKind::tree,32768,32768,0},{PlantKind::grass,33000,33000,0}});
        check(bool(set),"plant GLES set");g.vegetation=std::make_shared<const PlantSet>(*set);
        check(renderer.set_terrain(g),"plant GPU upload");
        r::OrbitCamera camera;camera.target={0,2,0};camera.pitch=0.4;camera.distance=12;
        auto view=camera.matrix(1);check(bool(view),"plant view");
        r::Batches empty;
        auto shown=renderer.render(empty,*view,width,height);
        check(shown&&shown->vegetation_chunks==1&&shown->vegetation_triangles==46&&
            shown->vegetation_draws==3&&shown->vegetation_instances==2&&shown->vegetation_shared_vertices==270&&
            shown->vegetation_batch_rebuilds==1&&shown->vegetation_packed_records==2,"near vegetation submitted using shared meshes");
        auto reused=renderer.render(empty,*view,width,height);
        check(reused&&reused->uploaded_bytes==0&&reused->vegetation_batch_rebuilds==0&&reused->vegetation_packed_records==0,"vegetation CPU and GPU resident reuse");
        camera.distance=12.01;auto nearby=camera.matrix(1);check(bool(nearby),"slight camera move");
        auto camera_reused=renderer.render(empty,*nearby,width,height);
        check(camera_reused&&camera_reused->vegetation_instances==shown->vegetation_instances&&camera_reused->vegetation_batch_rebuilds==0,"same selection after camera move");
        renderer.set_vegetation_enabled(false);
        auto hidden=renderer.render(empty,*view,width,height);
        check(hidden&&hidden->vegetation_triangles==0&&hidden->terrain_triangles==shown->terrain_triangles,"vegetation off retains terrain");
        renderer.set_vegetation_enabled(true);
        auto restored=renderer.render(empty,*view,width,height);
        check(restored&&restored->vegetation_batch_rebuilds==0&&restored->vegetation_triangles==shown->vegetation_triangles,"vegetation re-enable retains CPU batch");
        camera.distance=160;auto distant=camera.matrix(1);check(bool(distant),"far plant view");
        auto far=renderer.render(empty,*distant,width,height);
        check(far&&far->vegetation_triangles==24&&far->vegetation_lod_saved==22&&far->vegetation_draws==2&&far->vegetation_instances==1&&far->vegetation_batch_rebuilds==1&&far->vegetation_packed_records==1,"far vegetation LOD");
        renderer.set_vegetation_quality(2);
        auto full=renderer.render(empty,*distant,width,height);
        check(full&&full->vegetation_triangles==46&&full->vegetation_lod_saved==0,"full vegetation retains distant grass");
        renderer.set_vegetation_quality(99);
        auto automatic=renderer.render(empty,*distant,width,height);
        check(automatic&&automatic->vegetation_triangles==24,"invalid vegetation quality falls back to auto");
        std::vector<Plant> many;
        for(unsigned z=0;z<12;++z)for(unsigned x=0;x<12;++x)
            many.push_back({PlantKind::tree,10000+x*3500,10000+z*3500,(x+z)%16});
        auto forest=PlantSet::create(many);check(bool(forest),"dense vegetation fixture");
        g.vegetation=std::make_shared<const PlantSet>(*forest);
        check(renderer.set_terrain(g),"shared forest upload");
        camera.distance=60;auto forest_view=camera.matrix(1);check(bool(forest_view),"forest view");
        renderer.set_vegetation_quality(2);
        auto dense=renderer.render(empty,*forest_view,width,height);
        check(dense&&dense->vegetation_instances>100&&dense->vegetation_draws==2&&dense->vegetation_shared_vertices==270&&
            dense->vegetation_triangles==dense->vegetation_instances*36,"forest batches across chunks");
        auto stable=renderer.render(empty,*forest_view,width,height);
        check(stable&&stable->uploaded_bytes==0&&stable->vegetation_batch_rebuilds==0&&stable->vegetation_packed_records==0,"stable forest CPU and GPU instance reuse");
        auto textured=renderer.render(empty,*forest_view,width,height,100,true,false,false,true);
        check(textured&&textured->texture&&textured->vegetation_draws==2,"foliage textured path");
        renderer.set_vegetation_quality(1);
        check(renderer.set_terrain(Ground{}),"release vegetation geometry");
        auto cleared=renderer.render(empty,*view,width,height);
        check(cleared&&cleared->vegetation_chunks==0,"vegetation removed on map switch");
    }
    timer.release();
    renderer.release();
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,context);eglDestroySurface(display,surface);eglTerminate(display);
    std::cout<<"GLES pixel smoke passed: red="<<red<<" green="<<green<<'\n';
}
