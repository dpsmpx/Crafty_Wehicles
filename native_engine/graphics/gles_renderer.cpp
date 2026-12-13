#include "gles_renderer.h"
#include <cstddef>
#include <array>
#include <cstdint>
#include <type_traits>
namespace cv::render {
namespace {
// Dedicated lightweight pipeline: optional world/local coordinates and
// texture/derivative instructions are absent when both material effects are off.
constexpr char base_vs[]=R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 vertexColor;
layout(location=3) in mat4 model;
layout(location=7) in mat3 normalMatrix;
layout(location=10) in vec3 tint;
uniform mat4 viewProjection;
out highp vec3 worldNormal;
out mediump vec3 color;
void main(){
    gl_Position=viewProjection*(model*vec4(position,1.0));
    worldNormal=normalMatrix*normal;
    color=vertexColor*tint;
}
)GLSL";
constexpr char base_fs[]=R"GLSL(#version 300 es
precision mediump float;
in highp vec3 worldNormal;
in mediump vec3 color;
out vec4 fragColor;
void main(){
    vec3 n=normalize(worldNormal);
    float diffuse=max(dot(n,normalize(vec3(0.35,0.85,0.4))),0.0);
    fragColor=vec4(clamp(color*(0.38+0.62*diffuse),0.0,1.0),1.0);
}
)GLSL";
constexpr char vs_source[]=R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 vertexColor;
layout(location=3) in mat4 model;
layout(location=7) in mat3 normalMatrix;
layout(location=10) in vec3 tint;
uniform mat4 viewProjection;
#if CV_DETAIL || CV_TEXTURE
layout(location=13) in vec4 bakedComponent;
uniform bool useBakedComponent;
#endif
out highp vec3 worldNormal;
#if CV_DETAIL
out highp vec3 materialPosition;
#endif
#if CV_TEXTURE
layout(location=11) in float instanceMaterial;
layout(location=12) in vec4 vertexUV; // UV, chart ID and texture contrast
out highp vec2 partUV;
out highp vec3 localPosition;
out mediump vec3 localNormal;
flat out mediump float materialLayer;
out mediump float textureStrength;
#endif
out mediump vec3 color;
void main(){
    vec4 world=model*vec4(position,1.0);
    gl_Position=viewProjection*world;
    // Object-space metres: scale with the part dimensions, never with
    // world translation or rotation. Terrain uses an identity transform.
#if CV_DETAIL || CV_TEXTURE
    vec3 partScale=vec3(length(model[0].xyz),length(model[1].xyz),length(model[2].xyz));
#endif
#if CV_DETAIL
    materialPosition=useBakedComponent?bakedComponent.xyz:position*partScale;
#endif
#if CV_TEXTURE
    localPosition=position;localNormal=normal;materialLayer=instanceMaterial;
    partUV=vertexUV.xy;textureStrength=vertexUV.w;
    if(useBakedComponent){
        materialLayer=bakedComponent.w;
    }else if(vertexUV.z>=6.0&&vertexUV.z<=12.0){
        // Terrain chart IDs 6..12 map to material layers 10..16.
        // Authored world-space UVs retain phase at any terrain LOD.
        materialLayer=vertexUV.z+4.0;
    }else if(instanceMaterial>0.5){
        // Two repeats per metre, centered on the face so differently
        // sized components have the same texel density and phase.
        vec2 repeatUV=vec2(1.0);
        float chart=vertexUV.z;
        if(chart==1.0)repeatUV=4.0*partScale.yz;
        else if(chart==2.0)repeatUV=4.0*partScale.zx;
        else if(chart==3.0||chart==5.0)repeatUV=4.0*partScale.xy;
        if(chart==5.0)repeatUV=4.0*partScale.xz;
        if(chart==4.0){
            // 24-gon perimeter ~6.265257 times radius. Round to integer
            // repeats so the cylindrical wrap seam remains continuous.
            float circumference=6.265257*0.5*(partScale.x+partScale.z);
            float repeats=max(1.0,floor(2.0*circumference+0.5));
            partUV=vec2(vertexUV.x*repeats*0.25,(vertexUV.y-0.5)*4.0*partScale.y+0.5);
        }else partUV=(vertexUV.xy-vec2(0.5))*repeatUV+vec2(0.5);
    }
#endif
    worldNormal=normalMatrix*normal;
    color=vertexColor*tint;
}
)GLSL";
constexpr char fs_source[]=R"GLSL(#version 300 es
precision mediump float;
in highp vec3 worldNormal;
#if CV_DETAIL
in highp vec3 materialPosition;
#endif
#if CV_TEXTURE
uniform highp sampler2DArray materialTexture;
in highp vec2 partUV;
in highp vec3 localPosition;
in mediump vec3 localNormal;
flat in mediump float materialLayer;
in mediump float textureStrength;
#endif
in mediump vec3 color;
out vec4 fragColor;
void main(){
    vec3 n=normalize(worldNormal);
    float diffuse=max(dot(n,normalize(vec3(0.35,0.85,0.4))),0.0);
    vec3 surfaceColor=color;
#if CV_DETAIL
    {
        // Bounded, derivative-filtered procedural finish; no external textures.
        highp vec3 phase=materialPosition*18.0;
        highp float footprint=max(max(fwidth(phase.x),fwidth(phase.y)),fwidth(phase.z));
        float visibility=1.0-smoothstep(0.35,1.7,footprint);
        // A fully filtered-out grain contributes exactly zero.
        if(visibility>0.0){
            float grain=sin(phase.x+0.7*sin(phase.z))*sin(phase.y+phase.z);
            surfaceColor*=1.0+0.07*grain*visibility;
        }
    }
#endif
#if CV_TEXTURE
    {
        // Evaluate gradients before selecting a material path. Detailed
        // primitives sample a single authored UV projection. Layer zero
        // keeps the exact historical triplanar texture for old scenes.
        highp vec2 ux=dFdx(partUV),uy=dFdy(partUV);
        highp vec3 uv=localPosition*2.0;
        highp vec3 dx=dFdx(uv),dy=dFdy(uv);
        if(materialLayer>0.5){
            float grain=textureGrad(materialTexture,vec3(partUV,materialLayer),ux,uy).r;
            surfaceColor*=mix(1.0,0.72+0.56*grain,textureStrength);
        }else{
        vec3 weights=abs(normalize(localNormal));
        weights/=max(weights.x+weights.y+weights.z,0.001);
        // Most block faces are axis aligned in part space. A projection with
        // exactly zero weight contributes nothing.
        float grain=0.0;
        if(weights.x>0.0)grain+=weights.x*textureGrad(materialTexture,vec3(uv.yz,materialLayer),dx.yz,dy.yz).r;
        if(weights.y>0.0)grain+=weights.y*textureGrad(materialTexture,vec3(uv.xz,materialLayer),dx.xz,dy.xz).r;
        if(weights.z>0.0)grain+=weights.z*textureGrad(materialTexture,vec3(uv.xy,materialLayer),dx.xy,dy.xy).r;
        surfaceColor*=mix(1.0,0.86+0.28*grain,textureStrength);
        }
    }
#endif
    fragColor=vec4(clamp(surfaceColor*(0.38+0.62*diffuse),0.0,1.0),1.0);
}
)GLSL";
// FXAA adapted from the author's Galdhold composite.frag, f27f6225ee401966716db96ead179b1e58f7187f.
// Fullscreen triangle, GLES uniforms in place of Vulkan push constants.
constexpr char composite_vs[]=R"GLSL(#version 300 es
precision highp float;
out highp vec2 uv;
void main(){
    vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);
}
)GLSL";
constexpr char composite_fs[]=R"GLSL(#version 300 es
precision mediump float;
in highp vec2 uv;
uniform sampler2D scene;
uniform highp vec2 sceneTexel;
uniform bool enableFxaa;
uniform float brightness;
out vec4 fragColor;
float luma(vec3 c){return dot(c,vec3(0.299,0.587,0.114));}
// scene uses CLAMP_TO_EDGE and non-mipmapped nearest/linear filtering.
// Hardware edge clamping gives the same border texels without shader clamps.
vec3 fetch(highp vec2 p){return texture(scene,p).rgb;}
const float FXAA_EDGE_MIN = 1.0 / 24.0;   // ниже — плоское, не трогаем
const float FXAA_EDGE_REL = 1.0 / 8.0;    // доля от яркости соседства
const float FXAA_SPAN_MAX = 6.0;          // длина размытия вдоль края, текселей
const float FXAA_REDUCE   = 1.0 / 32.0;

vec3 fxaa(highp vec2 uv) {
    highp vec2 t = sceneTexel;
    vec3 rgbM  = fetch(uv);
    // Constant texel offsets use the same linear filter and edge clamp.
    vec3 rgbNW = textureOffset(scene,uv,ivec2(-1,-1)).rgb;
    vec3 rgbNE = textureOffset(scene,uv,ivec2( 1,-1)).rgb;
    vec3 rgbSW = textureOffset(scene,uv,ivec2(-1, 1)).rgb;
    vec3 rgbSE = textureOffset(scene,uv,ivec2( 1, 1)).rgb;
    float lM  = luma(rgbM);
    float lNW = luma(rgbNW), lNE = luma(rgbNE);
    float lSW = luma(rgbSW), lSE = luma(rgbSE);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    // Ровное место — как есть: так FXAA не мылит поверхности блоков.
    if (lMax - lMin < max(FXAA_EDGE_MIN, lMax * FXAA_EDGE_REL)) return rgbM;

    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
    float reduce = max((lNW + lNE + lSW + lSE) * 0.25 * FXAA_REDUCE, 1.0 / 128.0);
    float rcpMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);
    dir = clamp(dir * rcpMin, vec2(-FXAA_SPAN_MAX), vec2(FXAA_SPAN_MAX)) * t;

    vec3 a = 0.5 * (fetch(uv + dir * (1.0 / 3.0 - 0.5)) + fetch(uv + dir * (2.0 / 3.0 - 0.5)));
    vec3 b = a * 0.5 + 0.25 * (fetch(uv - dir * 0.5) + fetch(uv + dir * 0.5));
    float lB = luma(b);
    return (lB < lMin || lB > lMax) ? a : b;
}


void main(){
    vec3 c=enableFxaa?fxaa(uv):fetch(uv);
    // Galdhold graphics brightness: preserve black and white endpoints.
    if(brightness!=1.0)c=clamp(c+2.0*(brightness-1.0)*c*(1.0-c),0.0,1.0);
    fragColor=vec4(c,1.0);
}
)GLSL";
struct GpuVertex {float position[3],normal[3],color[3],uv[4];};
static_assert(std::is_standard_layout_v<PackedInstance>);
std::string info(GLuint object,bool shader){
    GLint length=0;
    if(shader)glGetShaderiv(object,GL_INFO_LOG_LENGTH,&length);
    else glGetProgramiv(object,GL_INFO_LOG_LENGTH,&length);
    if(length<=1)return {};
    std::string result(static_cast<std::size_t>(length),'\0');
    GLsizei written=0;
    if(shader)glGetShaderInfoLog(object,length,&written,result.data());
    else glGetProgramInfoLog(object,length,&written,result.data());
    result.resize(static_cast<std::size_t>(written));return result;
}
GLuint compile(GLenum type,const char* source,std::string& error){
    auto s=glCreateShader(type);
    if(!s){error="glCreateShader failed";return 0;}
    glShaderSource(s,1,&source,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){error=info(s,true);glDeleteShader(s);return 0;}
    return s;
}
bool gl_ok(std::string& error,const char* where){
    const auto code=glGetError();
    if(code==GL_NO_ERROR)return true;
    error=std::string(where)+": GL error "+std::to_string(code);return false;
}
void attrib(GLuint id,GLint size,GLsizei stride,std::size_t offset,GLuint divisor=0){
    glEnableVertexAttribArray(id);
    glVertexAttribPointer(id,size,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(offset));
    glVertexAttribDivisor(id,divisor);
}
}
// Scoped to a single upload transaction: reuse conversion buffers across
// chunks, then free them instead of retaining large CPU mesh copies.
struct GlesRenderer::MeshUploadScratch {
    std::vector<GpuVertex> vertices;
    std::vector<std::uint16_t> indices;
};
void GlesRenderer::destroy(GpuMesh& m){
    if(m.vao)glDeleteVertexArrays(1,&m.vao);
    GLuint buffers[]={m.vertices,m.indices,m.instances,m.baked};
    glDeleteBuffers(4,buffers);m={};
}
void GlesRenderer::abandon(){
    for(auto& variant:variants_)variant={};
    base_program_=composite_=composite_vao_=material_texture_=0;base_vp_=-1;
    scene_sampler_=scene_texel_=fxaa_uniform_=brightness_uniform_=-1;
    composite_failed_=texture_failed_=false;boxes_={};cylinders_={};cylinders_low_={};terrain_={};standard_blocks_={};
    terrain_chunks_.clear(); // old context owns the abandoned GL handles
    plant_meshes_={};plant_batches_={};plant_shared_vertices_=0;
    plant_selection_={};next_plant_selection_={};
    experimental_compound_=false;
    full_cylinders_={};small_cylinders_={};
    visible_boxes_={};visible_cylinders_={};lod_boxes_={};merged_blocks_={};visible_blocks_={};
    target_=color_=depth_=0;target_width_=target_height_=failed_width_=failed_height_=0;
    msaa_target_=msaa_color_=msaa_depth_=0;msaa_width_=msaa_height_=msaa_samples_=failed_msaa_width_=failed_msaa_height_=failed_msaa_samples_=0;
}
void GlesRenderer::release_msaa(){
    if(msaa_target_)glDeleteFramebuffers(1,&msaa_target_);
    if(msaa_color_)glDeleteRenderbuffers(1,&msaa_color_);
    if(msaa_depth_)glDeleteRenderbuffers(1,&msaa_depth_);
    msaa_target_=msaa_color_=msaa_depth_=0;msaa_width_=msaa_height_=msaa_samples_=0;
}
void GlesRenderer::release_target(){
    release_msaa();
    if(target_)glDeleteFramebuffers(1,&target_);
    if(color_)glDeleteTextures(1,&color_);
    if(depth_)glDeleteRenderbuffers(1,&depth_);
    target_=color_=depth_=0;target_width_=target_height_=0;
}
bool GlesRenderer::ensure_target(int width,int height){
    if(target_&&width==target_width_&&height==target_height_)return true;
    if(width==failed_width_&&height==failed_height_)return false;
    release_target();failed_width_=failed_height_=0;
    GLint limit=0,texture_limit=0;glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&limit);glGetIntegerv(GL_MAX_TEXTURE_SIZE,&texture_limit);
    limit=std::min(limit,texture_limit);
    if(width>limit||height>limit){failed_width_=width;failed_height_=height;return false;}
    glGenFramebuffers(1,&target_);glBindFramebuffer(GL_FRAMEBUFFER,target_);
    glGenTextures(1,&color_);glBindTexture(GL_TEXTURE_2D,color_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color_,0);
    glBindTexture(GL_TEXTURE_2D,0);
    // Resolve and presentation only need color. Allocate depth separately
    // when this framebuffer actually becomes the scene draw target.
    const bool complete=target_&&color_&&glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    const bool clean=gl_ok(error_,"scaled target");
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindRenderbuffer(GL_RENDERBUFFER,0);
    if(!complete||!clean){
        release_target();failed_width_=width;failed_height_=height;
        // Optional target failure must not poison the direct rendering path.
        for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        return false;
    }
    target_width_=width;target_height_=height;return true;
}
bool GlesRenderer::ensure_target_depth(){
    if(depth_)return true;
    if(!target_)return false;
    glBindFramebuffer(GL_FRAMEBUFFER,target_);
    glGenRenderbuffers(1,&depth_);glBindRenderbuffer(GL_RENDERBUFFER,depth_);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,target_width_,target_height_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth_);
    const bool complete=depth_&&glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    const bool clean=gl_ok(error_,"single-sample depth");
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindRenderbuffer(GL_RENDERBUFFER,0);
    if(!complete||!clean){
        release_target(); // keep the original direct-render fallback semantics
        for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        return false;
    }
    return true;
}
void GlesRenderer::release_target_depth(){
    if(!depth_)return;
    glBindFramebuffer(GL_FRAMEBUFFER,target_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,0);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glDeleteRenderbuffers(1,&depth_);depth_=0;
}
bool GlesRenderer::ensure_msaa(int width,int height,int samples){
    if(msaa_target_&&msaa_width_==width&&msaa_height_==height&&msaa_samples_==samples)return true;
    if(failed_msaa_width_==width&&failed_msaa_height_==height&&failed_msaa_samples_==samples)return false;
    release_msaa();failed_msaa_width_=failed_msaa_height_=failed_msaa_samples_=0;
    GLint max_samples=0;glGetIntegerv(GL_MAX_SAMPLES,&max_samples);
    // Exact sample count only. Drivers may round 2 up to 4; do not silently increase load.
    bool complete=false;
    if(samples<=max_samples){
        glGenFramebuffers(1,&msaa_target_);glBindFramebuffer(GL_FRAMEBUFFER,msaa_target_);
        glGenRenderbuffers(1,&msaa_color_);glBindRenderbuffer(GL_RENDERBUFFER,msaa_color_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_RGBA8,width,height);
        GLint actual_color=0;glGetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual_color);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,msaa_color_);
        glGenRenderbuffers(1,&msaa_depth_);glBindRenderbuffer(GL_RENDERBUFFER,msaa_depth_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_DEPTH_COMPONENT24,width,height);
        GLint actual_depth=0;glGetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual_depth);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,msaa_depth_);
        complete=msaa_target_&&msaa_color_&&msaa_depth_&&actual_color==samples&&actual_depth==samples&&glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    }
    const bool clean=gl_ok(error_,"MSAA target");
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindRenderbuffer(GL_RENDERBUFFER,0);
    if(!complete||!clean){
        release_msaa();failed_msaa_width_=width;failed_msaa_height_=height;failed_msaa_samples_=samples;
        for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        return false;
    }
    msaa_width_=width;msaa_height_=height;msaa_samples_=samples;return true;
}
bool GlesRenderer::ensure_composite(){
    if(composite_)return true;
    if(composite_failed_)return false;
    const auto vs=compile(GL_VERTEX_SHADER,composite_vs,error_);
    const auto fs=vs?compile(GL_FRAGMENT_SHADER,composite_fs,error_):0;
    GLuint program=0,vao=0;GLint linked=0;
    if(vs&&fs){
        program=glCreateProgram();
        if(program){glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);glGetProgramiv(program,GL_LINK_STATUS,&linked);}
    }
    if(vs)glDeleteShader(vs);
    if(fs)glDeleteShader(fs);
    if(linked){
        scene_sampler_=glGetUniformLocation(program,"scene");
        scene_texel_=glGetUniformLocation(program,"sceneTexel");
        fxaa_uniform_=glGetUniformLocation(program,"enableFxaa");
        brightness_uniform_=glGetUniformLocation(program,"brightness");
        glGenVertexArrays(1,&vao);
    }
    const bool clean=gl_ok(error_,"composite setup");
    if(!linked||!vao||scene_sampler_<0||scene_texel_<0||fxaa_uniform_<0||brightness_uniform_<0||!clean){
        if(program)glDeleteProgram(program);
        if(vao)glDeleteVertexArrays(1,&vao);
        composite_failed_=true;for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        return false;
    }
    composite_=program;composite_vao_=vao;return true;
}
bool GlesRenderer::ensure_material_texture(){
    if(material_texture_)return true;
    if(texture_failed_)return false;
    const auto tex=material_pixels_data();
    glGenTextures(1,&material_texture_);glBindTexture(GL_TEXTURE_2D_ARRAY,material_texture_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_R8,material_size,material_size,material_layers,0,GL_RED,GL_UNSIGNED_BYTE,tex.data());
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);glBindTexture(GL_TEXTURE_2D_ARRAY,0);
    const bool clean=gl_ok(error_,"material texture");
    if(!material_texture_||!clean){
        if(material_texture_)glDeleteTextures(1,&material_texture_);
        material_texture_=0;texture_failed_=true;
        for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        return false;
    }
    return true;
}
bool GlesRenderer::present(int rw,int rh,int width,int height,bool linear,bool fxaa,int brightness){
    glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,width,height);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);
    glUseProgram(composite_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,color_);
    const GLint filter=linear||fxaa?GL_LINEAR:GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    glUniform1i(scene_sampler_,0);glUniform2f(scene_texel_,1.0f/rw,1.0f/rh);
    glUniform1i(fxaa_uniform_,fxaa?1:0);glUniform1f(brightness_uniform_,brightness/100.0f);
    glBindVertexArray(composite_vao_);glDrawArrays(GL_TRIANGLES,0,3);
    glBindVertexArray(0);glBindTexture(GL_TEXTURE_2D,0);glUseProgram(0);glDepthMask(GL_TRUE);
    return gl_ok(error_,"composite presentation");
}
void GlesRenderer::release_terrain_chunks(){
    for(auto& chunk:terrain_chunks_){destroy(chunk.mesh);destroy(chunk.coarse);}
    terrain_chunks_.clear();
    for(auto& mesh:plant_meshes_)destroy(mesh);
    for(auto& batch:plant_batches_)batch.clear();
    plant_selection_.clear();next_plant_selection_.clear();
    plant_shared_vertices_=0;
}
void GlesRenderer::release(){
    release_target();destroy(boxes_);destroy(cylinders_);destroy(cylinders_low_);destroy(terrain_);release_terrain_chunks();destroy(standard_blocks_);
    for(auto& variant:variants_)if(variant.program)glDeleteProgram(variant.program);
    if(base_program_)glDeleteProgram(base_program_);
    if(composite_)glDeleteProgram(composite_);
    if(composite_vao_)glDeleteVertexArrays(1,&composite_vao_);
    if(material_texture_)glDeleteTextures(1,&material_texture_);
    abandon();
}
bool GlesRenderer::upload(GpuMesh& target,const Mesh& mesh){
    MeshUploadScratch scratch;return upload(target,mesh,scratch);
}
bool GlesRenderer::upload(GpuMesh& target,const Mesh& mesh,MeshUploadScratch& scratch){
    if(mesh.vertices.empty()||mesh.indices.empty()||mesh.vertices.size()>500000||mesh.indices.size()>1500000||mesh.indices.size()%3){
        error_="invalid mesh size";return false;
    }
    for(auto i:mesh.indices)if(i>=mesh.vertices.size()){error_="mesh index out of bounds";return false;}
    if(!mesh.baked.empty()){
        if(mesh.baked.size()!=mesh.vertices.size()){error_="invalid baked stream size";return false;}
        for(const auto& v:mesh.baked){
            for(float x:v)if(!std::isfinite(x)){error_="invalid baked component";return false;}
            if(v[3]<1||v[3]>=material_layers||std::floor(v[3])!=v[3]){error_="invalid baked material";return false;}
        }
    }
    auto& verts=scratch.vertices;verts.clear();verts.reserve(mesh.vertices.size());
    for(const auto& v:mesh.vertices){
        if(!finite(v.position)||!finite(v.normal)||!finite(v.color)||norm(v.position)>1e6||norm(v.normal)<1e-8||
           !std::isfinite(v.uv[0])||!std::isfinite(v.uv[1])||std::abs(v.uv[0])>1e6||std::abs(v.uv[1])>1e6||
           !std::isfinite(v.texture_strength)||v.texture_strength<0||v.texture_strength>1){
            error_="invalid mesh vertex";return false;
        }
        verts.push_back({{float(v.position.x),float(v.position.y),float(v.position.z)},
                         {float(v.normal.x),float(v.normal.y),float(v.normal.z)},
                         {float(v.color.x),float(v.color.y),float(v.color.z)},{float(v.uv[0]),float(v.uv[1]),static_cast<float>(v.chart),v.texture_strength}});
    }
    GpuMesh m;
    glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);
    glGenBuffers(1,&m.vertices);glBindBuffer(GL_ARRAY_BUFFER,m.vertices);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(verts.size()*sizeof(GpuVertex)),verts.data(),GL_STATIC_DRAW);
    attrib(0,3,sizeof(GpuVertex),offsetof(GpuVertex,position));
    attrib(1,3,sizeof(GpuVertex),offsetof(GpuVertex,normal));
    attrib(2,3,sizeof(GpuVertex),offsetof(GpuVertex,color));
    attrib(12,4,sizeof(GpuVertex),offsetof(GpuVertex,uv));
    if(!mesh.baked.empty()){
        glGenBuffers(1,&m.baked);glBindBuffer(GL_ARRAY_BUFFER,m.baked);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.baked.size()*sizeof(mesh.baked.front())),mesh.baked.data(),GL_STATIC_DRAW);
        attrib(13,4,sizeof(mesh.baked.front()),0);
    }
    glGenBuffers(1,&m.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.indices);
    if(mesh.vertices.size()<=65536){
        // Same indices, narrower representation for small meshes.
        auto& compact=scratch.indices;compact.clear();compact.reserve(mesh.indices.size());
        for(auto index:mesh.indices)compact.push_back(static_cast<std::uint16_t>(index));
        m.index_type=GL_UNSIGNED_SHORT;
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(compact.size()*sizeof(std::uint16_t)),compact.data(),GL_STATIC_DRAW);
    }else{
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.indices.size()*sizeof(std::uint32_t)),mesh.indices.data(),GL_STATIC_DRAW);
    }
    glGenBuffers(1,&m.instances);glBindBuffer(GL_ARRAY_BUFFER,m.instances);
    for(GLuint i=0;i<4;++i)attrib(3+i,4,sizeof(PackedInstance),offsetof(PackedInstance,model)+i*4*sizeof(float),1);
    for(GLuint i=0;i<3;++i)attrib(7+i,3,sizeof(PackedInstance),offsetof(PackedInstance,normal)+i*3*sizeof(float),1);
    attrib(10,3,sizeof(PackedInstance),offsetof(PackedInstance,color),1);
    attrib(11,1,sizeof(PackedInstance),offsetof(PackedInstance,material),1);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    m.count=static_cast<GLsizei>(mesh.indices.size());
    if(!m.vao||!m.vertices||!m.indices||!m.instances||(!mesh.baked.empty()&&!m.baked)||!gl_ok(error_,"mesh upload")){
        destroy(m);return false;
    }
    destroy(target);target=std::move(m);return true;
}
bool GlesRenderer::initialize(){
    if(ready())return true;
    error_.clear();
    if(!glGetString(GL_VERSION)){error_="no current GLES context";return false;}
    GLint major=0,attributes=0;
    glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MAX_VERTEX_ATTRIBS,&attributes);
    if(major<3||attributes<14){error_="GLES 3 with 14 attributes required";return false;}
    // Bit 0 = procedural detail, bit 1 = texture. Compile all three
    // effect permutations at initialization, never on a gameplay frame.
    for(unsigned mask=1;mask<=3;++mask){
        auto specialize=[mask](const char* source){
            std::string shader(source);
            const auto version_end=shader.find('\n');
            shader.insert(version_end+1,std::string("#define CV_DETAIL ")+(mask&1?"1":"0")+"\n#define CV_TEXTURE "+(mask&2?"1":"0")+"\n");
            return shader;
        };
        const auto vertex=specialize(vs_source),fragment=specialize(fs_source);
        const auto vs=compile(GL_VERTEX_SHADER,vertex.c_str(),error_);
        const auto fs=vs?compile(GL_FRAGMENT_SHADER,fragment.c_str(),error_):0;
        auto& variant=variants_[mask-1];
        GLint linked=0;
        if(vs&&fs){
            variant.program=glCreateProgram();
            if(variant.program){glAttachShader(variant.program,vs);glAttachShader(variant.program,fs);glLinkProgram(variant.program);glGetProgramiv(variant.program,GL_LINK_STATUS,&linked);}
        }
        if(vs)glDeleteShader(vs);
        if(fs)glDeleteShader(fs);
        if(!linked){if(variant.program)error_=info(variant.program,false);release();return false;}
        variant.vp=glGetUniformLocation(variant.program,"viewProjection");
        if(mask&2)variant.sampler=glGetUniformLocation(variant.program,"materialTexture");
        variant.baked=glGetUniformLocation(variant.program,"useBakedComponent");
        if(variant.vp<0||variant.baked<0||((mask&2)&&variant.sampler<0)){error_="material variant uniforms";release();return false;}
    }
    const auto bvs=compile(GL_VERTEX_SHADER,base_vs,error_);
    const auto bfs=bvs?compile(GL_FRAGMENT_SHADER,base_fs,error_):0;
    GLint base_ok=0;
    if(bvs&&bfs){
        base_program_=glCreateProgram();
        if(base_program_){glAttachShader(base_program_,bvs);glAttachShader(base_program_,bfs);glLinkProgram(base_program_);glGetProgramiv(base_program_,GL_LINK_STATUS,&base_ok);}
    }
    if(bvs)glDeleteShader(bvs);
    if(bfs)glDeleteShader(bfs);
    if(!base_ok){if(base_program_)error_=info(base_program_,false);release();return false;}
    base_vp_=glGetUniformLocation(base_program_,"viewProjection");
    MeshUploadScratch scratch;
    if(base_vp_<0||!upload(boxes_,indexed_primitive(ShapeKind::box),scratch)||!upload(cylinders_,indexed_primitive(ShapeKind::prism24),scratch)||!upload(cylinders_low_,indexed_primitive(ShapeKind::prism24,2),scratch)){
        if(error_.empty())error_="renderer initialization failed";
        release();return false;
    }
    return true;
}
bool GlesRenderer::set_terrain(const Mesh& mesh){
    if(!ready()){error_="renderer not initialized";return false;}
    if(!upload(terrain_,mesh))return false;
    release_terrain_chunks();return true;
}
bool GlesRenderer::set_terrain(const Ground& ground,double flat_half_extent){
    if(!ready()){error_="renderer not initialized";return false;}
    auto chunks=cv::render::terrain_chunks(ground,flat_half_extent,false);
    if(!chunks||chunks->empty()){error_="invalid terrain";return false;}
    if(chunks->size()==1&&chunks->front().plants.empty())return set_terrain(chunks->front().mesh);
    // Keep the previous terrain until every replacement chunk is uploaded.
    std::vector<GpuTerrainChunk> staged;staged.reserve(chunks->size());
    std::array<GpuMesh,plant_mesh_count> staged_plants{};
    std::size_t shared_vertices=0;
    MeshUploadScratch scratch;
    const auto discard=[&](){
        for(auto& chunk:staged){destroy(chunk.mesh);destroy(chunk.coarse);}
        for(auto& mesh:staged_plants)destroy(mesh);
    };
    try{
        for(auto& chunk:*chunks){
            staged.emplace_back();staged.back().bounds=chunk.bounds;
            if(!upload(staged.back().mesh,chunk.mesh,scratch)){discard();return false;}
            if(chunk.coarse){
                if(!upload(staged.back().coarse,*chunk.coarse,scratch)){discard();return false;}
                staged.back().lod_error=chunk.lod_error;
            }
            staged.back().vegetation_bounds=chunk.vegetation_bounds;
            staged.back().plant_counts=plant_batch_counts(chunk.plants);
            staged.back().plants=std::move(chunk.plants);
        }
        if(std::any_of(staged.begin(),staged.end(),[](const auto& c){return !c.plants.empty();})){
            // One prototype per type/LOD, not per chunk or plant.
            for(unsigned slot=0;slot<plant_mesh_count;++slot){
                auto mesh=plant_prototype(static_cast<PlantMeshSlot>(slot));shared_vertices+=mesh.vertices.size();
                if(!upload(staged_plants[slot],mesh,scratch)){discard();return false;}
            }
        }
    }catch(...){discard();throw;}
    destroy(terrain_);release_terrain_chunks();terrain_chunks_.swap(staged);
    plant_meshes_.swap(staged_plants);plant_shared_vertices_=shared_vertices;return true;
}
bool GlesRenderer::draw(GpuMesh& mesh,const std::vector<PackedInstance>& instances,DrawStats& stats){
    if(instances.empty())return true;
    if(!mesh.vao||instances.size()>32768){error_="invalid instance batch";return false;}
    const auto bytes=instances.size()*sizeof(PackedInstance);
    const bool allocate=bytes>mesh.capacity;
    const auto plan=plan_instance_upload(mesh.resident,instances,allocate);
    // Validate all pending writes before changing either cache or GPU.
    for(std::size_t k=0;k<plan.count;++k){
        const auto range=plan.ranges[k];
        for(auto n=range.first;n<range.first+range.count;++n){
            const auto& i=instances[n];
            for(float v:i.model)if(!std::isfinite(v)){error_="invalid model matrix";return false;}
            for(float v:i.normal)if(!std::isfinite(v)){error_="invalid normal matrix";return false;}
            for(float v:i.color)if(!std::isfinite(v)){error_="invalid tint";return false;}
            if(!std::isfinite(i.material)||i.material<0||i.material>=material_layers||std::floor(i.material)!=i.material){error_="invalid material layer";return false;}
        }
    }
    // Allocation (if needed) happens before any GPU mutation. Copy
    // only the ranges already validated and scheduled for upload.
    if(plan.count||mesh.resident.size()!=instances.size())update_resident(mesh.resident,instances,plan);
    glBindVertexArray(mesh.vao);
    if(plan.count){
        glBindBuffer(GL_ARRAY_BUFFER,mesh.instances);
        if(allocate){
            std::size_t cap=std::max<std::size_t>(mesh.capacity,4096);
            while(cap<bytes)cap*=2;
            glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(cap),nullptr,GL_STREAM_DRAW);
            mesh.capacity=cap;
        }
        for(std::size_t k=0;k<plan.count;++k){
            const auto range=plan.ranges[k];
            glBufferSubData(GL_ARRAY_BUFFER,static_cast<GLintptr>(range.first*sizeof(PackedInstance)),
                static_cast<GLsizeiptr>(range.count*sizeof(PackedInstance)),instances.data()+range.first);
        }
    }
    glDrawElementsInstanced(GL_TRIANGLES,mesh.count,mesh.index_type,nullptr,static_cast<GLsizei>(instances.size()));
    if(!gl_ok(error_,"draw")){mesh.capacity=0;mesh.resident.clear();return false;}
    ++stats.draws;stats.instances+=instances.size();
    stats.triangles+=static_cast<std::size_t>(mesh.count/3)*instances.size();
    const auto written=plan.instances*sizeof(PackedInstance);
    stats.uploaded_bytes+=written;stats.reused_bytes+=bytes-written;
    if(plan.count)++stats.upload_batches;
    else ++stats.reused_batches;
    return true;
}
std::optional<DrawStats> GlesRenderer::render(const Batches& b,const Matrix& vp,int width,int height,int scale,bool linear,bool material,bool fxaa,bool texture,int brightness,int samples){
    error_.clear();
    if(!ready()||width<=0||height<=0||width>16384||height>16384){error_="invalid renderer or viewport";return std::nullopt;}
    for(float x:vp)if(!std::isfinite(x)){error_="invalid camera matrix";return std::nullopt;}
    // Do not allocate a rejected candidate's GPU resources in normal play.
    if(experimental_compound_&&!standard_blocks_.vao&&!upload(standard_blocks_,standard_block_mesh()))return std::nullopt;
    scale=std::clamp(scale,50,100);
    const int rw=std::max(1,width*scale/100),rh=std::max(1,height*scale/100);
    const bool wants_scale=rw!=width||rh!=height;
    brightness=std::clamp(brightness,80,120);
    const bool wants_post=fxaa||brightness!=100;
    const bool post=wants_post&&ensure_composite();
    samples=samples==2||samples==4?samples:0;
    if(!samples){if(msaa_target_)release_msaa();failed_msaa_width_=failed_msaa_height_=failed_msaa_samples_=0;}
    const bool wants_target=wants_scale||post||samples!=0;
    if(!wants_target){if(target_)release_target();failed_width_=failed_height_=0;}
    bool offscreen=wants_target&&ensure_target(rw,rh);
    const bool multisampled=offscreen&&samples!=0&&ensure_msaa(rw,rh,samples);
    if(multisampled){
        // No depth resolve: the scene uses msaa_depth_ exclusively.
        release_target_depth();
    }else if(offscreen&&!ensure_target_depth()){
        failed_width_=rw;failed_height_=rh;
        offscreen=false;
    }
    glActiveTexture(GL_TEXTURE0);
    const bool textured=texture&&ensure_material_texture();
    error_.clear();
    glBindFramebuffer(GL_FRAMEBUFFER,multisampled?msaa_target_:offscreen?target_:0);
    glViewport(0,0,offscreen?rw:width,offscreen?rh:height);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(0.16f,0.22f,0.30f,1);glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    const bool base=!material&&!textured;
    GLint baked_uniform=-1;
    if(base){
        glUseProgram(base_program_);glUniformMatrix4fv(base_vp_,1,GL_FALSE,vp.data());
    }else{
        const unsigned mask=(material?1u:0u)|(textured?2u:0u);
        const auto& variant=variants_[mask-1];
        glUseProgram(variant.program);glUniformMatrix4fv(variant.vp,1,GL_FALSE,vp.data());
        baked_uniform=variant.baked;glUniform1i(baked_uniform,0);
        if(textured){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,material_texture_);glUniform1i(variant.sampler,0);}
    }
    DrawStats stats;stats.render_width=offscreen?rw:width;stats.render_height=offscreen?rh:height;
    stats.single_sample_depth=depth_!=0;
    stats.scale_fallback=wants_scale&&!offscreen;stats.post_fallback=wants_post&&!(post&&offscreen);stats.texture=textured;stats.base_shader=base;stats.samples=multisampled?samples:0;stats.msaa_fallback=samples!=0&&!multisampled;bool ok=true;
    // The per-draw uniform selects the baked stream; generic attribute
    // values may become unspecified after drawing an enabled array.
    const auto planes=clip_planes(vp);
    if(terrain_.vao||!terrain_chunks_.empty()){
        static const std::vector<PackedInstance> identity=[]{
            PackedInstance p;p.model={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            p.normal={1,0,0,0,1,0,0,0,1};p.color={1,1,1};return std::vector<PackedInstance>{p};
        }();
        if(terrain_.vao){
            stats.terrain_chunks=1;stats.terrain_triangles=static_cast<std::size_t>(terrain_.count)/3;
            ok=draw(terrain_,identity,stats);
        }else{
            stats.terrain_chunks=terrain_chunks_.size();
            for(auto& chunk:terrain_chunks_){
                const auto triangles=static_cast<std::size_t>(chunk.mesh.count)/3;
                if(terrain_outside_frustum(chunk.bounds,planes)){
                    ++stats.terrain_culled_chunks;stats.terrain_culled_triangles+=triangles;continue;
                }
                auto* selected=&chunk.mesh;
                if(chunk.coarse.vao&&terrain_lod_allowed(chunk.bounds,vp,stats.render_width,stats.render_height,chunk.lod_error)){
                    selected=&chunk.coarse;
                    ++stats.terrain_lod_chunks;
                    stats.terrain_lod_saved+=triangles-static_cast<std::size_t>(selected->count)/3;
                }
                stats.terrain_triangles+=static_cast<std::size_t>(selected->count)/3;
                if(!draw(*selected,identity,stats)){ok=false;break;}
            }
            // Canopies can remain visible when the corresponding ground
            // AABB is culled. Test their own full-detail union bounds.
            stats.vegetation_shared_vertices=plant_shared_vertices_;
            if(ok&&vegetation_quality_!=0){
                next_plant_selection_.assign(terrain_chunks_.size(),PlantSelection::hidden);
                for(std::size_t k=0;k<terrain_chunks_.size();++k){
                    const auto& chunk=terrain_chunks_[k];
                    if(chunk.plants.empty())continue;
                    ++stats.vegetation_chunks;
                    if(terrain_outside_frustum(chunk.vegetation_bounds,planes)){++stats.vegetation_culled_chunks;continue;}
                    const bool reduced=vegetation_quality_==1&&vegetation_far_allowed(chunk.vegetation_bounds,vp);
                    next_plant_selection_[k]=reduced?PlantSelection::reduced:PlantSelection::full_detail;
                    const auto& counts=chunk.plant_counts;
                    const auto triangles=reduced?counts.reduced_triangles:counts.full_triangles;
                    stats.vegetation_lod_saved+=counts.full_triangles-triangles;
                    stats.vegetation_instances+=reduced?counts.reduced_records:counts.full_records;
                    stats.vegetation_triangles+=triangles;
                }
                // Camera movement within the same chunk visibility and LOD
                // partition does not change any static instance transform.
                if(next_plant_selection_!=plant_selection_){
                    for(auto& batch:plant_batches_)batch.clear();
                    for(std::size_t k=0;k<terrain_chunks_.size();++k){
                        const auto selected=next_plant_selection_[k];
                        if(selected==PlantSelection::hidden)continue;
                        const bool reduced=selected==PlantSelection::reduced;
                        for(const auto& plant:terrain_chunks_[k].plants){
                            if(!plant_triangles(plant.kind,reduced))continue;
                            append_plant_instances(plant_batches_,plant,reduced);
                            ++stats.vegetation_packed_records;
                        }
                    }
                    plant_selection_.swap(next_plant_selection_);
                    ++stats.vegetation_batch_rebuilds;
                }
                // Stable chunk/record order allows the existing sparse
                // upload planner to reuse unchanged visible instance data.
                for(unsigned slot=0;slot<plant_mesh_count;++slot){
                    const auto& batch=plant_batches_[slot];if(batch.empty())continue;
                    if(!draw(plant_meshes_[slot],batch,stats)){ok=false;break;}
                    ++stats.vegetation_draws;
                }
            }
        }
    }
    if(ok){
        // Validate original limits before filtering or splitting.
        if(b.boxes.size()>32768||b.cylinders.size()>32768){error_="invalid instance batch";ok=false;}
        else{
            merged_blocks_.clear();
            const auto& selected=select_box_lod(b,vp,stats.render_width,stats.render_height,lod_boxes_,
                experimental_compound_?&merged_blocks_:nullptr);
            const auto& blocks=visible_detailed_instances(merged_blocks_,planes,visible_blocks_);
            const auto& boxes=visible_detailed_instances(selected,planes,visible_boxes_);
            const auto& cylinders=visible_detailed_instances(b.cylinders,planes,visible_cylinders_);
            stats.source_components=b.boxes.size()+b.cylinders.size();
            stats.merged_components_saved=merged_blocks_.size()*6;
            stats.box_lod_saved=b.boxes.size()-selected.size()-merged_blocks_.size()*7;
            stats.culled_components=selected.size()-boxes.size()+b.cylinders.size()-cylinders.size()+merged_blocks_.size()-blocks.size();
            ok=draw(boxes_,boxes,stats);
            if(ok&&!blocks.empty()){
                if(baked_uniform>=0)glUniform1i(baked_uniform,1);
                ok=draw(standard_blocks_,blocks,stats);
                if(baked_uniform>=0)glUniform1i(baked_uniform,0);
            }
            if(ok&&partition_cylinder_lod(cylinders,vp,stats.render_width,stats.render_height,full_cylinders_,small_cylinders_)){
                stats.cylinder_lod_components=small_cylinders_.size();
                ok=draw(cylinders_,full_cylinders_,stats)&&draw(cylinders_low_,small_cylinders_,stats);
            }else if(ok)ok=draw(cylinders_,cylinders,stats);
        }
    }
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);if(textured)glBindTexture(GL_TEXTURE_2D_ARRAY,0);glUseProgram(0);
    if(!ok||!gl_ok(error_,"frame")){glBindFramebuffer(GL_FRAMEBUFFER,0);return std::nullopt;}
    if(offscreen){
        // No subsequent pass reads depth. On tile GPUs discard it before leaving
        // the scene framebuffer so it need not be written back to memory.
        const GLenum unused_depth=GL_DEPTH_ATTACHMENT;
        glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&unused_depth);
    }
    if(multisampled){
        // Resolve at identical dimensions with NEAREST; scale/post happens afterwards.
        glBindFramebuffer(GL_READ_FRAMEBUFFER,msaa_target_);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,target_);
        glBlitFramebuffer(0,0,rw,rh,0,0,rw,rh,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        const GLenum resolved_color=GL_COLOR_ATTACHMENT0;
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER,1,&resolved_color);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        if(!gl_ok(error_,"MSAA resolve")){
            release_msaa();
            for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
            auto fallback=render(b,vp,width,height,scale,linear,material,fxaa,texture,brightness,0);
            failed_msaa_width_=rw;failed_msaa_height_=rh;failed_msaa_samples_=samples;
            if(fallback)fallback->msaa_fallback=true;
            return fallback;
        }
    }
    if(offscreen){
        if(post){
            if(present(rw,rh,width,height,linear,fxaa,brightness)){
                stats.fxaa=fxaa;stats.brightness=brightness;stats.post_draws=1;
                return stats;
            }
            glDeleteProgram(composite_);glDeleteVertexArrays(1,&composite_vao_);
            composite_=composite_vao_=0;composite_failed_=true;stats.post_fallback=true;
            for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER,target_);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
        glBlitFramebuffer(0,0,rw,rh,0,0,width,height,GL_COLOR_BUFFER_BIT,linear?GL_LINEAR:GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,width,height);
        if(!gl_ok(error_,"scaled presentation")){
            // Re-render this frame at full size; retain a failure marker until settings change.
            release_target();
            for(int i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
            auto fallback=render(b,vp,width,height,100,linear,material,false,texture,100);
            failed_width_=rw;failed_height_=rh;
            if(fallback){fallback->scale_fallback=wants_scale;fallback->post_fallback=wants_post;fallback->msaa_fallback=samples!=0;}
            return fallback;
        }
    }
    return stats;
}
}
