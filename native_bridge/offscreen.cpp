#include "offscreen.h"
// Same renderer as standalone probe, isolated state in this translation unit.
#define CV_EMBEDDED_RENDERER
#include "renderer.cpp"
namespace cv_offscreen {
namespace {
std::mutex contextMutex;
struct Context {
 EGLDisplay display=EGL_NO_DISPLAY;
 EGLContext context=EGL_NO_CONTEXT;
 EGLSurface surface=EGL_NO_SURFACE;
 ~Context(){
  if(display!=EGL_NO_DISPLAY){
   if(context!=EGL_NO_CONTEXT&&eglGetCurrentContext()==context)
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
   if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
   if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
   // Default display is shared with Godot: never eglTerminate here.
  }
  eglReleaseThread();
 }
 bool open(int w,int h,int& samples,std::string& msg){
  display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr)||!eglBindAPI(EGL_OPENGL_ES_API)){msg="EGL initialization failed";return false;}
  const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
   EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,
   EGL_DEPTH_SIZE,24,EGL_SAMPLE_BUFFERS,1,EGL_SAMPLES,2,EGL_NONE};
  EGLint count=0;
  if(!eglChooseConfig(display,attrs,nullptr,0,&count)||count<1){msg="No GLES3 MSAA pbuffer config";return false;}
  std::vector<EGLConfig> configs(size_t(count),nullptr);
  if(!eglChooseConfig(display,attrs,configs.data(),count,&count)){msg="EGL config enumeration failed";return false;}
  EGLConfig config=nullptr;int best=1000000;
  for(int i=0;i<count;i++){
   EGLint s=0,d=0,maxW=0,maxH=0,maxP=0;
   eglGetConfigAttrib(display,configs[i],EGL_SAMPLES,&s);
   eglGetConfigAttrib(display,configs[i],EGL_DEPTH_SIZE,&d);
   eglGetConfigAttrib(display,configs[i],EGL_MAX_PBUFFER_WIDTH,&maxW);
   eglGetConfigAttrib(display,configs[i],EGL_MAX_PBUFFER_HEIGHT,&maxH);
   eglGetConfigAttrib(display,configs[i],EGL_MAX_PBUFFER_PIXELS,&maxP);
   if(s<2||d<24||maxW<w||maxH<h||(maxP>0&&int64_t(w)*h>maxP))continue;
   const int score=s*1000+d;
   if(score<best){best=score;config=configs[i];samples=s;}
  }
  if(!config){msg="Requested full-size MSAA pbuffer unavailable";return false;}
  const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
  context=eglCreateContext(display,config,EGL_NO_CONTEXT,ca);
  const EGLint pa[]={EGL_WIDTH,w,EGL_HEIGHT,h,EGL_NONE};
  surface=eglCreatePbufferSurface(display,config,pa);
  if(context==EGL_NO_CONTEXT||surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context)){msg="Isolated EGL context creation failed";return false;}
  EGLint actualW=0,actualH=0;
  eglQuerySurface(display,surface,EGL_WIDTH,&actualW);
  eglQuerySurface(display,surface,EGL_HEIGHT,&actualH);
  if(actualW!=w||actualH!=h){msg="Unexpected EGL surface size";return false;}
  return true;
 }
};
}
bool Job::start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera){
 if(state()==1||geometry.empty()||w<2||h<2||int64_t(w)*h>4000000)return false;
 for(float v:camera)if(!std::isfinite(v))return false;
 const V eye{camera[0],camera[1],camera[2]},target{camera[3],camera[4],camera[5]};
 if(dot(eye-target,eye-target)<1e-4f)return false;
 if(worker_.joinable())worker_.join();
 pixels_.clear();message_.clear();state_.store(1,std::memory_order_release);
 worker_=std::thread([this,geometry,pose,w,h,camera]{
  std::unique_lock<std::mutex> lock(contextMutex);
  std::string msg;
  std::vector<uint8_t> output;
  bool ok=false;
  const auto started=std::chrono::steady_clock::now();
  {
   Context context;
   int samples=0;
   if(context.open(w,h,samples,msg)){
    width=w;height=h;
    if(!setup(geometry,samples,false))msg=error;
    else{
     const V viewCamera[2]={{camera[0],camera[1],camera[2]},{camera[3],camera[4],camera[5]}};
     const auto result=frame(0,8,false,false,false,&pose,viewCamera);
     if(!result.empty())msg=result;
     else{
      output.resize(size_t(w)*h*4);
      glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
      const GLenum glError=glGetError();
      if(glError!=GL_NO_ERROR){char b[96];std::snprintf(b,sizeof b,"GLES readback failed 0x%x",unsigned(glError));msg=b;}
      else{
       ok=true;
       const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
       char b[256];std::snprintf(b,sizeof b,"GLES3 %dx%d MSAA=%d shadows=4x2048 sequence=%u diagnostic_ms=%.2f",w,h,samples,pose.sequence,elapsed);msg=b;
      }
     }
    }
   }
   ready=false;
  }
  if(ok)pixels_=std::move(output);
  message_=std::move(msg);
  state_.store(ok?2:3,std::memory_order_release);
 });
 return true;
}
}
