#include "offscreen.h"
#include <memory>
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
void Job::stop(){
 {
  std::lock_guard<std::mutex> lock(mutex_);
  stopping_=true;pending_=false;
 }
 wake_.notify_one();
 if(worker_.joinable())worker_.join();
 std::lock_guard<std::mutex> lock(mutex_);
 stopping_=false;state_=0;pixels_.clear();message_.clear();
}
bool Job::start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera,cv_live::Mailbox* source,int frames){
 if(geometry.empty()||w<2||h<2||int64_t(w)*h>4000000||frames<1||frames>30)return false;
 for(float v:camera)if(!std::isfinite(v))return false;
 const V eye{camera[0],camera[1],camera[2]},target{camera[3],camera[4],camera[5]};
 if(dot(eye-target,eye-target)<1e-4f)return false;
 std::lock_guard<std::mutex> lock(mutex_);
 if(state_==1||stopping_)return false;
 request_={pose,w,h,frames,camera};pending_=true;
 pixels_.clear();message_.clear();state_=1;
 if(!worker_.joinable())worker_=std::thread(&Job::run,this,geometry,source);
 wake_.notify_one();
 return true;
}
void Job::run(std::vector<uint8_t> geometry,cv_live::Mailbox* source){
 // The renderer implementation has translation-unit global GL state.
 // Do not wait behind another bridge instance holding its context idle.
 std::unique_lock<std::mutex> owner(contextMutex,std::try_to_lock);
 std::unique_ptr<Context> context;
 int currentW=0,currentH=0,samples=0,initializations=0;
 uint32_t contextGeneration=0;
 for(;;){
  Request req;
  {
   std::unique_lock<std::mutex> lock(mutex_);
   wake_.wait(lock,[this]{return stopping_||pending_;});
   if(stopping_)break;
   req=request_;pending_=false;
  }
  std::string msg;
  std::vector<uint8_t> output;
  bool ok=false,reused=false;
  double setupMs=0,renderMs=0,readbackMs=0;
  uint32_t endSequence=req.pose.sequence;
  if(!owner.owns_lock())msg="Another native context is active";
  else{
   reused=context&&currentW==req.w&&currentH==req.h&&contextGeneration==req.pose.generation;
   if(!reused){
    ready=false;context.reset();
    auto t=std::chrono::steady_clock::now();
    context=std::make_unique<Context>();
    if(context->open(req.w,req.h,samples,msg)){
     width=req.w;height=req.h;
     if(!setup(geometry,samples,false))msg=error;
     else{currentW=req.w;currentH=req.h;contextGeneration=req.pose.generation;initializations++;}
    }
    setupMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    if(!msg.empty()){ready=false;context.reset();}
   }
   if(context&&ready){
    const auto t=std::chrono::steady_clock::now();
    cv_live::Frame pose=req.pose;
    int drawn=0;
    for(int i=0;i<req.frames;i++){
     {std::lock_guard<std::mutex> lock(mutex_);if(stopping_)break;}
     // First frame is exactly the requested snapshot. Subsequent frames
     // may consume newer physics. Camera follows translation only in batch.
     cv_live::Frame newer;
     if(i>0&&source&&source->read(newer)&&newer.generation==pose.generation&&newer.sequence>=pose.sequence)pose=newer;
     const auto& original=req.pose.poses[1];
     const auto& current=pose.poses[1];
     const V shift{current[12]-original[12],current[13]-original[13],current[14]-original[14]};
     const V camera[2]={{req.camera[0]+shift.x,req.camera[1]+shift.y,req.camera[2]+shift.z},{req.camera[3]+shift.x,req.camera[4]+shift.y,req.camera[5]+shift.z}};
     msg=frame(0,8,false,false,false,&pose,camera);
     if(!msg.empty())break;
     drawn++;endSequence=pose.sequence;
    }
    glFinish(); // measure completion of the batch, not merely CPU submission
    renderMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    GLenum e=glGetError();
    if(drawn==req.frames&&msg.empty()&&e==GL_NO_ERROR){
     const auto readStart=std::chrono::steady_clock::now();
     output.resize(size_t(req.w)*req.h*4);
     glReadPixels(0,0,req.w,req.h,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
     e=glGetError();
     readbackMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-readStart).count();
     if(e==GL_NO_ERROR){
      ok=true;char info[512];
      std::snprintf(info,sizeof info,"GLES3 %dx%d MSAA=%d shadows=4x2048 frames=%d sequence=%u..%u context_reused=%d context_initializations=%d setup_ms=%.3f render_batch_ms=%.3f completed_fps=%.2f readback_ms=%.3f readbacks=1",req.w,req.h,samples,drawn,req.pose.sequence,endSequence,int(reused),initializations,setupMs,renderMs,1000.0*drawn/std::max(renderMs,0.001),readbackMs);
      msg=info;
     }
    }
    if(!ok){if(msg.empty()){char info[96];std::snprintf(info,sizeof info,"GLES batch interrupted or failed 0x%x",unsigned(e));msg=info;}ready=false;context.reset();}
   }
  }
  {
   std::lock_guard<std::mutex> lock(mutex_);
   if(stopping_)break;
   if(ok)pixels_=std::move(output);
   message_=std::move(msg);state_=ok?2:3;
  }
 }
 if(owner.owns_lock()){ready=false;context.reset();}
}
}
