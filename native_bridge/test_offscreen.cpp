#include "offscreen.h"
#include "scene_packet.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>
#include <thread>
std::vector<uint8_t> load(const char* path){
 std::ifstream in(path,std::ios::binary);
 return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
std::vector<uint8_t> await_frame(cv_offscreen::Job& job,int w,int h,const char* expected){
 auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
 while(job.state()==1&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(10));
 std::cout<<job.message()<<std::endl;
 assert(job.state()==2);
 assert(job.message().find(expected)!=std::string::npos);
 auto pixels=job.take();assert(pixels.size()==size_t(w)*h*4);
 assert(job.take().empty());
 // At least one pixel differs from the clear color / first pixel.
 bool varied=false;
 for(size_t i=4;i<pixels.size();i+=4)if(std::memcmp(pixels.data(),pixels.data()+i,3)!=0){varied=true;break;}
 assert(varied);
 return pixels;
}
int main(int argc,char**argv){
 assert(argc==3);
 auto geometry=load(argv[1]),stream=load(argv[2]);
 assert(stream.size()>=2*cv_live::packetBytes);
 cv_live::Mailbox source;assert(source.begin(1));
 assert(source.submit(stream.data(),cv_live::packetBytes));
 cv_live::Frame pose;assert(source.read(pose));
 cv_offscreen::Job job;
 const std::array<float,6> camera{{0,6.6f,-9,0,2.6f,0}};
 assert(job.start(geometry,pose,320,180,camera,&source));
 await_frame(job,320,180,"context_reused=0 context_initializations=1");
 assert(source.submit(stream.data()+cv_live::packetBytes,cv_live::packetBytes));
 assert(source.read(pose));
 assert(job.start(geometry,pose,320,180,camera,&source,2));
 await_frame(job,320,180,"context_reused=1 context_initializations=1");
 assert(job.start(geometry,pose,352,198,camera,&source));
 await_frame(job,352,198,"context_reused=0 context_initializations=2");
 job.stop();assert(job.state()==0);
 // CVM5 adds immutable material attributes, preserving original geometry.
 cv_scene::Counts counts;assert(cv_scene::validate(geometry.data(),geometry.size(),counts));
 auto pbr=geometry;pbr[3]='5';
 for(uint32_t i=0;i<counts.vertices;i++){
  const float params[]={0.85f,0.f,0.5f};
  const auto* raw=reinterpret_cast<const uint8_t*>(params);pbr.insert(pbr.end(),raw,raw+sizeof(params));
 }
 assert(cv_scene::validate(pbr.data(),pbr.size(),counts));
 auto invalid=pbr;float bad=1.5f;std::memcpy(invalid.data()+invalid.size()-4,&bad,4);
 assert(!cv_scene::validate(invalid.data(),invalid.size(),counts));
 invalid=pbr;invalid.pop_back();assert(!cv_scene::validate(invalid.data(),invalid.size(),counts));
 assert(job.start(pbr,pose,320,180,camera,&source));
 const auto matte=await_frame(job,320,180,"context_reused=0 context_initializations=1");
 job.stop();
 auto polished=pbr;
 for(uint32_t i=0;i<counts.vertices;i++){
  const float params[]={0.23f,0.65f,0.8f};
  std::memcpy(polished.data()+geometry.size()+12ull*i,params,sizeof(params));
 }
 assert(job.start(polished,pose,320,180,camera,&source));
 const auto glossy=await_frame(job,320,180,"context_reused=0 context_initializations=1");
 assert(matte!=glossy);job.stop();
 std::cout<<"CVM5 material attributes, PBR shader, malformed material rejection: PASS\n";
 // Host context is current on this test thread; worker shares its texture.
 EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);assert(d!=EGL_NO_DISPLAY&&eglInitialize(d,nullptr,nullptr));
 assert(eglBindAPI(EGL_OPENGL_ES_API));
 EGLConfig cfg=nullptr;EGLint count=0;
 const EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_NONE};
 assert(eglChooseConfig(d,ca,&cfg,1,&count)&&count>0);
 const EGLint ctxa[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE},pa[]={EGL_WIDTH,1,EGL_HEIGHT,1,EGL_NONE};
 EGLContext host=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ctxa);
 EGLSurface surface=eglCreatePbufferSurface(d,cfg,pa);
 assert(host!=EGL_NO_CONTEXT&&surface!=EGL_NO_SURFACE&&eglMakeCurrent(d,surface,surface,host));
 assert(job.start(geometry,pose,320,180,camera,&source,1,reinterpret_cast<uintptr_t>(d),reinterpret_cast<uintptr_t>(host)));
 auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
 while(job.state()==1&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(10));
 std::cout<<job.message()<<std::endl;
 assert(job.state()==2&&job.message().find("readbacks=0")!=std::string::npos&&job.take().empty());
 GLuint id=job.texture();assert(id&&glIsTexture(id));
 assert(!job.start(geometry,pose,320,180,camera,&source));
 // Read only in CI to prove host-context visibility and actual pixel content.
 GLuint framebuffer=0;glGenFramebuffers(1,&framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,id,0);
 assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
 std::vector<uint8_t> pixels(320*180*4);glReadPixels(0,0,320,180,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
 bool varied=false;for(size_t i=4;i<pixels.size();i+=4)if(std::memcmp(pixels.data(),pixels.data()+i,3)!=0){varied=true;break;}
 assert(glGetError()==GL_NO_ERROR&&varied);
 glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteFramebuffers(1,&framebuffer);
 job.release_texture();job.stop();assert(!glIsTexture(id));
 assert(job.start(pbr,pose,320,180,camera,&source,1,reinterpret_cast<uintptr_t>(d),reinterpret_cast<uintptr_t>(host),true));
 auto next_texture=[&](){
  auto end=std::chrono::steady_clock::now()+std::chrono::seconds(30);
  GLuint next=0;
  while(!(next=job.acquire_stream_texture())&&std::chrono::steady_clock::now()<end){
   assert(job.state()==1);
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(next&&glIsTexture(next));return next;
 };
 GLuint current=next_texture();
 std::array<GLuint,3> used{};used[0]=current;
 auto read_texture=[&](GLuint tex){
  GLuint fb=0;glGenFramebuffers(1,&fb);glBindFramebuffer(GL_FRAMEBUFFER,fb);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
  std::vector<uint8_t> result(320*180*4);glReadPixels(0,0,320,180,GL_RGBA,GL_UNSIGNED_BYTE,result.data());
  assert(glGetError()==GL_NO_ERROR);glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteFramebuffers(1,&fb);return result;
 };
 const auto original=read_texture(current);
 // Hold the consumer lease while several newer frames are requested.
 for(int i=0;i<5;i++){
  auto moved=camera;moved[0]+=float(i+1);
  assert(job.update_camera(pose,moved));
  std::this_thread::sleep_for(std::chrono::milliseconds(70));
 }
 assert(read_texture(current)==original);
 GLuint next=next_texture();assert(next!=current);
 assert(read_texture(next)!=original);
 used[1]=next;current=next;
 for(int i=0;i<6;i++){
  auto moved=camera;moved[0]-=float(i+1);
  assert(job.update_camera(pose,moved));
  next=next_texture();assert(next!=current);
  current=next;
 }
 const auto stats=job.stream_stats();assert(stats[0]>=8&&stats[1]>1&&stats[3]==8&&stats[3]<=stats[1]&&job.take().empty());
 glFinish();job.stop();assert(job.state()==0);
 assert(!glIsTexture(used[0])&&!glIsTexture(used[1]));
 std::cout<<"Fenced shared GPU stream: immutable consumer lease, latest-frame selection, reuse and cleanup PASS; published="<<stats[0]<<" last_presented="<<stats[1]<<" dropped="<<stats[2]<<" distinct_acquired="<<stats[3]<<" blocked="<<stats[4]<<std::endl;
 eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
 eglDestroySurface(d,surface);eglDestroyContext(d,host);eglTerminate(d);
 std::cout<<"Shared GPU texture host visibility, no worker readback, lease and cleanup: PASS\n";
 std::cout<<"Offscreen GLES context reuse, batch, resize, release: PASS\n";
}
