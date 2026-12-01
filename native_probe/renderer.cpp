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
GLuint vao=0,vbo=0,ibo=0,depthTex=0,fbo=0,mainProgram=0,depthProgram=0;
GLsizei indexCount=0; int width=1,height=1;
GLint depthVP=-1,viewProj=-1,viewMat=-1,lightVP=-1,lightDir=-1;
std::string error; bool ready=false;
using GenQ=void(*)(GLsizei,GLuint*);
using BeginQ=void(*)(GLenum,GLuint);
using EndQ=void(*)(GLenum);
using GetQ=void(*)(GLuint,GLenum,GLuint*);
using GetQ64=void(*)(GLuint,GLenum,uint64_t*);
GenQ genQ=nullptr;BeginQ beginQ=nullptr;EndQ endQ=nullptr;GetQ getQ=nullptr;GetQ64 getQ64=nullptr;
constexpr GLenum TIME_ELAPSED=0x88BF,GPU_DISJOINT=0x8FBB,RESULT_AVAILABLE=0x8867,RESULT=0x8866;
struct Query {GLuint id=0;bool pending=false;};
std::array<Query,16> queries{}; bool timer=false;
double gpuSum=0,cpuSum=0;int gpuCount=0,cpuCount=0; double lastReport=0;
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
 ready=false;error.clear();queries={};gpuSum=cpuSum=lastReport=0;gpuCount=cpuCount=0;
 if(d.size()<16||std::memcmp(d.data(),"CVM1",4)){error="invalid fixture header";return false;}
 uint32_t nv=read32(d.data()+4),ni=read32(d.data()+8);
 if(nv==0||ni==0||ni%3||nv>1000000||ni>3000000||16ull+48ull*nv+4ull*ni!=d.size()){error="invalid fixture size";return false;}
 for(uint32_t i=0;i<ni;i++)if(read32(d.data()+16+48ull*nv+4ull*i)>=nv){error="invalid index";return false;}
 GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);if(actual<2||samples<2){error="MSAA framebuffer unavailable";return false;}
 mainProgram=program(vertex,fragment);depthProgram=program(depthVertex,depthFragment);if(!mainProgram||!depthProgram)return false;
 indexCount=GLsizei(ni);
 glGenVertexArrays(1,&vao);glBindVertexArray(vao);
 glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,48ull*nv,d.data()+16,GL_STATIC_DRAW);
 glGenBuffers(1,&ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,4ull*ni,d.data()+16+48ull*nv,GL_STATIC_DRAW);
 for(GLuint i=0;i<3;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,i==2?4:3,GL_FLOAT,GL_FALSE,48,reinterpret_cast<void*>(uintptr_t(i*12)));}
 glGenTextures(1,&depthTex);glBindTexture(GL_TEXTURE_2D_ARRAY,depthTex);
 glTexStorage3D(GL_TEXTURE_2D_ARRAY,1,GL_DEPTH_COMPONENT24,SHADOW_SIZE,SHADOW_SIZE,4);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
 glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,depthTex,0,0);
 GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){error="shadow framebuffer incomplete";return false;}
 glBindFramebuffer(GL_FRAMEBUFFER,0);
 depthVP=glGetUniformLocation(depthProgram,"vp");viewProj=glGetUniformLocation(mainProgram,"vp");viewMat=glGetUniformLocation(mainProgram,"view");
 lightVP=glGetUniformLocation(mainProgram,"lightVP[0]");lightDir=glGetUniformLocation(mainProgram,"lightDir");
 glUseProgram(mainProgram);glUniform1i(glGetUniformLocation(mainProgram,"shadowMap"),0);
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
std::string frame(double t){
 if(!ready)return "not ready";
 auto started=std::chrono::steady_clock::now();
 Query* active=nullptr;
 if(timer){GLint disjoint=0;glGetIntegerv(GPU_DISJOINT,&disjoint);
  if(disjoint){gpuSum=0;gpuCount=0;}
  for(auto&q:queries){if(q.pending){GLuint available=0;getQ(q.id,RESULT_AVAILABLE,&available);
    if(available){uint64_t ns=0;getQ64(q.id,RESULT,&ns);if(!disjoint){gpuSum+=double(ns)/1e6;gpuCount++;}q.pending=false;}}
    if(!q.pending&&!active)active=&q;
  }
  if(active)beginQ(TIME_ELAPSED,active->id);
 }
 // Deterministic orbit: starts from the game's rear chase viewpoint.
 float a=float(t)*0.18f;V target{0,2.6f,0},eye{9*std::sin(a),6.6f,-9*std::cos(a)};
 M view=look(eye,target);float aspect=float(width)/std::max(1,height);
 M vp=mul(perspective(aspect),view);
 V forward=norm(target-eye),sun=norm({-0.384f,0.743f,0.548f});
 std::array<M,4> light{};constexpr float split[5]={.05f,10,20,50,100};
 glBindVertexArray(vao);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
 glUseProgram(depthProgram);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.0f);
 for(int i=0;i<4;i++){
   float near=split[i],far=split[i+1],half=(far-near)*.5f;
   V center=eye+forward*((far+near)*.5f);
   float h=far*std::tan(65.f*0.00872664626f);
   float radius=std::ceil(std::sqrt(half*half+h*h*(1+aspect*aspect)));
   light[i]=mul(ortho(radius,0,2*radius+150),look(center+sun*(radius+75),center));
   glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,depthTex,0,i);glClear(GL_DEPTH_BUFFER_BIT);
   glUniformMatrix4fv(depthVP,1,GL_FALSE,light[i].v);glDrawElements(GL_TRIANGLES,indexCount,GL_UNSIGNED_INT,nullptr);
 }
 glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,width,height);
 glClearColor(.58f,.75f,.86f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glUseProgram(mainProgram);glUniformMatrix4fv(viewProj,1,GL_FALSE,vp.v);glUniformMatrix4fv(viewMat,1,GL_FALSE,view.v);
 glUniformMatrix4fv(lightVP,4,GL_FALSE,light[0].v);glUniform3f(lightDir,sun.x,sun.y,sun.z);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,depthTex);glDrawElements(GL_TRIANGLES,indexCount,GL_UNSIGNED_INT,nullptr);
 if(active){endQ(TIME_ELAPSED);active->pending=true;}
 cpuSum+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();cpuCount++;
 static std::string report;
 if(t-lastReport>=1.8||report.empty()){
  char b[256];if(gpuCount)std::snprintf(b,sizeof b,"gpu_ms=%.3f gpu_samples=%d cpu_submit_ms=%.3f draws=5 triangles_per_pass=%d",gpuSum/gpuCount,gpuCount,cpuSum/std::max(1,cpuCount),indexCount/3);
  else std::snprintf(b,sizeof b,"gpu_ms=unavailable gpu_samples=0 cpu_submit_ms=%.3f draws=5 triangles_per_pass=%d",cpuSum/std::max(1,cpuCount),indexCount/3);
  report=b;gpuSum=cpuSum=0;gpuCount=cpuCount=0;lastReport=t;
 }
 return report;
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
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_renderprobe_ProbeActivity_draw(JNIEnv* env,jclass,jdouble t){return env->NewStringUTF(frame(t).c_str());}
