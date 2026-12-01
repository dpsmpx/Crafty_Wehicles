// Standalone GLES3 renderer; no Godot runtime or native engine library.
// Frozen exact triangle fixture, full window MSAA, four directional shadow cascades.
// Lighting is a prototype, not yet pixel-equivalent to the game.
#include <jni.h>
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
M perspective(float aspect){float f=1.f/std::tan(65.f*0.00872664626f),n=.05f,z=100.f;M m;m.v[0]=f/aspect;m.v[5]=f;m.v[10]=(z+n)/(n-z);m.v[11]=-1;m.v[14]=2*z*n/(n-z);return m;}
M ortho(float r,float n,float f){M m;m.v[0]=m.v[5]=1/r;m.v[10]=-2/(f-n);m.v[14]=-(f+n)/(f-n);m.v[15]=1;return m;}
constexpr int SHADOW_SIZE=2048;
GLuint vao=0,vbo=0,ibo=0,depthTex=0,fbo=0,mainProgram=0,optimizedProgram=0,depthProgram=0,depthVao=0,depthVbo=0,compactIbo=0;
GLsizei indexCount=0; int width=1,height=1;
GLint depthVP=-1;
struct Uniforms { GLint vp=-1,view=-1,light=-1,sun=-1; };
Uniforms uniforms[2];
bool compactIndices=false;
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
bool setup(const std::vector<uint8_t>&d,int samples){
 ready=false;error.clear();queries={};activePhase=-1;wasMeasuring=false;resetStats();
 if(d.size()<16||std::memcmp(d.data(),"CVM1",4)){error="invalid fixture header";return false;}
 uint32_t nv=read32(d.data()+4),ni=read32(d.data()+8);
 if(nv==0||ni==0||ni%3||nv>1000000||ni>3000000||16ull+48ull*nv+4ull*ni!=d.size()){error="invalid fixture size";return false;}
 for(uint32_t i=0;i<ni;i++)if(read32(d.data()+16+48ull*nv+4ull*i)>=nv){error="invalid index";return false;}
 GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);if(actual<2||samples<2){error="MSAA framebuffer unavailable";return false;}
 mainProgram=program(vertex,fragment);optimizedProgram=program(optimizedVertex,optimizedFragment);depthProgram=program(depthVertex,depthFragment);if(!mainProgram||!optimizedProgram||!depthProgram)return false;
 indexCount=GLsizei(ni);
 glGenVertexArrays(1,&vao);glBindVertexArray(vao);
 glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,48ull*nv,d.data()+16,GL_STATIC_DRAW);
 glGenBuffers(1,&ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,4ull*ni,d.data()+16+48ull*nv,GL_STATIC_DRAW);
 for(GLuint i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,i==2?4:3,GL_FLOAT,GL_FALSE,48,reinterpret_cast<void*>(uintptr_t(i*12)));}
 // Compact immutable position/index streams retain every vertex and index.
 compactIndices=nv<=65536;
 if(compactIndices){
  std::vector<uint16_t> compact(ni);
  for(uint32_t i=0;i<ni;i++)compact[i]=uint16_t(read32(d.data()+16+48ull*nv+4ull*i));
  glGenBuffers(1,&compactIbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,compactIbo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,2ull*ni,compact.data(),GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
 }
 std::vector<float> positions(3ull*nv);
 for(uint32_t i=0;i<nv;i++)std::memcpy(positions.data()+3ull*i,d.data()+16+48ull*i,12);
 glGenVertexArrays(1,&depthVao);glBindVertexArray(depthVao);
 glGenBuffers(1,&depthVbo);glBindBuffer(GL_ARRAY_BUFFER,depthVbo);
 glBufferData(GL_ARRAY_BUFFER,positions.size()*sizeof(float),positions.data(),GL_STATIC_DRAW);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,compactIndices?compactIbo:ibo);
 glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,12,nullptr);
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
 for(int i=0;i<2;i++){
  GLuint p=i?optimizedProgram:mainProgram;
  uniforms[i]={glGetUniformLocation(p,"vp"),glGetUniformLocation(p,"view"),glGetUniformLocation(p,"lightVP[0]"),glGetUniformLocation(p,"lightDir")};
  glUseProgram(p);glUniform1i(glGetUniformLocation(p,"shadowMap"),0);
 }
 glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);glFrontFace(GL_CW); // Godot triangle winding
 glCullFace(GL_BACK);
 std::string extensions;
 GLint num=0;glGetIntegerv(GL_NUM_EXTENSIONS,&num);for(int i=0;i<num;i++){auto s=glGetStringi(GL_EXTENSIONS,i);if(s){extensions+=reinterpret_cast<const char*>(s);extensions+=' ';}}
 timer=extensions.find("GL_EXT_disjoint_timer_query ")!=std::string::npos;
 genQ=reinterpret_cast<GenQ>(eglGetProcAddress("glGenQueriesEXT"));beginQ=reinterpret_cast<BeginQ>(eglGetProcAddress("glBeginQueryEXT"));
 endQ=reinterpret_cast<EndQ>(eglGetProcAddress("glEndQueryEXT"));getQ=reinterpret_cast<GetQ>(eglGetProcAddress("glGetQueryObjectuivEXT"));getQ64=reinterpret_cast<GetQ64>(eglGetProcAddress("glGetQueryObjectui64vEXT"));
 timer=timer&&genQ&&beginQ&&endQ&&getQ&&getQ64;
 if(timer)for(auto&q:queries)genQ(1,&q.id);
 if(glGetError()!=GL_NO_ERROR){error="GL initialization error";return false;}
 return ready=true;
}
std::string frame(double t,int phase,bool report,bool measure){
 if(!ready)return "not ready";
 if(phase<0||phase>1)return "invalid phase";
 if(activePhase!=phase){activePhase=phase;resetStats();}
 if(!measure||!wasMeasuring)resetStats();
 wasMeasuring=measure;
 // Completed warmup queries must not contaminate the measured phase.
 const int queryPhase=measure?phase:-2;
 poll(queryPhase);
 auto started=std::chrono::steady_clock::now();
 Query* shadowQuery=beginPass(queryPhase,0);
 // Deterministic orbit: starts from the game's rear chase viewpoint.
 float a=float(t)*0.18f;V target{0,2.6f,0},eye{9*std::sin(a),6.6f,-9*std::cos(a)};
 M view=look(eye,target);float aspect=float(width)/std::max(1,height);
 M vp=mul(perspective(aspect),view);
 V forward=norm(target-eye),sun=norm({-0.384f,0.743f,0.548f});
 std::array<M,4> light{};constexpr float split[5]={.05f,10,20,50,100};
 glBindVertexArray(phase?depthVao:vao);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
 glUseProgram(depthProgram);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.0f);
 for(int i=0;i<4;i++){
   float near=split[i],far=split[i+1],half=(far-near)*.5f;
   V center=eye+forward*((far+near)*.5f);
   float h=far*std::tan(65.f*0.00872664626f);
   float radius=std::ceil(std::sqrt(half*half+h*h*(1+aspect*aspect)));
   light[i]=mul(ortho(radius,0,2*radius+150),look(center+sun*(radius+75),center));
   glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,depthTex,0,i);glClear(GL_DEPTH_BUFFER_BIT);
   glUniformMatrix4fv(depthVP,1,GL_FALSE,light[i].v);glDrawElements(GL_TRIANGLES,indexCount,phase&&compactIndices?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,nullptr);
 }
 glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,0);
 finishPass(shadowQuery);
 Query* colorQuery=beginPass(queryPhase,1);
 glViewport(0,0,width,height);
 glClearColor(.58f,.75f,.86f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glBindVertexArray(vao);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,phase&&compactIndices?compactIbo:ibo);
 glUseProgram(phase?optimizedProgram:mainProgram);const auto&u=uniforms[phase];
 glUniformMatrix4fv(u.vp,1,GL_FALSE,vp.v);glUniformMatrix4fv(u.view,1,GL_FALSE,view.v);
 glUniformMatrix4fv(u.light,4,GL_FALSE,light[0].v);glUniform3f(u.sun,sun.x,sun.y,sun.z);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,depthTex);
 glDrawElements(GL_TRIANGLES,indexCount,phase&&compactIndices?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,nullptr);
 // The default depth buffer is cleared every frame, never read after color.
 // Avoid writing unused tile depth back to system memory.
 if(phase){GLenum attachment=GL_DEPTH;glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&attachment);}
 finishPass(colorQuery);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
 cpuSum+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();cpuCount++;
 if(!report)return {};
 char b[384];
 const double shadow=gpuCount[0]&&!invalidGpuWindow?gpuSum[0]/gpuCount[0]:-1;
 const double color=gpuCount[1]&&!invalidGpuWindow?gpuSum[1]/gpuCount[1]:-1;
 std::snprintf(b,sizeof b,"gpu_pass_sum_ms=%.3f gpu_shadow_ms=%.3f gpu_color_ms=%.3f shadow_samples=%d color_samples=%d gpu_disjoint=%d cpu_submit_ms=%.3f draws=5 triangles_per_pass=%d index_bits=%d",shadow>=0&&color>=0?shadow+color:-1,shadow,color,gpuCount[0],gpuCount[1],int(invalidGpuWindow),cpuSum/std::max(1,cpuCount),indexCount/3,phase&&compactIndices?16:32);
 resetStats();
 return b;
}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_initialize(JNIEnv* env,jclass,jbyteArray bytes,jint samples){
 std::vector<uint8_t>d(env->GetArrayLength(bytes));env->GetByteArrayRegion(bytes,0,jsize(d.size()),reinterpret_cast<jbyte*>(d.data()));
 if(!setup(d,samples))return env->NewStringUTF(("ERROR "+error).c_str());
 GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);char buf[512];
 std::snprintf(buf,sizeof buf,"OK GLES=%s GPU=%s vertices=%u triangles=%u source_surfaces=%u MSAA=%d shadows=4x2048 depth24 PCF=3x3 GPU_timer=%d",glGetString(GL_VERSION),glGetString(GL_RENDERER),read32(d.data()+4),read32(d.data()+8)/3,read32(d.data()+12),actual,int(timer));
 return env->NewStringUTF(buf);
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_resize(JNIEnv*,jclass,jint w,jint h){width=std::max(1,int(w));height=std::max(1,int(h));}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_draw(JNIEnv* env,jclass,jdouble t,jint phase,jboolean report,jboolean measure){
 auto s=frame(t,phase,report,measure);return s.empty()?nullptr:env->NewStringUTF(s.c_str());
}
