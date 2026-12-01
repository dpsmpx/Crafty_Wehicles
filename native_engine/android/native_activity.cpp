#include "play_session.h"
#include "gles_renderer.h"
#include "gpu_timer.h"
#include "diagnostic_journal.h"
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
    render::GpuTimer gpu;
    diagnostics::Journal journal;
    bool pre;
    int cap=-1,swap=-1;
    diagnostics::Policy policy;
    diagnostics::Monitor monitor;
    Metrics metrics;
    Clock::time_point last{},report{},last_event{};
    bool started=false,swap_ok=false;
    unsigned interval_frames=0;
    double interval_ms=0,peak_fps=0;
    int last_width=0,last_height=0;
    explicit App(play::Session s,bool prerelease):session(std::move(s)),pre(prerelease),policy(diagnostics::defaults(pre?diagnostics::Channel::prerelease:diagnostics::Channel::release)){}
    void reset_clock(){
        started=false;session.resume();monitor.reset();gpu.reset_samples();metrics=Metrics{};report={};last_event={};
        interval_frames=0;interval_ms=peak_fps=0;
    }
};
App* get(jlong handle){return reinterpret_cast<App*>(static_cast<std::uintptr_t>(handle));}
jstring str(JNIEnv* env,const std::string& value){return env->NewStringUTF(value.c_str());}
void log(App& app,const std::string& s){
    const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
    app.journal.append("mono_ms="+std::to_string(ms)+" "+s);
    __android_log_write(ANDROID_LOG_INFO,tag,s.c_str());
}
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
        a->renderer.abandon();a->gpu.abandon();a->reset_clock();a->cap=-1;a->swap=-1;
        auto mesh=cv::render::terrain_mesh(a->session.ground(),120);
        if(!mesh||!a->renderer.initialize()||!a->renderer.set_terrain(*mesh))
            return str(env,"ERROR: "+a->renderer.error());
        a->gpu.initialize();
        const auto display=eglGetCurrentDisplay();
        a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,a->policy.vsync?1:0)==EGL_TRUE;
        const auto* gpu=glGetString(GL_RENDERER);
        std::string msg="OK GLES3 GPU="+std::string(gpu?reinterpret_cast<const char*>(gpu):"N/A")+" fps_limit="+std::to_string(a->policy.fps_limit)+" swap_request="+(a->swap_ok?"accepted":"unavailable");
        msg+=" gpu_timer="+std::string(a->gpu.supported()?"supported":"N/A");
        log(*a,msg);return str(env,msg);
    }catch(...){return str(env,"ERROR: surface setup");}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frame(JNIEnv* env,jclass,jlong handle,jint width,jint height,jfloat throttle,jfloat steer,jboolean brake,jfloat yaw,jfloat pitch,jfloat zoom,jboolean coil,jboolean reset,jboolean extended,jint fps_cap,jboolean vsync){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        if(reset==JNI_TRUE)a->reset_clock();
        const int cap=diagnostics::valid_fps_cap(fps_cap)?fps_cap:static_cast<int>(a->policy.fps_limit);
        const int swap=vsync==JNI_TRUE?1:0;
        if(a->cap!=cap||a->swap!=swap){
            a->cap=cap;a->swap=swap;a->reset_clock();
            const auto display=eglGetCurrentDisplay();
            a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,swap)==EGL_TRUE;
            log(*a,"settings cap="+std::to_string(cap)+" vsync_request="+std::to_string(swap)+" accepted="+std::to_string(a->swap_ok));
        }
        if(width<=0||height<=0)return nullptr;
        if(width!=a->last_width||height!=a->last_height){
            a->last_width=width;a->last_height=height;
            log(*a,"viewport="+std::to_string(width)+"x"+std::to_string(height));
        }
        if(a->started&&a->cap>0){
            const auto period=std::chrono::nanoseconds(1000000000/a->cap);
            std::this_thread::sleep_until(a->last+period);
        }
        const auto now=Clock::now();
        const auto elapsed=a->started?std::chrono::duration_cast<std::chrono::nanoseconds>(now-a->last):std::chrono::nanoseconds(0);
        a->last=now;a->started=true;
        const bool details=extended==JNI_TRUE;
        a->session.camera.orbit(yaw,pitch);a->session.camera.zoom(zoom);
        a->session.spring_style=coil==JNI_TRUE?cv::render::SpringStyle::coil:cv::render::SpringStyle::simple;
        auto frame=a->session.advance(elapsed,{throttle,steer,brake==JNI_TRUE});
        auto matrix=a->session.camera.matrix(double(width)/height);
        if(!frame||!matrix)return str(env,"ERROR: simulation");
        if(details)a->gpu.begin();
        auto stats=a->renderer.render(frame->batches,*matrix,width,height);
        a->gpu.end();
        if(!details)a->gpu.reset_samples();
        if(!stats)return str(env,"ERROR: "+a->renderer.error());
        const double submit_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(details&&(a->metrics.last==Clock::time_point{}||now-a->metrics.last>=std::chrono::seconds(1)))a->metrics.sample(now);
        if(elapsed.count()>0){
            cv::diagnostics::Frame f;
            f.ms=std::chrono::duration<double,std::milli>(elapsed).count();
            ++a->interval_frames;a->interval_ms+=f.ms;
            if(details){f.cpu_ms=submit_ms;f.cpu_percent=a->metrics.cpu;f.resident_bytes=a->metrics.rss;f.gpu_ms=a->gpu.latest();}
            f.physics_ticks=frame->ticks;f.dropped_ticks=frame->dropped;
            const auto e=a->monitor.record(f);
            if(details&&e&&(e->stutter||e->physics_overrun)&&
               (a->last_event==Clock::time_point{}||now-a->last_event>=std::chrono::seconds(1))){
                a->last_event=now;
                log(*a,"lag frame_ms="+std::to_string(f.ms)+" dropped="+std::to_string(f.dropped_ticks)+" freeze="+std::to_string(e->freeze));
            }
        }
        if(a->interval_ms<1000)return nullptr;
        const double current=1000.0*a->interval_frames/a->interval_ms;
        a->peak_fps=std::max(a->peak_fps,current);
        a->interval_frames=0;a->interval_ms=0;
        const auto s=a->monitor.snapshot();
        std::ostringstream out;out<<std::fixed<<std::setprecision(1)<<"FPS "<<current;
        if(details){
            out<<"\nAvg "<<s.fps<<" | peak "<<a->peak_fps<<" | 1% "<<s.low1<<" | 0.1% "<<s.low01
               <<"\nCPU ";
            if(a->metrics.cpu)out<<*a->metrics.cpu<<"%";else out<<"N/A";
            out<<" | GPU N/A | RSS ";
            if(a->metrics.rss)out<<double(*a->metrics.rss)/(1024*1024)<<" MiB";else out<<"N/A";
            out<<"\nCPU submit "<<submit_ms<<" ms | GPU draw ";
            if(auto gpu=a->gpu.latest())out<<*gpu<<" ms";else out<<"N/A";
            out<<" | max "<<s.max_ms
               <<" ms | late "<<s.over_budget<<" | stalls "<<s.stutters<<" | freezes "<<s.freezes<<" | dropped "<<s.dropped_ticks
               <<"\nDraws "<<stats->draws<<" | tris "<<stats->triangles<<" | bodies "<<a->session.vehicle().world().body_count()
               <<" | spring "<<(coil==JNI_TRUE?"coil":"simple")<<" | cap "<<a->cap<<" | swap request "<<(a->swap_ok?"OK":"N/A");
        }
        if(details)log(*a,out.str());
        return str(env,out.str());
    }catch(...){return str(env,"ERROR: frame exception");}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportJournal(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);
    try{return str(env,a?a->journal.snapshot():"No session");}catch(...){return str(env,"ERROR: journal export");}
}
