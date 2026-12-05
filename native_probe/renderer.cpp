// Standalone GLES3 renderer; no Godot runtime or native engine library.
// Frozen exact triangle fixture, full window MSAA, four directional shadow cascades.
// Lighting is a prototype, not yet pixel-equivalent to the game.
#ifndef CV_EMBEDDED_RENDERER
#include <jni.h>
#endif
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include <chrono>
#include "draw_order.h"
#include "frustum.h"
#include "motion.h"
#include "replay.h"
#include "live_pose.h"
#include "scene_packet.h"
namespace {
struct V {float x,y,z;};
V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V operator*(V a,float s){return {a.x*s,a.y*s,a.z*s};}
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
V norm(V a){return a*(1.f/std::sqrt(std::max(dot(a,a),1e-12f)));}
struct M {float v[16]{};};
M mul(const M&a,const M&b){M r;for(int c=0;c<4;c++)for(int i=0;i<4;i++)for(int k=0;k<4;k++)r.v[c*4+i]+=a.v[k*4+i]*b.v[c*4+k];return r;}
M look(V eye,V at){V z=norm(eye-at),x=norm(cross({0,1,0},z)),y=cross(z,x);M m;
 m.v[0]=x.x;m.v[4]=x.y;m.v[8]=x.z;m.v[12]=-dot(x,eye);
 m.v[1]=y.x;m.v[5]=y.y;m.v[9]=y.z;m.v[13]=-dot(y,eye);
 m.v[2]=z.x;m.v[6]=z.y;m.v[10]=z.z;m.v[14]=-dot(z,eye);m.v[15]=1;return m;}
M perspective(float aspect,float farPlane=100.f){float f=1.f/std::tan(65.f*0.00872664626f),n=.05f,z=farPlane;M m;m.v[0]=f/aspect;m.v[5]=f;m.v[10]=(z+n)/(n-z);m.v[11]=-1;m.v[14]=2*z*n/(n-z);return m;}
M ortho(float r,float n,float f){M m;m.v[0]=m.v[5]=1/r;m.v[10]=-2/(f-n);m.v[14]=-(f+n)/(f-n);m.v[15]=1;return m;}
constexpr int SHADOW_SIZE=2048;
GLuint vao=0,vbo=0,ibo=0,depthTex=0,fbo=0,mainProgram=0,optimizedProgram=0,pcfProgram=0,depthProgram=0,depthVao=0,depthVbo=0,compactIbo=0,sortedIbo=0;
GLsizei indexCount=0; int width=1,height=1;
GLint depthVP=-1;
GLuint movingDepthProgram=0,movingColorProgram=0;
GLint movingDepthVP=-1;
GLuint objectIdVbo=0,poseUbo=0,materialVbo=0;
bool materialPbr=false;
GLint pbrEye=-1;
std::vector<uint8_t> objectIds;
std::vector<cv_motion::Palette> replayFrames;
cv_live::Mailbox liveMailbox;
uint32_t lastLiveGeneration=0,lastLiveSequence=0;
uint64_t liveReads=0,liveRepeats=0,liveSkipped=0;
double liveAgeSum=0,liveAgePeak=0;
void resetLiveWindow(){liveReads=liveRepeats=liveSkipped=0;liveAgeSum=liveAgePeak=0;}
std::array<cv_motion::Pivot,cv_motion::objectCount> objectPivots{};
static_assert(sizeof(cv_motion::Palette)==6*16*sizeof(float),"std140 matrix palette layout");
uint32_t vehicleFirst=0;
std::vector<float> vehicleData,transformedData,transformedPositions;

struct Uniforms { GLint vp=-1,view=-1,light=-1,sun=-1; };
Uniforms uniforms[4];
bool compactIndices=false;
size_t sortedStride=0;
std::vector<cv_frustum::Span> bounds;
std::vector<cv_frustum::Range> visibleRanges;
std::string error; bool ready=false;
using GenQ=void(*)(GLsizei,GLuint*);
using BeginQ=void(*)(GLenum,GLuint);
using EndQ=void(*)(GLenum);
using GetQ=void(*)(GLuint,GLenum,GLuint*);
using GetQ64=void(*)(GLuint,GLenum,uint64_t*);
GenQ genQ=nullptr;BeginQ beginQ=nullptr;EndQ endQ=nullptr;GetQ getQ=nullptr;GetQ64 getQ64=nullptr;
constexpr GLenum TIME_ELAPSED=0x88BF,GPU_DISJOINT=0x8FBB,RESULT_AVAILABLE=0x8867,RESULT=0x8866;
struct Query {GLuint id=0;bool pending=false;int phase=-1,pass=0;};
std::array<Query,32> queries{}; bool timer=false;
double gpuSum[2]{},cpuSum=0;int gpuCount[2]{},cpuCount=0,activePhase=-1;
bool invalidGpuWindow=false,wasMeasuring=false;
void resetStats(){gpuSum[0]=gpuSum[1]=cpuSum=0;gpuCount[0]=gpuCount[1]=cpuCount=0;invalidGpuWindow=false;}
void poll(int phase){
 if(!timer)return;
 GLint disjoint=0;glGetIntegerv(GPU_DISJOINT,&disjoint);
 if(disjoint){resetStats();invalidGpuWindow=true;for(auto&q:queries)q.phase=-1;}
 for(auto&q:queries)if(q.pending){
   GLuint available=0;getQ(q.id,RESULT_AVAILABLE,&available);
   if(available){uint64_t ns=0;getQ64(q.id,RESULT,&ns);
     if(!disjoint&&!invalidGpuWindow&&q.phase==phase){gpuSum[q.pass]+=double(ns)/1e6;gpuCount[q.pass]++;}
     q.pending=false;
   }
 }
}
Query* beginPass(int phase,int pass){
 if(!timer)return nullptr;
 for(auto&q:queries)if(!q.pending){q.phase=phase;q.pass=pass;beginQ(TIME_ELAPSED,q.id);return &q;}
 return nullptr;
}
void finishPass(Query*q){if(q){endQ(TIME_ELAPSED);q->pending=true;}}
const char* depthVertex=R"(#version 300 es
layout(location=0) in vec3 p;
uniform mat4 vp;
void main(){gl_Position=vp*vec4(p,1.0);}
)";
const char* depthFragment=R"(#version 300 es
precision highp float;
void main(){}
)";
const char* vertex=R"(#version 300 es
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 color;
uniform mat4 vp;
uniform mat4 view;
out highp vec3 world;
out mediump vec3 normal;
out mediump vec3 albedo;
out highp float distanceView;
void main(){world=p;normal=n;albedo=color.rgb;distanceView=-(view*vec4(p,1.0)).z;gl_Position=vp*vec4(p,1.0);}
)";
const char* fragment=R"(#version 300 es
precision highp float;
precision highp sampler2DArrayShadow;
in highp vec3 world;
in mediump vec3 normal;
in mediump vec3 albedo;
in highp float distanceView;
uniform mat4 lightVP[4];
uniform vec3 lightDir;
uniform sampler2DArrayShadow shadowMap;
out vec4 frag;
void main(){
 vec3 n=normalize(normal);
 int c=distanceView<10.0?0:distanceView<20.0?1:distanceView<50.0?2:3;
 vec4 q=lightVP[c]*vec4(world,1.0);
 vec3 s=q.xyz/q.w*0.5+0.5;
 float shade=1.0;
 float ndl=max(dot(n,lightDir),0.0);
 if(distanceView<100.0&&all(greaterThan(s,vec3(0.0)))&&all(lessThan(s,vec3(1.0)))&&ndl>0.0){
   float bias=max(0.00015,0.00065*(1.0-ndl));
   float r=0.0;
   for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
     vec2 o=vec2(float(x),float(y))/2048.0;
     r+=texture(shadowMap,vec4(s.xy+o,float(c),s.z-bias));
   }
   shade=r/9.0;
 }
 vec3 lin=pow(albedo,vec3(2.2));
 vec3 lit=lin*(vec3(0.85,0.91,1.0)*0.75+vec3(1.15)*ndl*shade);
 frag=vec4(pow(clamp(lit,0.0,1.0),vec3(1.0/2.2)),1.0);
}
)";
// Same four orthographic matrices and nine PCF samples. Move linear
// transforms and constant-per-surface albedo conversion out of fragments.
// Raster interpolation is perspective-correct; floating-point rounding can
// differ from the baseline, so visual parity is still a device test.
const char* optimizedVertex=R"(#version 300 es
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 color;
uniform mat4 vp;
uniform mat4 view;
uniform mat4 lightVP[4];
out highp vec3 shadow0;
out highp vec3 shadow1;
out highp vec3 shadow2;
out highp vec3 shadow3;
out mediump vec3 normal;
out highp vec3 linearAlbedo;
out highp float distanceView;
void main(){vec4 pos=vec4(p,1.0);normal=n;linearAlbedo=pow(color.rgb,vec3(2.2));shadow0=(lightVP[0]*pos).xyz*0.5+0.5;shadow1=(lightVP[1]*pos).xyz*0.5+0.5;shadow2=(lightVP[2]*pos).xyz*0.5+0.5;shadow3=(lightVP[3]*pos).xyz*0.5+0.5;distanceView=-(view*vec4(p,1.0)).z;gl_Position=vp*vec4(p,1.0);}
)";
const char* optimizedFragment=R"(#version 300 es
precision highp float;
precision highp sampler2DArrayShadow;
in highp vec3 shadow0;
in highp vec3 shadow1;
in highp vec3 shadow2;
in highp vec3 shadow3;
in mediump vec3 normal;
in highp vec3 linearAlbedo;
in highp float distanceView;
uniform vec3 lightDir;
uniform sampler2DArrayShadow shadowMap;
out vec4 frag;
void main(){
 vec3 n=normalize(normal);
 int c=distanceView<10.0?0:distanceView<20.0?1:distanceView<50.0?2:3;
 vec3 s=c==0?shadow0:c==1?shadow1:c==2?shadow2:shadow3;
 float shade=1.0;
 float ndl=max(dot(n,lightDir),0.0);
 if(distanceView<100.0&&all(greaterThan(s,vec3(0.0)))&&all(lessThan(s,vec3(1.0)))&&ndl>0.0){
   float bias=max(0.00015,0.00065*(1.0-ndl));
   float r=0.0;
   for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
     vec2 o=vec2(float(x),float(y))/2048.0;
     r+=texture(shadowMap,vec4(s.xy+o,float(c),s.z-bias));
   }
   shade=r/9.0;
 }
 vec3 lin=linearAlbedo;
 vec3 lit=lin*(vec3(0.85,0.91,1.0)*0.75+vec3(1.15)*ndl*shade);
 frag=vec4(pow(clamp(lit,0.0,1.0),vec3(1.0/2.2)),1.0);
}
)";
// The only shader difference in this A/B is the PCF kernel evaluation.
std::string makePcfFragment(){
 std::string source=optimizedFragment;
 const std::string original=R"PCF(   float r=0.0;
   for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
     vec2 o=vec2(float(x),float(y))/2048.0;
     r+=texture(shadowMap,vec4(s.xy+o,float(c),s.z-bias));
   }
   shade=r/9.0;)PCF";
 const auto pos=source.find(original);
 if(pos==std::string::npos){error="PCF reference shader mismatch";return {};}
 source.replace(pos,original.size(),R"PCF(   // Sum of three adjacent linear samples has four discrete texel weights
   // [1-f, 1, 1, f]. Pair adjacent weights into two bilinear taps per axis.
   // Their tensor product is the original 3x3 bilinear kernel, not a smaller filter.
   vec2 texel=s.xy*2048.0-0.5;
   vec2 base=floor(texel);
   vec2 f=texel-base;
   vec2 w0=2.0-f;
   vec2 w1=1.0+f;
   vec2 a=(base-0.5+1.0/w0)/2048.0;
   vec2 b=(base+1.5+f/w1)/2048.0;
   float z=s.z-bias;
   float layer=float(c);
   float r=texture(shadowMap,vec4(a,layer,z))*w0.x*w0.y
          +texture(shadowMap,vec4(b.x,a.y,layer,z))*w1.x*w0.y
          +texture(shadowMap,vec4(a.x,b.y,layer,z))*w0.x*w1.y
          +texture(shadowMap,vec4(b,layer,z))*w1.x*w1.y;
   shade=r/9.0;)PCF");
 return source;
}
// Generate a separate dynamic shader path: the existing PCF4 and depth
// reference programs stay byte-for-byte unchanged.
std::string movingVertex(const char* original,bool depth){
 std::string source=original;
 const std::string entry="void main(){";
 auto i=source.find(entry);
 if(i==std::string::npos)return {};
 source.insert(i,"layout(location=3) in highp uint objectId;\nlayout(std140) uniform ObjectPoses { highp mat4 objectPose[6]; };\n");
 const std::string position=depth?"gl_Position=vp*vec4(p,1.0);":"vec4 pos=vec4(p,1.0);normal=n;";
 const std::string replacement=depth?
  "vec4 pos=vec4(p,1.0);if(objectId!=0u)pos=objectPose[int(objectId)]*pos;gl_Position=vp*pos;":
  "vec4 pos=vec4(p,1.0);normal=n;if(objectId!=0u){mat4 m=objectPose[int(objectId)];pos=m*pos;normal=mat3(m)*n;}";
 i=source.find(position);
 if(i==std::string::npos)return {};
 source.replace(i,position.size(),replacement);
 return source;
}
GLuint shader(GLenum type,const char* source){
 GLuint s=glCreateShader(type);glShaderSource(s,1,&source,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
 if(!ok){char msg[2048]{};glGetShaderInfoLog(s,sizeof msg,nullptr,msg);error=msg;glDeleteShader(s);return 0;}return s;
}
GLuint program(const char*a,const char*b){
 GLuint vs=shader(GL_VERTEX_SHADER,a),fs=shader(GL_FRAGMENT_SHADER,b);if(!vs||!fs)return 0;
 GLuint p=glCreateProgram();glAttachShader(p,vs);glAttachShader(p,fs);glLinkProgram(p);glDeleteShader(vs);glDeleteShader(fs);
 GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char msg[2048]{};glGetProgramInfoLog(p,sizeof msg,nullptr,msg);error=msg;glDeleteProgram(p);return 0;}return p;
}
uint32_t read32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
// Only call with the owning context current. Shared GL objects otherwise
// survive destruction of the worker context as long as Godot is alive.
void destroyRenderer(){
 const GLuint buffers[]={vbo,ibo,depthVbo,compactIbo,sortedIbo,objectIdVbo,poseUbo,materialVbo};
 glDeleteBuffers(GLsizei(sizeof buffers/sizeof buffers[0]),buffers);
 const GLuint vaos[]={vao,depthVao};glDeleteVertexArrays(2,vaos);
 glDeleteTextures(1,&depthTex);glDeleteFramebuffers(1,&fbo);
 const GLuint programs[]={mainProgram,optimizedProgram,pcfProgram,depthProgram,movingDepthProgram,movingColorProgram};
 for(GLuint p:programs)if(p)glDeleteProgram(p);
 vao=vbo=ibo=depthVbo=compactIbo=sortedIbo=objectIdVbo=poseUbo=materialVbo=depthVao=depthTex=fbo=0;
 materialPbr=false;pbrEye=-1;
 mainProgram=optimizedProgram=pcfProgram=depthProgram=movingDepthProgram=movingColorProgram=0;
 ready=false;
}
// CVM5 uses actual material parameters. CVM4 retains its baseline shaders.
bool replace_once(std::string& s,const std::string& a,const std::string& b){
 const auto i=s.find(a);if(i==std::string::npos)return false;s.replace(i,a.size(),b);return true;
}
bool pbrShaders(std::string& vs,std::string& fs){
 const char* srgb=R"GLSL(
vec3 toLinear(vec3 c){
 c=clamp(c,0.0,1.0);
 return mix(c/12.92,pow((c+0.055)/1.055,vec3(2.4)),greaterThan(c,vec3(0.04045)));
}
)GLSL";
 const char* pbr=R"GLSL(
vec3 toSrgb(vec3 c){
 c=max(c,vec3(0.0));
 return mix(c*12.92,1.055*pow(c,vec3(1.0/2.4))-0.055,greaterThan(c,vec3(0.0031308)));
}
float fresnel5(float x){float y=1.0-clamp(x,0.0,1.0);float y2=y*y;return y2*y2*y;}
vec3 shadePbr(vec3 n,float shadow){
 float rough=materialParams.x;
 float metal=materialParams.y;
 float spec=materialParams.z;
 vec3 v=normalize(cameraEye-worldPosition);
 vec3 h=normalize(v+lightDir);
 float nl=max(dot(n,lightDir),0.0);
 float nv=max(dot(n,v),0.0001);
 float nh=clamp(dot(n,h),0.0,1.0);
 float lh=clamp(dot(lightDir,h),0.0,1.0);
 vec3 f0=mix(vec3(0.16*spec*spec),linearAlbedo,metal);
 float fd=2.0*lh*lh*rough-0.5;
 float diffuse=(1.0+fd*fresnel5(nv))*(1.0+fd*fresnel5(nl))*nl;
 vec3 specular=vec3(0.0);
 if(rough>0.0&&nl>0.0){
  float a=rough*rough;
  float k=a/max(1.0-nh*nh+(nh*a)*(nh*a),0.0000001);
  float visibility=0.5/max(mix(2.0*nl*nv,nl+nv,a),0.0000001);
  vec3 f=f0+(vec3(clamp(50.0*f0.g,0.0,1.0))-f0)*fresnel5(lh);
  specular=nl*k*k*visibility*f;
 }
 vec3 ambient=toLinear(vec3(0.85,0.91,1.0))*0.75*linearAlbedo*(1.0-metal);
 vec3 direct=1.15*shadow*(linearAlbedo*(1.0-metal)*diffuse+specular);
 return clamp(toSrgb(ambient+direct),0.0,1.0);
}
)GLSL";
 return replace_once(vs,"layout(location=0) in vec3 p;","layout(location=4) in vec3 materialInput;\nlayout(location=0) in vec3 p;")&&
 replace_once(vs,"out highp float distanceView;","out highp float distanceView;\nout highp vec3 worldPosition;\nflat out highp vec3 materialParams;")&&
 replace_once(vs,"void main(){",std::string(srgb)+"void main(){")&&
 replace_once(vs,"linearAlbedo=pow(color.rgb,vec3(2.2));","linearAlbedo=toLinear(color.rgb);worldPosition=pos.xyz;materialParams=materialInput;")&&
 replace_once(fs,"in highp float distanceView;","in highp float distanceView;\nin highp vec3 worldPosition;\nflat in highp vec3 materialParams;\nuniform vec3 cameraEye;")&&
 replace_once(fs,"void main(){",std::string(srgb)+pbr+"void main(){")&&
 replace_once(fs,"vec3 lin=linearAlbedo;\n vec3 lit=lin*(vec3(0.85,0.91,1.0)*0.75+vec3(1.15)*ndl*shade);\n frag=vec4(pow(clamp(lit,0.0,1.0),vec3(1.0/2.2)),1.0);","frag=vec4(shadePbr(n,shade),1.0);");
}
bool setup(const std::vector<uint8_t>&d,int samples,bool buildOrder=true,GLuint colorTarget=0){
 ready=false;error.clear();queries={};activePhase=-1;wasMeasuring=false;resetStats();resetLiveWindow();lastLiveGeneration=lastLiveSequence=0;
 cv_scene::Counts validated;
 if(!cv_scene::validate(d.data(),d.size(),validated)){error="invalid scene packet";return false;}
 materialPbr=!std::memcmp(d.data(),"CVM5",4);
 uint32_t nv=read32(d.data()+4),ni=read32(d.data()+8),ns=read32(d.data()+12);
 if(nv==0||ni==0||ni%3||nv>1000000||ni>3000000||ns==0||ns>ni/3||116ull+(materialPbr?61ull:49ull)*nv+4ull*ni+4ull*ns!=d.size()){error="invalid fixture size";return false;}
 const size_t trailer=16ull+48ull*nv+4ull*ni+4ull*ns;
 vehicleFirst=read32(d.data()+trailer);
 if(!vehicleFirst||vehicleFirst>=nv){error="invalid vehicle vertex partition";return false;}
 objectIds.assign(d.begin()+trailer+4,d.begin()+trailer+4+nv);
 std::array<bool,cv_motion::objectCount> seen{};
 for(uint32_t i=0;i<nv;i++){
  const uint8_t id=objectIds[i];
  if(id>=cv_motion::objectCount||(id==0)!=(i<vehicleFirst)){error="invalid vertex object ID";return false;}
  seen[id]=true;
 }
 for(bool exists:seen)if(!exists){error="missing object geometry";return false;}
 std::memcpy(objectPivots.data(),d.data()+trailer+4+nv,sizeof(objectPivots));
 for(size_t i=0;i<objectPivots.size();i++){
  const auto& p=objectPivots[i];
  for(float v:p)if(!std::isfinite(v)||std::abs(v)>10000.f){error="invalid pivot";return false;}
  if(p[3]!=0.f&&p[3]!=1.f){error="invalid steering flag";return false;}
 }
 vehicleData.resize(12ull*(nv-vehicleFirst));
 std::memcpy(vehicleData.data(),d.data()+16+48ull*vehicleFirst,vehicleData.size()*sizeof(float));
 transformedData.resize(vehicleData.size());transformedPositions.resize(3ull*(nv-vehicleFirst));
 std::vector<uint32_t> source(ni);
 for(uint32_t i=0;i<ni;i++){source[i]=read32(d.data()+16+48ull*nv+4ull*i);if(source[i]>=nv){error="invalid index";return false;}}
 std::vector<cv_order::Span> spans;spans.reserve(ns);
 bounds.clear();bounds.reserve(ns);visibleRanges.clear();visibleRanges.reserve(ns);
 size_t offset=0;
 for(uint32_t i=0;i<ns;i++){
  size_t count=read32(d.data()+16+48ull*nv+4ull*ni+4ull*i);
  if(!count||count%3||count>ni-offset){error="invalid surface span";return false;}
  cv_order::Span span;span.first=offset;span.count=count;
  cv_frustum::Span bound;bound.first=offset;bound.count=count;
  const uint8_t object=objectIds[source[offset]];
  for(size_t j=offset;j<offset+count;j++){
   if(objectIds[source[j]]!=object){error="surface crosses object partition";return false;}
   float xyz[3];std::memcpy(xyz,d.data()+16+48ull*source[j],12);
   for(int k=0;k<3;k++){if(!std::isfinite(xyz[k])){error="nonfinite position";return false;}span.center[k]+=double(xyz[k])/count;}
   bound.add(xyz);
  }
  bounds.push_back(bound);spans.push_back(span);offset+=count;
 }
 if(offset!=ni){error="incomplete surface coverage";return false;}
 glBindFramebuffer(GL_FRAMEBUFFER,colorTarget);
 GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);if(actual<2||samples<2){error="MSAA framebuffer unavailable";return false;}
 const auto pcfSource=makePcfFragment();if(pcfSource.empty())return false;
 mainProgram=program(vertex,fragment);optimizedProgram=program(optimizedVertex,optimizedFragment);
 pcfProgram=program(optimizedVertex,pcfSource.c_str());
 depthProgram=program(depthVertex,depthFragment);if(!mainProgram||!optimizedProgram||!pcfProgram||!depthProgram)return false;
 const auto movingDepth=movingVertex(depthVertex,true);
 auto movingColor=movingVertex(optimizedVertex,false);
 auto movingFragment=pcfSource;
 if(materialPbr&&!pbrShaders(movingColor,movingFragment)){error="material shader source mismatch";return false;}
 if(movingDepth.empty()||movingColor.empty()){error="dynamic vertex shader mismatch";return false;}
 movingDepthProgram=program(movingDepth.c_str(),depthFragment);
 movingColorProgram=program(movingColor.c_str(),movingFragment.c_str());
 if(!movingDepthProgram||!movingColorProgram)return false;
 indexCount=GLsizei(ni);
 glGenVertexArrays(1,&vao);glBindVertexArray(vao);
 glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,48ull*nv,d.data()+16,GL_STATIC_DRAW);
 glGenBuffers(1,&ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,4ull*ni,d.data()+16+48ull*nv,GL_STATIC_DRAW);
 for(GLuint i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,i==2?4:3,GL_FLOAT,GL_FALSE,48,reinterpret_cast<void*>(uintptr_t(i*12)));}
 glGenBuffers(1,&objectIdVbo);glBindBuffer(GL_ARRAY_BUFFER,objectIdVbo);
 glBufferData(GL_ARRAY_BUFFER,objectIds.size(),objectIds.data(),GL_STATIC_DRAW);
 glEnableVertexAttribArray(3);glVertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,1,nullptr);
 if(materialPbr){
  glGenBuffers(1,&materialVbo);glBindBuffer(GL_ARRAY_BUFFER,materialVbo);
  glBufferData(GL_ARRAY_BUFFER,12ull*nv,d.data()+trailer+4+nv+sizeof(objectPivots),GL_STATIC_DRAW);
  glEnableVertexAttribArray(4);glVertexAttribPointer(4,3,GL_FLOAT,GL_FALSE,12,nullptr);
 }
 // Compact immutable position/index streams retain every vertex and index.
 compactIndices=nv<=65536;
 if(compactIndices){
  std::vector<uint16_t> compact(ni);
  for(uint32_t i=0;i<ni;i++)compact[i]=uint16_t(read32(d.data()+16+48ull*nv+4ull*i));
  glGenBuffers(1,&compactIbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,compactIbo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,2ull*ni,compact.data(),GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
 }
 // Precompute immutable per-sector index orders, avoiding per-frame CPU sorting
 // or upload. A candidate only changes draw order, not the vertex/shadow stream.
 sortedStride=0;
 if(buildOrder){
 sortedStride=size_t(ni)*(compactIndices?2:4);
 if(sortedStride*cv_order::directions>64ull*1024*1024){error="sorted index budget exceeded";return false;}
 std::vector<uint8_t> orders(sortedStride*cv_order::directions);
 for(int bin=0;bin<cv_order::directions;bin++){
  const auto sorted=cv_order::sorted(source,spans,bin);
  if(sorted.size()!=ni){error="sorted index coverage mismatch";return false;}
  for(size_t j=0;j<sorted.size();j++){
   auto* dst=orders.data()+size_t(bin)*sortedStride+j*(compactIndices?2:4);
   if(compactIndices){uint16_t val=uint16_t(sorted[j]);std::memcpy(dst,&val,2);}
   else{uint32_t val=sorted[j];std::memcpy(dst,&val,4);}
  }
 }
 glGenBuffers(1,&sortedIbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,sortedIbo);
 glBufferData(GL_ELEMENT_ARRAY_BUFFER,orders.size(),orders.data(),GL_STATIC_DRAW);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
 }
 std::vector<float> positions(3ull*nv);
 for(uint32_t i=0;i<nv;i++)std::memcpy(positions.data()+3ull*i,d.data()+16+48ull*i,12);
 glGenVertexArrays(1,&depthVao);glBindVertexArray(depthVao);
 glGenBuffers(1,&depthVbo);glBindBuffer(GL_ARRAY_BUFFER,depthVbo);
 glBufferData(GL_ARRAY_BUFFER,positions.size()*sizeof(float),positions.data(),GL_STATIC_DRAW);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,compactIndices?compactIbo:ibo);
 glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,12,nullptr);
 glBindBuffer(GL_ARRAY_BUFFER,objectIdVbo);glEnableVertexAttribArray(3);glVertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,1,nullptr);
 glGenTextures(1,&depthTex);glBindTexture(GL_TEXTURE_2D_ARRAY,depthTex);
 glTexStorage3D(GL_TEXTURE_2D_ARRAY,1,GL_DEPTH_COMPONENT24,SHADOW_SIZE,SHADOW_SIZE,4);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
 glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,depthTex,0,0);
 GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){error="shadow framebuffer incomplete";return false;}
 glBindFramebuffer(GL_FRAMEBUFFER,0);
 depthVP=glGetUniformLocation(depthProgram,"vp");
 movingDepthVP=glGetUniformLocation(movingDepthProgram,"vp");
 const GLuint depthBlock=glGetUniformBlockIndex(movingDepthProgram,"ObjectPoses"),colorBlock=glGetUniformBlockIndex(movingColorProgram,"ObjectPoses");
 if(movingDepthVP<0||depthBlock==GL_INVALID_INDEX||colorBlock==GL_INVALID_INDEX){error="dynamic pose block unavailable";return false;}
 GLint depthSize=0,colorSize=0;
 glGetActiveUniformBlockiv(movingDepthProgram,depthBlock,GL_UNIFORM_BLOCK_DATA_SIZE,&depthSize);
 glGetActiveUniformBlockiv(movingColorProgram,colorBlock,GL_UNIFORM_BLOCK_DATA_SIZE,&colorSize);
 if(depthSize!=GLint(sizeof(cv_motion::Palette))||colorSize!=depthSize){error="dynamic pose block size mismatch";return false;}
 glUniformBlockBinding(movingDepthProgram,depthBlock,0);glUniformBlockBinding(movingColorProgram,colorBlock,0);
 glGenBuffers(1,&poseUbo);glBindBuffer(GL_UNIFORM_BUFFER,poseUbo);
 glBufferData(GL_UNIFORM_BUFFER,sizeof(cv_motion::Palette),nullptr,GL_STREAM_DRAW);
 for(int i=0;i<4;i++){
  GLuint p=i==3?movingColorProgram:(i==2?pcfProgram:(i==1?optimizedProgram:mainProgram));
  uniforms[i]={glGetUniformLocation(p,"vp"),glGetUniformLocation(p,"view"),glGetUniformLocation(p,"lightVP[0]"),glGetUniformLocation(p,"lightDir")};
  glUseProgram(p);glUniform1i(glGetUniformLocation(p,"shadowMap"),0);
 }
 pbrEye=materialPbr?glGetUniformLocation(movingColorProgram,"cameraEye"):-1;
 if(materialPbr&&pbrEye<0){error="PBR camera uniform unavailable";return false;}
 glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);glFrontFace(GL_CW); // Godot triangle winding
 glCullFace(GL_BACK);
 std::string extensions;
 GLint num=0;glGetIntegerv(GL_NUM_EXTENSIONS,&num);for(int i=0;i<num;i++){auto s=glGetStringi(GL_EXTENSIONS,i);if(s){extensions+=reinterpret_cast<const char*>(s);extensions+=' ';}}
 timer=extensions.find("GL_EXT_disjoint_timer_query ")!=std::string::npos;
 genQ=reinterpret_cast<GenQ>(eglGetProcAddress("glGenQueriesEXT"));beginQ=reinterpret_cast<BeginQ>(eglGetProcAddress("glBeginQueryEXT"));
 endQ=reinterpret_cast<EndQ>(eglGetProcAddress("glEndQueryEXT"));getQ=reinterpret_cast<GetQ>(eglGetProcAddress("glGetQueryObjectuivEXT"));getQ64=reinterpret_cast<GetQ64>(eglGetProcAddress("glGetQueryObjectui64vEXT"));
 timer=timer&&genQ&&beginQ&&endQ&&getQ&&getQ64&&buildOrder;
 if(timer)for(auto&q:queries)genQ(1,&q.id);
 if(glGetError()!=GL_NO_ERROR){error="GL initialization error";return false;}
 return ready=true;
}
std::string frame(double t,int phase,bool report,bool measure,bool replayCamera=false,const cv_live::Frame* external=nullptr,const V* externalCamera=nullptr,GLuint colorTarget=0){
 if(!ready)return "not ready";
 if(phase<0||phase>8)return "invalid phase";
 cv_live::Frame live;
 if(phase==8){if(external)live=*external;else if(!liveMailbox.read(live))return "live_waiting_for_frame";}
 if(phase==8){
  if(live.generation!=lastLiveGeneration){lastLiveGeneration=live.generation;lastLiveSequence=live.sequence;resetLiveWindow();}
  else if(live.sequence==lastLiveSequence)liveRepeats++;
  else if(live.sequence>lastLiveSequence)liveSkipped+=uint64_t(live.sequence)-lastLiveSequence-1;
  lastLiveSequence=live.sequence;
  const double age=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-live.received).count();
  liveAgeSum+=age;liveAgePeak=std::max(liveAgePeak,age);liveReads++;
 }
 if(activePhase!=phase){activePhase=phase;resetStats();}
 if(!measure||!wasMeasuring)resetStats();
 wasMeasuring=measure;
 // Completed warmup queries must not contaminate the measured phase.
 const int queryPhase=measure?phase:-2;
 poll(queryPhase);
 auto started=std::chrono::steady_clock::now();
 Query* shadowQuery=measure?beginPass(queryPhase,0):nullptr;
 // Deterministic orbit: starts from the game's rear chase viewpoint.
 float a=float(t)*0.18f;V target{0,2.6f,0},eye{9*std::sin(a),6.6f,-9*std::cos(a)};
 if(phase==7||phase==8||replayCamera){
  const auto& chassis=phase==8?live.poses[1]:replayFrames[cv_replay::sample(t,replayFrames.size())][1];
  V shift{chassis[12],chassis[13],chassis[14]};target=target+shift;eye=eye+shift;
 }
 if(externalCamera){eye=externalCamera[0];target=externalCamera[1];}
 M view=look(eye,target);float aspect=float(width)/std::max(1,height);
 // Embedded chase camera matches Godot Camera3D defaults (near .05, far 4000, vertical FOV 65). Keep standalone probe baseline.
 M vp=mul(perspective(aspect,externalCamera?4000.f:100.f),view);
 V forward=norm(target-eye),sun=norm({-0.384f,0.743f,0.548f});
 std::array<M,4> light{};constexpr float split[5]={.05f,10,20,50,100};
 const bool moving=phase>=6;
 if(moving){
  const auto palette=phase==8?live.poses:(phase==7?replayFrames[cv_replay::sample(t,replayFrames.size())]:cv_motion::palette(t,objectPivots));
  glBindBuffer(GL_UNIFORM_BUFFER,poseUbo);
  // Orphan previous storage instead of overwriting GPU-in-flight data.
  glBufferData(GL_UNIFORM_BUFFER,sizeof(palette),palette.data(),GL_STREAM_DRAW);
  glBindBufferBase(GL_UNIFORM_BUFFER,0,poseUbo);
 }
 glBindVertexArray(phase?depthVao:vao);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
 glUseProgram(moving?movingDepthProgram:depthProgram);
 glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.0f);
 for(int i=0;i<4;i++){
   float near=split[i],far=split[i+1],half=(far-near)*.5f;
   V center=eye+forward*((far+near)*.5f);
   float h=far*std::tan(65.f*0.00872664626f);
   float radius=std::ceil(std::sqrt(half*half+h*h*(1+aspect*aspect)));
   light[i]=mul(ortho(radius,0,2*radius+150),look(center+sun*(radius+75),center));
   glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,depthTex,0,i);glClear(GL_DEPTH_BUFFER_BIT);
   glUniformMatrix4fv(moving?movingDepthVP:depthVP,1,GL_FALSE,light[i].v);glDrawElements(GL_TRIANGLES,indexCount,phase&&compactIndices?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,nullptr);
 }
 glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,colorTarget);
 finishPass(shadowQuery);
 Query* colorQuery=measure?beginPass(queryPhase,1):nullptr;
 glViewport(0,0,width,height);
 glClearColor(.58f,.75f,.86f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glBindVertexArray(vao);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,phase&&compactIndices?compactIbo:ibo);
 // PCF4 is the validated native reference. Candidate adds a full-resolution
 // opaque depth prepass; no triangles, shadow samples or color settings removed.
 if(phase==3){
  glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glUseProgram(depthProgram);
  glUniformMatrix4fv(depthVP,1,GL_FALSE,vp.v);
  glDrawElements(GL_TRIANGLES,indexCount,compactIndices?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,nullptr);
  glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
  glDepthMask(GL_FALSE);
  glDepthFunc(GL_EQUAL);
 }
 glUseProgram(moving?movingColorProgram:(phase>=2?pcfProgram:(phase==1?optimizedProgram:mainProgram)));
 const auto&u=uniforms[moving?3:std::min(phase,2)];
 glUniformMatrix4fv(u.vp,1,GL_FALSE,vp.v);glUniformMatrix4fv(u.view,1,GL_FALSE,view.v);
 glUniformMatrix4fv(u.light,4,GL_FALSE,light[0].v);glUniform3f(u.sun,sun.x,sun.y,sun.z);
 if(moving&&materialPbr)glUniform3f(pbrEye,eye.x,eye.y,eye.z);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,depthTex);
 const int bin=phase==4?cv_order::sector(a):-1;
 const void* indexOffset=nullptr;
 if(phase==4){glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,sortedIbo);indexOffset=reinterpret_cast<const void*>(uintptr_t(size_t(bin)*sortedStride));}
 const GLenum indexType=phase&&compactIndices?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT;
 size_t colorIndices=size_t(indexCount),colorDraws=1;
 if(phase==5){
  cv_frustum::visible(bounds,cv_frustum::planes(vp.v),visibleRanges);
  colorIndices=0;colorDraws=visibleRanges.size();
  for(const auto& range:visibleRanges){
   glDrawElements(GL_TRIANGLES,GLsizei(range.count),indexType,
     reinterpret_cast<const void*>(uintptr_t(range.first*(compactIndices?2:4))));
   colorIndices+=range.count;
  }
 }else glDrawElements(GL_TRIANGLES,indexCount,indexType,indexOffset);
 if(phase==3){glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);}
 // The default depth buffer is cleared every frame, never read after color.
 // Avoid writing unused tile depth back to system memory.
 if(phase&&!colorTarget){GLenum attachment=GL_DEPTH;glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&attachment);}
 finishPass(colorQuery);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
 cpuSum+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();cpuCount++;
 if(!report)return {};
 char b[768];
 const double shadow=gpuCount[0]&&!invalidGpuWindow?gpuSum[0]/gpuCount[0]:-1;
 const double color=gpuCount[1]&&!invalidGpuWindow?gpuSum[1]/gpuCount[1]:-1;
 std::snprintf(b,sizeof b,"gpu_pass_sum_ms=%.3f gpu_shadow_ms=%.3f gpu_color_ms=%.3f shadow_samples=%d color_samples=%d gpu_disjoint=%d cpu_submit_ms=%.3f draws=%d triangles_per_pass=%d index_bits=%d pcf_fetches=%d depth_prepass=%d sorted_opaque=%d order_bin=%d frustum_cull=%d color_triangles=%zu color_draws=%zu pose_upload_bytes=%zu",shadow>=0&&color>=0?shadow+color:-1,shadow,color,gpuCount[0],gpuCount[1],int(invalidGpuWindow),cpuSum/std::max(1,cpuCount),int(4+colorDraws+(phase==3?1:0)),indexCount/3,phase&&compactIndices?16:32,phase>=2?4:9,int(phase==3),int(phase==4),bin,int(phase==5),colorIndices/3,colorDraws,moving?sizeof(cv_motion::Palette):size_t(0));
 std::string result=b;
 if(phase==8){
  char stats[256];
  std::snprintf(stats,sizeof stats," live_generation=%u live_sequence=%u live_reads=%llu live_repeated=%llu live_skipped=%llu live_age_mean_ms=%.3f live_age_peak_ms=%.3f",live.generation,live.sequence,(unsigned long long)liveReads,(unsigned long long)liveRepeats,(unsigned long long)liveSkipped,liveAgeSum/std::max(uint64_t(1),liveReads),liveAgePeak);
  result+=stats;resetLiveWindow();
 }
 resetStats();
 return result;
}
// Compare resolved full-resolution window color at identical camera poses.
// This is deliberately outside timed runs. No depth or quality setting changes.
// Outside timed runs only: bake the same moving pose on CPU into the
// existing reference streams, then restore the immutable source data.
void uploadReferencePose(double t,bool restore,int candidate){
 const auto palette=candidate==7?replayFrames[cv_replay::sample(t,replayFrames.size())]:cv_motion::palette(t,objectPivots);
 transformedData=vehicleData;
 for(size_t i=0;i<vehicleData.size();i+=12){
  const auto& pose=palette[objectIds[vehicleFirst+i/12]];
  const auto pos=restore?std::array<float,3>{{vehicleData[i],vehicleData[i+1],vehicleData[i+2]}}:cv_motion::transform(pose,&vehicleData[i],true);
  const auto normal=restore?std::array<float,3>{{vehicleData[i+3],vehicleData[i+4],vehicleData[i+5]}}:cv_motion::transform(pose,&vehicleData[i+3],false);
  for(int k=0;k<3;k++){
   transformedData[i+k]=pos[k];transformedData[i+3+k]=normal[k];transformedPositions[i/4+k]=pos[k];
  }
 }
 glBindBuffer(GL_ARRAY_BUFFER,vbo);
 glBufferSubData(GL_ARRAY_BUFFER,48ull*vehicleFirst,transformedData.size()*sizeof(float),transformedData.data());
 glBindBuffer(GL_ARRAY_BUFFER,depthVbo);
 glBufferSubData(GL_ARRAY_BUFFER,12ull*vehicleFirst,transformedPositions.size()*sizeof(float),transformedPositions.data());
}
std::string validateVariant(int candidate,const char* name){
 if(!ready||width<=1||height<=1||uint64_t(width)*height>20000000)return std::string(name)+" unavailable: invalid surface";
 const size_t pixels=size_t(width)*height,bytes=pixels*4;
 std::vector<uint8_t> a(bytes),b(bytes);
 uint64_t count=0,over1=0,over2=0,over4=0,sum=0;
 int peak=0;std::string result;
 for(int k=0;k<6;k++){
  const double orbit=candidate==7?0.65*k:6.0*k;
  if(candidate>=6)uploadReferencePose(orbit,false,candidate);
  frame(orbit,2,false,false,candidate==7);
  glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,a.data());
  GLenum e=glGetError();
  if(candidate>=6)uploadReferencePose(orbit,true,candidate);
  GLenum restoreError=glGetError();
  if(e!=GL_NO_ERROR||restoreError!=GL_NO_ERROR){char msg[160];std::snprintf(msg,sizeof msg,"%s unavailable: reference readback or restore GL error 0x%x/0x%x",name,unsigned(e),unsigned(restoreError));return msg;}
  frame(orbit,candidate,false,false);
  glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,b.data());
  e=glGetError();
  if(e!=GL_NO_ERROR){char msg[160];std::snprintf(msg,sizeof msg,"%s unavailable: candidate readback GL error 0x%x",name,unsigned(e));return msg;}
  uint64_t localSum=0,localOver2=0;int localPeak=0;
  for(size_t i=0;i<bytes;i+=4){
   int pd=0;
   for(int c=0;c<3;c++){
    int d=std::abs(int(a[i+c])-int(b[i+c]));
    pd=std::max(pd,d);localSum+=d;
   }
   localPeak=std::max(localPeak,pd);
   over1+=pd>1;over2+=pd>2;over4+=pd>4;localOver2+=pd>2;
  }
  count+=pixels;sum+=localSum;peak=std::max(peak,localPeak);
  char line[256];
  std::snprintf(line,sizeof line,"[CVNative] %s orbit=%.1f pixels=%zu mae_rgb=%.6f max_channel=%d pixels_gt2=%llu\n",name,orbit,pixels,double(localSum)/(3*pixels),localPeak,(unsigned long long)localOver2);
  result+=line;
 }
 // Conservative acceptance: candidate must never deviate by more than two
 // 8-bit levels in these sampled images. Always benchmark, never auto-promote.
 char line[384];
 std::snprintf(line,sizeof line,"[CVNative] %s verdict=%s pixels=%llu mae_rgb=%.6f max_channel=%d pixels_gt1=%llu pixels_gt2=%llu pixels_gt4=%llu",name,peak<=2?"PASS":"FAIL",(unsigned long long)count,double(sum)/(3*count),peak,(unsigned long long)over1,(unsigned long long)over2,(unsigned long long)over4);
 result+=line;
 activePhase=-1;wasMeasuring=false;resetStats();
 return result;
}
std::string validatePcf(){
 const auto frustum=validateVariant(5,"frustum_parity");
 const auto motion=validateVariant(6,"motion_parity");
 const auto replay=validateVariant(7,"physics_replay_parity");
 return frustum+"\n"+motion+"\n"+replay;
}
}
#ifndef CV_EMBEDDED_RENDERER
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_initialize(JNIEnv* env,jclass,jbyteArray bytes,jbyteArray replay,jint samples){
 std::vector<uint8_t>d(env->GetArrayLength(bytes));env->GetByteArrayRegion(bytes,0,jsize(d.size()),reinterpret_cast<jbyte*>(d.data()));
 std::vector<uint8_t> poses(env->GetArrayLength(replay));env->GetByteArrayRegion(replay,0,jsize(poses.size()),reinterpret_cast<jbyte*>(poses.data()));
 if(!cv_replay::decode(poses,replayFrames))return env->NewStringUTF("ERROR invalid physics replay");
 if(!setup(d,samples))return env->NewStringUTF(("ERROR "+error).c_str());
 GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);char buf[512];
 std::snprintf(buf,sizeof buf,"OK GLES=%s GPU=%s vertices=%u triangles=%u source_surfaces=%u MSAA=%d shadows=4x2048 depth24 PCF=3x3 GPU_timer=%d order_sectors=72 order_bytes=%zu vehicle_first=%u objects=6 pose_ubo_bytes=%zu replay_frames=%zu replay_hz=%u",glGetString(GL_VERSION),glGetString(GL_RENDERER),read32(d.data()+4),read32(d.data()+8)/3,read32(d.data()+12),actual,int(timer),sortedStride*cv_order::directions,vehicleFirst,sizeof(cv_motion::Palette),replayFrames.size(),cv_replay::rate);
 return env->NewStringUTF(buf);
}
// No GLES calls on the producer thread. A frame is accepted atomically or
// rejected; the GL thread snapshots it once for camera and all render passes.
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_beginLive(JNIEnv*,jclass,jint generation){
 return generation>0&&liveMailbox.begin(uint32_t(generation));
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_submitLive(JNIEnv* env,jclass,jbyteArray packet){
 if(!packet||env->GetArrayLength(packet)!=jsize(cv_live::packetBytes))return JNI_FALSE;
 std::array<uint8_t,cv_live::packetBytes> bytes{};
 env->GetByteArrayRegion(packet,0,jsize(bytes.size()),reinterpret_cast<jbyte*>(bytes.data()));
 if(env->ExceptionCheck())return JNI_FALSE;
 return liveMailbox.submit(bytes.data(),bytes.size());
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_resize(JNIEnv*,jclass,jint w,jint h){width=std::max(1,int(w));height=std::max(1,int(h));}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_draw(JNIEnv* env,jclass,jdouble t,jint phase,jboolean report,jboolean measure){
 auto s=frame(t,phase,report,measure);return s.empty()?nullptr:env->NewStringUTF(s.c_str());
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_validatePcf(JNIEnv* env,jclass){return env->NewStringUTF(validatePcf().c_str());}

#endif
