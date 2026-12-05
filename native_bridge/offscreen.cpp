#include "offscreen.h"
#include <memory>
#include <cstdio>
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
 GLuint msFbo=0,resolveFbo=0,color=0,depth=0,resolved=0;
 std::array<GLuint,2> extra{};
 int samples=0;
 bool rendererOwned=false;
 ~Context(){
  if(display!=EGL_NO_DISPLAY){
   if(context!=EGL_NO_CONTEXT&&eglGetCurrentContext()==context){
    if(rendererOwned)destroyRenderer();
    glDeleteFramebuffers(1,&msFbo);glDeleteFramebuffers(1,&resolveFbo);
    glDeleteRenderbuffers(1,&color);glDeleteRenderbuffers(1,&depth);glDeleteTextures(1,&resolved);glDeleteTextures(2,extra.data());
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
   }
   if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
   if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
   // Default display is shared with Godot: never eglTerminate here.
  }
  eglReleaseThread();
 }
 bool open(int w,int h,int& actualSamples,std::string& msg,uintptr_t shareDisplay,uintptr_t shareContext){
  display=shareDisplay?reinterpret_cast<EGLDisplay>(shareDisplay):eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr)||!eglBindAPI(EGL_OPENGL_ES_API)){msg="EGL initialization failed";return false;}
  // EGL provides only the context; multisampling belongs to explicit GLES FBOs.
  const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
   EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,
   EGL_SAMPLE_BUFFERS,0,EGL_SAMPLES,0,EGL_NONE};
  EGLint count=0;EGLConfig config=nullptr;
  if(!eglChooseConfig(display,attrs,&config,1,&count)||count<1){msg="No GLES3 pbuffer config";return false;}
  const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
  context=eglCreateContext(display,config,shareContext?reinterpret_cast<EGLContext>(shareContext):EGL_NO_CONTEXT,ca);
  const EGLint pa[]={EGL_WIDTH,1,EGL_HEIGHT,1,EGL_NONE};
  surface=eglCreatePbufferSurface(display,config,pa);
  if(context==EGL_NO_CONTEXT||surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context)){msg="Isolated EGL context creation failed";return false;}
  std::fprintf(stderr,"[CV EGL] context current: %s / %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));std::fflush(stderr);
  GLint maxSize=0;glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&maxSize);
  if(w>maxSize||h>maxSize){msg="Full-size renderbuffer unsupported";return false;}
  auto supported=[](GLenum format){
   GLint n=0;glGetInternalformativ(GL_RENDERBUFFER,format,GL_NUM_SAMPLE_COUNTS,1,&n);
   std::vector<GLint> values(size_t(std::max(0,n)));
   if(n>0)glGetInternalformativ(GL_RENDERBUFFER,format,GL_SAMPLES,n,values.data());
   return values;
  };
  auto colors=supported(GL_RGBA8),depths=supported(GL_DEPTH_COMPONENT24);
  for(int s:colors)if(s>=2&&std::find(depths.begin(),depths.end(),s)!=depths.end()&&(!samples||s<samples))samples=s;
  if(samples<2){msg="No shared >=2x MSAA color/depth24 sample count";return false;}
  glGenFramebuffers(1,&msFbo);glBindFramebuffer(GL_FRAMEBUFFER,msFbo);
  glGenRenderbuffers(1,&color);glBindRenderbuffer(GL_RENDERBUFFER,color);
  glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_RGBA8,w,h);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,color);
  glGenRenderbuffers(1,&depth);glBindRenderbuffer(GL_RENDERBUFFER,depth);
  glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_DEPTH_COMPONENT24,w,h);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
  if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){msg="MSAA framebuffer incomplete";return false;}
  GLint actual=0;glGetIntegerv(GL_SAMPLES,&actual);
  if(actual<2){msg="Actual MSAA unavailable";return false;}
  actualSamples=actual;
  glGenFramebuffers(1,&resolveFbo);glBindFramebuffer(GL_FRAMEBUFFER,resolveFbo);
  glGenTextures(1,&resolved);glBindTexture(GL_TEXTURE_2D,resolved);
  glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,resolved,0);
  if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE||glGetError()!=GL_NO_ERROR){msg="Resolve framebuffer incomplete";return false;}
  std::fprintf(stderr,"[CV EGL] explicit MSAA target %dx%d samples=%d\n",w,h,actualSamples);std::fflush(stderr);
  return true;
 }
 bool prepare_ring(int w,int h){
  if(extra[0]&&extra[1])return true;
  glGenTextures(2,extra.data());
  for(auto id:extra){glBindTexture(GL_TEXTURE_2D,id);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);}
  return extra[0]&&extra[1]&&glGetError()==GL_NO_ERROR;
 }
 bool resolve(int w,int h,GLuint target=0){
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,resolveFbo);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target?target:resolved,0);
  glBindFramebuffer(GL_READ_FRAMEBUFFER,msFbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,resolveFbo);
  glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER,resolveFbo);
  return glGetError()==GL_NO_ERROR;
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
 stopping_=false;streaming_=false;cameraDirty_=false;state_=0;texture_=0;pixels_.clear();message_.clear();
}
bool Job::start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera,cv_live::Mailbox* source,int frames,uintptr_t shareDisplay,uintptr_t shareContext,bool stream){
 if((stream&&!shareContext)||bool(shareDisplay)!=bool(shareContext)||geometry.empty()||w<2||h<2||int64_t(w)*h>4000000||frames<1||frames>30)return false;
 for(float v:camera)if(!std::isfinite(v))return false;
 const V eye{camera[0],camera[1],camera[2]},target{camera[3],camera[4],camera[5]};
 if(dot(eye-target,eye-target)<1e-4f)return false;
 std::lock_guard<std::mutex> lock(mutex_);
 if(state_==1||stopping_||texture_)return false;
 request_={pose,w,h,frames,camera,shareDisplay,shareContext,stream};pending_=true;
 streaming_=stream;cameraPose_=pose;camera_=camera;cameraDirty_=stream;
 pixels_.clear();message_.clear();state_=1;
 if(!worker_.joinable())worker_=std::thread(&Job::run,this,geometry,source);
 wake_.notify_one();
 return true;
}
bool Job::update_camera(const cv_live::Frame& pose,const std::array<float,6>& camera){
 for(float v:camera)if(!std::isfinite(v))return false;
 const V eye{camera[0],camera[1],camera[2]},target{camera[3],camera[4],camera[5]};
 if(dot(eye-target,eye-target)<1e-4f)return false;
 std::lock_guard<std::mutex> lock(mutex_);
 if(!streaming_||state_!=1||stopping_||pose.generation!=request_.pose.generation)return false;
 cameraPose_=pose;camera_=camera;cameraDirty_=true;wake_.notify_one();return true;
}
void Job::run(std::vector<uint8_t> geometry,cv_live::Mailbox* source){
 // The renderer implementation has translation-unit global GL state.
 // Do not wait behind another bridge instance holding its context idle.
 std::unique_lock<std::mutex> owner(contextMutex,std::try_to_lock);
 std::unique_ptr<Context> context;
 int currentW=0,currentH=0,samples=0,initializations=0;
 uint32_t contextGeneration=0;
 uintptr_t activeDisplay=0,activeShare=0;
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
  uint32_t endSequence=req.pose.sequence,texture=0;
  if(!owner.owns_lock())msg="Another native context is active";
  else{
   reused=context&&currentW==req.w&&currentH==req.h&&contextGeneration==req.pose.generation&&activeDisplay==req.shareDisplay&&activeShare==req.shareContext;
   if(!reused){
    ready=false;context.reset();
    auto t=std::chrono::steady_clock::now();
    context=std::make_unique<Context>();
    if(context->open(req.w,req.h,samples,msg,req.shareDisplay,req.shareContext)){
     context->rendererOwned=true;
     width=req.w;height=req.h;
     std::fprintf(stderr,"[CV EGL] renderer setup begin\n");std::fflush(stderr);
     if(!setup(geometry,samples,false,context->msFbo))msg=error.empty()?"renderer setup failed":error;
     else{currentW=req.w;currentH=req.h;contextGeneration=req.pose.generation;activeDisplay=req.shareDisplay;activeShare=req.shareContext;initializations++;std::fprintf(stderr,"[CV EGL] renderer setup complete\n");std::fflush(stderr);}
    }
    setupMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    if(!msg.empty()){ready=false;context.reset();}
   }
   if(context&&ready&&req.stream){
    if(!context->prepare_ring(req.w,req.h)){msg="GPU ring allocation failed";}
    else{
     ring_.initialize({context->resolved,context->extra[0],context->extra[1]});
     for(;;){
      cv_live::Frame pose;std::array<float,6> cam{};
      {
       std::unique_lock<std::mutex> lock(mutex_);
       wake_.wait(lock,[this]{return stopping_||cameraDirty_;});
       if(stopping_)break;
       pose=cameraPose_;cam=camera_;cameraDirty_=false;
      }
      GLuint slot=ring_.acquire_write();
      if(!slot)continue; // bounded backpressure: drop this request
      const V viewCamera[2]={{cam[0],cam[1],cam[2]},{cam[3],cam[4],cam[5]}};
      msg=frame(0,8,false,false,false,&pose,viewCamera,context->msFbo);
      if(!msg.empty()||!context->resolve(req.w,req.h,slot)||!ring_.publish(slot)){msg="GPU stream draw/resolve/fence failed";break;}
     }
    }
    // Keep textures alive on error until the host detaches and stops.
    {std::unique_lock<std::mutex> lock(mutex_);if(!stopping_){message_=msg;state_=3;wake_.wait(lock,[this]{return stopping_;});}}
    glFinish();ring_.reset();break;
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
     if(i==0){std::fprintf(stderr,"[CV EGL] frame begin\n");std::fflush(stderr);}
     msg=frame(0,8,false,false,false,&pose,camera,context->msFbo);
     if(!msg.empty())break;
     if(!context->resolve(req.w,req.h)){msg="MSAA GPU resolve failed";break;}
     drawn++;endSequence=pose.sequence;
    }
    std::fprintf(stderr,"[CV EGL] batch submitted frames=%d\n",drawn);std::fflush(stderr);
    glFinish(); // measure completion of the batch, not merely CPU submission
    renderMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    GLenum e=glGetError();
    if(drawn==req.frames&&msg.empty()&&e==GL_NO_ERROR){
     if(req.shareContext){texture=context->resolved;}
     else{
     const auto readStart=std::chrono::steady_clock::now();
     output.resize(size_t(req.w)*req.h*4);
     std::fprintf(stderr,"[CV EGL] resolved readback begin\n");std::fflush(stderr);
     glBindFramebuffer(GL_FRAMEBUFFER,context->resolveFbo);
     glReadPixels(0,0,req.w,req.h,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
     e=glGetError();
     readbackMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-readStart).count();
     }
     if(e==GL_NO_ERROR){
      ok=true;char info[512];
      std::snprintf(info,sizeof info,"GLES3 %dx%d MSAA=%d shadows=4x2048 frames=%d sequence=%u..%u context_reused=%d context_initializations=%d setup_ms=%.3f render_batch_ms=%.3f completed_fps=%.2f readback_ms=%.3f readbacks=%d shared_texture=%u",req.w,req.h,samples,drawn,req.pose.sequence,endSequence,int(reused),initializations,setupMs,renderMs,1000.0*drawn/std::max(renderMs,0.001),readbackMs,req.shareContext?0:1,texture);
      msg=info;
     }
    }
    if(!ok){if(msg.empty()){char info[96];std::snprintf(info,sizeof info,"GLES batch interrupted or failed 0x%x",unsigned(e));msg=info;}ready=false;context.reset();}
   }
  }
  {
   std::lock_guard<std::mutex> lock(mutex_);
   if(stopping_)break;
   if(req.stream)streaming_=false;
   if(ok){pixels_=std::move(output);texture_=texture;}
   message_=std::move(msg);state_=ok?2:3;
  }
 }
 if(owner.owns_lock()){ready=false;context.reset();}
}
}
