#include "play_session.h"
#include "gles_renderer.h"
#include <EGL/egl.h>
#include <jni.h>
#include <android/log.h>
#include <chrono>
#include <thread>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <ctime>
#include <unistd.h>
namespace {
using Clock=std::chrono::steady_clock;
using namespace cv;
constexpr char tag[]="CVNative";
struct Metrics {
    std::optional<double> cpu;
    std::optional<std::uint64_t> rss;
    double last_cpu=-1;
    Clock::time_point last{};
    void sample(Clock::time_point now){
        timespec t{};
        const auto cores=sysconf(_SC_NPROCESSORS_ONLN);
        if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)==0&&cores>0){
            const double seconds=double(t.tv_sec)+double(t.tv_nsec)*1e-9;
            if(last_cpu>=0){
                const double elapsed=std::chrono::duration<double>(now-last).count();
                if(elapsed>0)cpu=std::clamp((seconds-last_cpu)*100/elapsed/double(cores),0.0,100.0);
            }
            last_cpu=seconds;
        }else cpu.reset();
        std::ifstream in("/proc/self/statm");
        std::uint64_t size=0,resident=0;
        const auto page=sysconf(_SC_PAGESIZE);
        if(page>0&&in>>size>>resident)rss=resident*static_cast<std::uint64_t>(page);
        else rss.reset();
        last=now;
    }
};
struct App {
    play::Session session;
    render::GlesRenderer renderer;
    diagnostics::Policy policy;
    diagnostics::Monitor monitor;
    Metrics metrics;
    Clock::time_point last{},report{},last_event{};
    bool started=false,swap_ok=false;
    explicit App(play::Session s,bool pre):session(std::move(s)),policy(diagnostics::defaults(pre?diagnostics::Channel::prerelease:diagnostics::Channel::release)){}
    void reset_clock(){
        started=false;session.resume();monitor.reset();metrics=Metrics{};report={};last_event={};
    }
};
App* get(jlong handle){return reinterpret_cast<App*>(static_cast<std::uintptr_t>(handle));}
jstring str(JNIEnv* env,const std::string& value){return env->NewStringUTF(value.c_str());}
void log(const std::string& s){__android_log_write(ANDROID_LOG_INFO,tag,s.c_str());}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_create(JNIEnv*,jclass,jboolean pre){
    try{
        auto s=cv::play::Session::create();
        if(!s)return 0;
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(new App(std::move(*s),pre==JNI_TRUE)));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_destroy(JNIEnv*,jclass,jlong handle){
    // UI calls only after GLSurfaceView's render thread has been paused.
    delete get(handle);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_surface(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        // GLSurfaceView supplies a newly created current context. Old GL
        // handles no longer belong to it; never delete them in the new context.
        a->renderer.abandon();a->reset_clock();
        auto mesh=cv::render::terrain_mesh(a->session.ground(),120);
        if(!mesh||!a->renderer.initialize()||!a->renderer.set_terrain(*mesh))
            return str(env,"ERROR: "+a->renderer.error());
        const auto display=eglGetCurrentDisplay();
        a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,a->policy.vsync?1:0)==EGL_TRUE;
        const auto* gpu=glGetString(GL_RENDERER);
        std::string msg="OK GLES3 GPU="+std::string(gpu?reinterpret_cast<const char*>(gpu):"N/A")+" fps_limit="+std::to_string(a->policy.fps_limit)+" swap_request="+(a->swap_ok?"accepted":"unavailable");
        log(msg);return str(env,msg);
    }catch(...){return str(env,"ERROR: surface setup");}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frame(JNIEnv* env,jclass,jlong handle,jint width,jint height,jfloat throttle,jfloat steer,jboolean brake,jfloat yaw,jfloat pitch,jfloat zoom,jboolean coil,jboolean reset,jboolean extended){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        if(reset==JNI_TRUE)a->reset_clock();
        if(width<=0||height<=0)return nullptr;
        if(a->started&&a->policy.fps_limit){
            const auto period=std::chrono::nanoseconds(1000000000/a->policy.fps_limit);
            std::this_thread::sleep_until(a->last+period);
        }
        const auto now=Clock::now();
        const auto elapsed=a->started?std::chrono::duration_cast<std::chrono::nanoseconds>(now-a->last):std::chrono::nanoseconds(0);
        a->last=now;a->started=true;
        const bool details=a->policy.extended_overlay||extended==JNI_TRUE;
        a->session.camera.orbit(yaw,pitch);a->session.camera.zoom(zoom);
        a->session.spring_style=coil==JNI_TRUE?cv::render::SpringStyle::coil:cv::render::SpringStyle::simple;
        auto frame=a->session.advance(elapsed,{throttle,steer,brake==JNI_TRUE});
        auto matrix=a->session.camera.matrix(double(width)/height);
        if(!frame||!matrix)return str(env,"ERROR: simulation");
        auto stats=a->renderer.render(frame->batches,*matrix,width,height);
        if(!stats)return str(env,"ERROR: "+a->renderer.error());
        const double submit_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(details&&(a->metrics.last==Clock::time_point{}||now-a->metrics.last>=std::chrono::seconds(1)))a->metrics.sample(now);
        if(elapsed.count()>0){
            cv::diagnostics::Frame f;
            f.ms=std::chrono::duration<double,std::milli>(elapsed).count();
            if(details){f.cpu_ms=submit_ms;f.cpu_percent=a->metrics.cpu;f.resident_bytes=a->metrics.rss;}
            f.physics_ticks=frame->ticks;f.dropped_ticks=frame->dropped;
            const auto e=a->monitor.record(f);
            if(a->policy.stutter_log&&e&&(e->stutter||e->physics_overrun)&&
               (a->last_event==Clock::time_point{}||now-a->last_event>=std::chrono::seconds(1))){
                a->last_event=now;
                log("lag frame_ms="+std::to_string(f.ms)+" dropped="+std::to_string(f.dropped_ticks)+" freeze="+std::to_string(e->freeze));
            }
        }
        if(a->report!=Clock::time_point{}&&now-a->report<std::chrono::seconds(1))return nullptr;
        a->report=now;
        const auto s=a->monitor.snapshot();
        std::ostringstream out;out<<std::fixed<<std::setprecision(1)<<"FPS "<<s.fps;
        if(details){
            out<<" | 1% "<<s.low1<<" | 0.1% "<<s.low01<<" | n="<<s.count
               <<"\nCPU process/cores ";
            if(a->metrics.cpu)out<<*a->metrics.cpu<<"%";else out<<"N/A";
            out<<" | GPU N/A | RSS ";
            if(a->metrics.rss)out<<double(*a->metrics.rss)/(1024*1024)<<" MiB";else out<<"N/A";
            out<<"\nCPU submit "<<submit_ms<<" ms | GPU time N/A | max "<<s.max_ms
               <<" ms | stalls "<<s.stutters<<" | dropped "<<s.dropped_ticks
               <<"\nDraws "<<stats->draws<<" | tris "<<stats->triangles<<" | bodies "<<a->session.vehicle().world().body_count()
               <<" | spring "<<(coil==JNI_TRUE?"coil":"simple")<<" | cap "<<a->policy.fps_limit<<" | swap request "<<(a->swap_ok?"OK":"N/A");
        }
        if(a->policy.extended_log||extended==JNI_TRUE)log(out.str());
        return str(env,out.str());
    }catch(...){return str(env,"ERROR: frame exception");}
}
