#include "offscreen.h"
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
void await_frame(cv_offscreen::Job& job,int w,int h,const char* expected){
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
 eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
 eglDestroySurface(d,surface);eglDestroyContext(d,host);eglTerminate(d);
 std::cout<<"Shared GPU texture host visibility, no worker readback, lease and cleanup: PASS\n";
 std::cout<<"Offscreen GLES context reuse, batch, resize, release: PASS\n";
}
