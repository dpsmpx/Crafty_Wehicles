#include "workbench.h"
#include "career_mailbox.h"
#include "replay_recorder.h"
#include "replay_playback.h"
#include "audio_presentation.h"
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
    editor::Workbench session;
    career::ResultMailbox results;
    replay::Recorder recording;
    std::optional<replay::Playback> playback;
    Clock::time_point replay_frame_last{};
    bool replay_auto=false,lan_replay_auto=false,local_terminal_pending=false;
    replay::LanRoundCapture lan_round_capture;
    std::optional<std::uint64_t> lan_replay_tick;
    std::uint64_t lan_replay_terrain=0;
    play::AudioPresentation lan_replay_audio;
    std::optional<std::uint64_t> lan_replay_module_tick;
    static std::uint64_t replay_now(){return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count());}
    bool start_replay(bool automatic){
        const auto& lan=session.lan();
        if(!recording.start(replay_now(),automatic,session.ground()))return false;
        local_terminal_pending=false;lan_replay_tick.reset();lan_replay_audio.reset();lan_replay_module_tick.reset();
        if(lan){
            lan_replay_tick=lan->snapshot_tick();lan_replay_terrain=lan->terrain_generation();
            play::AudioFrame baseline;lan->replay_audio(lan_replay_audio,lan_replay_module_tick,baseline);
            if(lan->roster()&&lan->roster()->competition!=net::Competition::none&&lan->roster()->phase==net::MatchPhase::running)lan_round_capture.mark(lan->roster()->round);
        }
        return true;
    }
    void maybe_start_lan_replay(){
        const auto& lan=session.lan();
        if(session.editing()||!lan||!lan->roster()||lan->roster()->competition==net::Competition::none)return;
        const auto& r=*lan->roster();
        if(lan_round_capture.eligible(lan_replay_auto,lan->replay_ready(),r.phase==net::MatchPhase::running,recording.active()||recording.pending(),r.round))start_replay(true);
    }
    std::optional<replay::LocalObjective> local_objective()const{
        if(session.editing()||session.lan()||session.match())return std::nullopt;
        replay::LocalObjective o;double elapsed=0;
        if(const auto& combined=session.combined();combined&&combined->total()){
            o.kind=replay::LocalKind::combined;o.result=combined->result();o.completed=static_cast<std::uint32_t>(combined->completed());o.total=static_cast<std::uint32_t>(combined->total());elapsed=combined->elapsed();o.medal=combined->medal();
        }else if(const auto& training=session.training();training&&!training->targets().empty()){
            o.kind=replay::LocalKind::training;o.result=training->result()==play::TrainingResult::complete?maps::Result::success:training->result()==play::TrainingResult::timeout?maps::Result::timeout:training->result()==play::TrainingResult::failed?maps::Result::failed:maps::Result::running;
            o.completed=static_cast<std::uint32_t>(training->completed());o.total=static_cast<std::uint32_t>(training->targets().size());elapsed=training->elapsed();o.score=training->score();
        }else if(const auto& mission=session.mission();mission&&mission->total()){
            o.kind=session.convoy()?replay::LocalKind::convoy:mission->freight()?replay::LocalKind::freight:replay::LocalKind::engineering;o.result=mission->result();o.completed=static_cast<std::uint32_t>(mission->completed());o.total=static_cast<std::uint32_t>(mission->total());elapsed=mission->elapsed();o.medal=mission->medal();
        }else return std::nullopt;
        if(!std::isfinite(elapsed)||elapsed<0||elapsed>86400)return std::nullopt;
        o.elapsed_ticks=static_cast<std::uint64_t>(std::llround(elapsed*120));
        if(o.kind!=replay::LocalKind::training&&o.result==maps::Result::running&&session.mission()&&(!session.convoy()||!session.convoy()->repair_gate()))if(const auto* goal=session.mission()->active_goal()){
            const render::CargoMarker marker{goal->center.x,goal->center.z,goal->radius};if(render::valid_cargo_marker(marker))o.marker=marker;
        }
        return replay::valid_local(o)?std::optional<replay::LocalObjective>(o):std::nullopt;
    }
    std::optional<replay::AiMatch> ai_objective()const{
        if(session.editing()||session.lan()||!session.match())return std::nullopt;
        const auto& m=*session.match();const auto& stats=m.stats();
        static_assert(static_cast<unsigned>(play::MatchMode::race_circuit)==11&&static_cast<unsigned>(play::MatchResult::draw)==3);
        if(stats.ticks>72000)return std::nullopt;
        replay::AiMatch a;
        a.mode=static_cast<std::uint32_t>(m.mode());a.result=static_cast<std::uint32_t>(stats.result);a.ticks=static_cast<std::uint32_t>(stats.ticks);
        a.friendly=stats.friendly_alive;a.enemy=stats.enemy_alive;a.credits=stats.credits;a.services=stats.service_actions;
        a.layout=m.highland()?replay::ai_layout_highland:replay::ai_layout_standard;
        if(m.racing()){
            a.gates=m.race_gates();a.progress=m.racers()[0].checkpoints;a.opponent_progress=m.racers()[1].checkpoints;
            a.finish=m.racers()[0].finish_tick;a.opponent_finish=m.racers()[1].finish_tick;a.countdown=m.countdown();
        }
        if(m.capture_enabled()){a.first_score=m.capture_state().first;a.second_score=m.capture_state().second;a.occupancy=m.capture_state().occupancy;}
        if(m.objectives()){
            a.done=static_cast<std::uint32_t>(m.objective_done());a.total=static_cast<std::uint32_t>(m.objective_total());
            if(!a.result)if(const auto* goal=m.objectives()->active_goal()){
                const render::CargoMarker marker{goal->center.x,goal->center.z,goal->radius};if(render::valid_cargo_marker(marker))a.marker=marker;
            }
        }
        return replay::valid_ai(a)?std::optional<replay::AiMatch>(a):std::nullopt;
    }
    std::optional<replay::ConvoyDetail> convoy_detail(const replay::LocalObjective& objective,double alpha)const{
        if(!session.convoy())return std::nullopt;
        const auto& c=*session.convoy();using D=replay::ConvoyDetail;
        D d;
        d.flags=(c.route()?D::route:0u)|(c.recovery()?D::recovery:0u)|(c.supply_route()?D::supply:0u)|(c.supplied()?D::supplied:0u)|
            (c.maintenance()?D::maintenance:0u)|(c.maintenance_pending()?D::pending:0u)|(c.repair_gate()?D::repair_gate:0u)|
            (c.relay()?D::relay:0u)|(c.overhaul()?D::overhaul:0u)|(c.funded_repair()?D::funded:0u);
        d.selected=c.selected();d.credits=c.credits();d.services=c.services();d.switches=c.automatic_switches();
        d.service=c.service_order().value_or(0);d.staging=c.staging_order().value_or(0);d.relay_vehicle=c.relay_vehicle();d.cargo_owner=c.cargo_owner().value_or(0);
        for(const auto& [id,v]:c.arena().vehicles()){
            if(id<1||id>3)return std::nullopt;
            const auto i=id-1;d.states|=c.vehicle_status(id,v)<<(4*i);
            if(const auto target=c.waypoint(id))d.waypoints[i]=replay::ConvoyPoint{target->x,target->z};
            if(c.route()&&!c.recovery()&&!v.cab_operational()){
                if(const auto* body=c.arena().world().body(c.arena().recovery_body(id))){
                    const auto center=render::interpolated(*body,alpha).center;d.casualties[i]=replay::ConvoyPoint{center.x,center.z};
                }
            }
        }
        return replay::valid_convoy(d,objective)?std::optional<replay::ConvoyDetail>(d):std::nullopt;
    }
    void finish_automatic(){
        if(!local_terminal_pending&&!lan_replay_tick&&!session.lan()&&recording.active()&&recording.automatic()&&(results.captured(0)||results.captured(1)||results.captured(2)||results.captured(3)))recording.stop();
    }
    void collect_results(){
        if(session.editing()||session.lan())return;
        if(session.lesson_complete()){if(!results.captured(0))results.observe(session.command("lesson_record"));return;}
        const auto flags=session.game_ui_flags();
        if(flags&editor::Workbench::hud_lesson)return;
        if((flags&editor::Workbench::hud_match)&&!results.captured(1))results.observe(session.command("match_result"));
        if((flags&editor::Workbench::hud_mission)&&!results.captured(2))results.observe(session.command("mission_record"));
        if((flags&editor::Workbench::hud_training)&&!results.captured(3))results.observe(session.command("training_record"));
    }
    render::GlesRenderer renderer;
    // GL-thread-owned capacity recycled only after a frame is consumed.
    render::Batches frame_storage;
    render::GlesRenderer gallery_renderer;
    render::OrbitCamera gallery_camera;
    render::Batches gallery_batches;
    int gallery_index=-1,gallery_orientation=-1,gallery_health=-1,gallery_state=-2;
    bool gallery_detailed=false;
    render::GpuTimer gpu;
    diagnostics::Journal journal;
    std::string last_join_stage;
    bool pre;
    int cap=-1,swap=-1;
    diagnostics::Policy policy;
    diagnostics::Monitor monitor;
    Metrics metrics;
    Clock::time_point last{},report{},last_event{};
    bool started=false,swap_ok=false;
    unsigned interval_frames=0;
    unsigned audio_cues=0,audio_engine=0;
    play::AudioPresentation audio_presentation;
    unsigned audio_vehicle=0;
    std::optional<std::uint64_t> audio_module_tick;
    std::uint64_t audio_recoveries=0;
    double interval_ms=0,peak_fps=0,target_hz=0;
    Clock::time_point next_gpu_sample{};
    double perf_ms=0,perf_sim_ms=0,perf_submit_ms=0,perf_input_ms=0,perf_input_max=0;
    unsigned perf_frames=0,perf_ticks=0,perf_dropped=0,perf_inputs=0;
    void reset_perf(){perf_ms=perf_sim_ms=perf_submit_ms=perf_input_ms=perf_input_max=0;perf_frames=perf_ticks=perf_dropped=perf_inputs=0;}
    // Only allocated/recorded by the isolated benchmark session.
    bool bench_measure=false,bench_skip=false;
    std::vector<double> bench_times;
    double bench_ms=0,bench_cpu=0,bench_sim=0,bench_gpu=0,bench_max=0;
    std::uint64_t bench_components=0,bench_box_saved=0,bench_culled=0,bench_cylinder_lod=0,bench_upload_bytes=0,bench_reused_bytes=0,bench_triangles=0,bench_draws=0,bench_merged=0;
    std::uint64_t bench_frames=0,bench_ticks=0,bench_dropped=0,bench_over=0,bench_stalls=0,bench_gpu_count=0,bench_gpu_serial=0,bench_fallbacks=0;
    render::DrawStats bench_last{};
    diagnostics::WorldTickMetrics bench_world{};
    void begin_bench(){
        bench_times.clear();bench_times.reserve(8192);bench_measure=true;bench_skip=true;
        bench_world={};
        bench_ms=bench_cpu=bench_sim=bench_gpu=bench_max=0;
        bench_components=bench_box_saved=bench_culled=bench_cylinder_lod=bench_upload_bytes=bench_reused_bytes=bench_triangles=bench_draws=bench_merged=0;
        bench_frames=bench_ticks=bench_dropped=bench_over=bench_stalls=bench_gpu_count=bench_fallbacks=0;
        gpu.reset_samples();bench_gpu_serial=gpu.serial();next_gpu_sample={};
    }
    double display_hz=0;
    int last_vegetation=-1,last_width=0,last_height=0,last_scale=-1,last_render_width=0,last_render_height=0;
    bool last_linear=false,last_material=false,last_coil=false,last_scale_fallback=false,last_fxaa=false,last_texture=false,last_models=false;
    int last_brightness=100,last_effective_brightness=100,last_samples=-1,last_effective_samples=0;
    bool last_msaa_fallback=false;
    bool last_effective_fxaa=false,last_effective_texture=false,last_post_fallback=false;
    std::uint64_t uploaded_terrain=0;
    explicit App(editor::Workbench s,bool prerelease):session(std::move(s)),pre(prerelease),policy(diagnostics::defaults(pre?diagnostics::Channel::prerelease:diagnostics::Channel::release)){}
    void reset_clock(){
        started=false;session.resume();monitor.reset();gpu.reset_samples();metrics=Metrics{};report={};last_event={};
        reset_perf();next_gpu_sample={};
        interval_frames=0;interval_ms=peak_fps=0;audio_cues=audio_engine=0;audio_presentation.reset();audio_vehicle=0;audio_module_tick.reset();audio_recoveries=0;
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
        auto s=cv::editor::Workbench::create();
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
        a->renderer.abandon();a->gallery_renderer.abandon();a->gallery_index=-1;a->gpu.abandon();a->reset_clock();a->cap=-1;a->swap=-1;a->last_scale=-1;a->last_render_width=a->last_render_height=0;
        if(!a->renderer.initialize()||!a->renderer.set_terrain(a->playback?a->playback->ground():a->session.ground(),120))
            return str(env,"ERROR: "+a->renderer.error());
        a->uploaded_terrain=a->playback?UINT64_MAX:a->session.terrain_revision();
        a->gpu.initialize();
        const auto display=eglGetCurrentDisplay();
        a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,a->policy.vsync?1:0)==EGL_TRUE;
        const auto* gpu=glGetString(GL_RENDERER);
        std::string msg="OK GLES3 GPU="+std::string(gpu?reinterpret_cast<const char*>(gpu):"N/A")+" fps_limit="+std::to_string(a->policy.fps_limit)+" swap_request="+(a->swap_ok?"accepted":"unavailable");
        msg+=" gpu_timer="+std::string(a->gpu.supported()?"supported":"N/A");
        log(*a,msg);return str(env,msg);
    }catch(...){return str(env,"ERROR: surface setup");}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frame(JNIEnv* env,jclass,jlong handle,jint width,jint height,jfloat throttle,jfloat steer,jboolean brake,jfloat yaw,jfloat pitch,jfloat zoom,jboolean coil,jboolean reset,jboolean extended,jint fps_cap,jboolean vsync,jfloat display_hz,jint render_scale,jboolean linear_upscale,jboolean material_detail,jboolean fxaa_request,jboolean texture_detail,jint brightness_request,jint samples_request,jboolean detailed_models,jint vegetation_quality,jfloat input_age_ms){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        const auto entered=Clock::now();
        if(reset==JNI_TRUE){a->reset_clock();log(*a,"timing_epoch reason=resume_or_settings");}
        const int cap=diagnostics::valid_fps_cap(fps_cap)?fps_cap:static_cast<int>(a->policy.fps_limit);
        const int swap=vsync==JNI_TRUE?1:0;
        if(a->cap!=cap||a->swap!=swap){
            a->cap=cap;a->swap=swap;a->reset_clock();
            const auto display=eglGetCurrentDisplay();
            a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,swap)==EGL_TRUE;
            log(*a,"settings cap="+std::to_string(cap)+" vsync_request="+std::to_string(swap)+" accepted="+std::to_string(a->swap_ok));
        }
        if(width<=0||height<=0)return nullptr;
        const double refresh=std::isfinite(display_hz)&&display_hz>=1&&display_hz<=1000?display_hz:0;
        const double target=diagnostics::pacing_target(static_cast<unsigned>(cap),refresh,swap!=0);
        if(std::abs(target-a->target_hz)>0.25||std::abs(refresh-a->display_hz)>0.25){
            a->target_hz=target;a->display_hz=refresh;
            a->monitor.set_target(target);a->monitor.reset();
            a->reset_perf();a->gpu.reset_samples();a->next_gpu_sample={};
            a->interval_frames=0;a->interval_ms=a->peak_fps=0;
            log(*a,"timing_epoch reason=pacing_reference display_hz="+(refresh>0?std::to_string(refresh):"N/A")+" target_hz="+std::to_string(target));
        }
        if(a->uploaded_terrain!=a->session.terrain_revision()){
            if(!a->renderer.set_terrain(a->session.ground(),120))return str(env,"ERROR: terrain upload");
            a->uploaded_terrain=a->session.terrain_revision();
            a->reset_clock();log(*a,"timing_epoch reason=terrain_upload");
        }
        if(width!=a->last_width||height!=a->last_height){
            a->last_width=width;a->last_height=height;
            a->reset_clock();
            log(*a,"viewport="+std::to_string(width)+"x"+std::to_string(height));
        }
        const int quality_scale=std::clamp(static_cast<int>(render_scale),50,100);
        const bool linear=linear_upscale==JNI_TRUE,material=material_detail==JNI_TRUE,coils=coil==JNI_TRUE;
        const bool fxaa=fxaa_request==JNI_TRUE,texture=texture_detail==JNI_TRUE,models=detailed_models==JNI_TRUE;
        const int brightness=std::clamp(static_cast<int>(brightness_request),80,120);
        const int samples=samples_request==2||samples_request==4?samples_request:0;
        if(a->last_vegetation!=vegetation_quality||a->last_samples!=samples||a->last_scale!=quality_scale||a->last_linear!=linear||a->last_material!=material||a->last_coil!=coils||a->last_fxaa!=fxaa||a->last_texture!=texture||a->last_brightness!=brightness||a->last_models!=models){
            a->last_vegetation=vegetation_quality;a->last_scale=quality_scale;a->last_linear=linear;a->last_material=material;a->last_coil=coils;a->last_fxaa=fxaa;a->last_texture=texture;a->last_brightness=brightness;a->last_samples=samples;a->last_models=models;
            a->reset_clock();
            log(*a,"timing_epoch reason=graphics scale="+std::to_string(quality_scale)+" linear="+std::to_string(linear)+" material="+std::to_string(material)+" coil="+std::to_string(coils)+" fxaa="+std::to_string(fxaa)+" texture="+std::to_string(texture)+" brightness="+std::to_string(brightness)+" msaa_requested="+std::to_string(samples)+" models="+std::to_string(models)+" vegetation="+std::to_string(vegetation_quality));
        }
        if(a->started&&a->cap>0){
            const auto period=std::chrono::nanoseconds(1000000000/a->cap);
            std::this_thread::sleep_until(a->last+period);
        }
        const auto now=Clock::now();
        const auto elapsed=a->started?std::chrono::duration_cast<std::chrono::nanoseconds>(now-a->last):std::chrono::nanoseconds(0);
        a->last=now;a->started=true;
        const bool details=extended==JNI_TRUE;
        const bool gpu_sample=now>=a->next_gpu_sample;
        if(gpu_sample)a->next_gpu_sample=now+std::chrono::milliseconds(200);
        a->session.camera().orbit(yaw,pitch);a->session.camera().zoom(zoom);
        a->session.spring_style=coil==JNI_TRUE?cv::render::SpringStyle::coil:cv::render::SpringStyle::simple;
        a->session.set_detailed_models(models);
        a->maybe_start_lan_replay();
        auto frame=a->session.advance(elapsed,{throttle,steer,brake==JNI_TRUE},a->recording.active(),&a->frame_storage);
        auto matrix=a->session.camera().matrix(double(width)/height);
        if(!frame||!matrix){
            if(frame)a->frame_storage=std::move(frame->batches);
            return str(env,"ERROR: simulation");
        }
        if(a->recording.active()){
            if(!frame->replay_scene)a->recording.stop();
            else if(a->lan_replay_tick){
                // Client physics ticks are zero. Use authoritative snapshot progress,
                // and end the fragment at disconnect/resync or terrain replacement.
                const auto& lan=a->session.lan();
                const bool round_valid=!a->recording.automatic()||(lan&&lan->roster()&&lan->roster()->competition!=net::Competition::none&&a->lan_round_capture.matches(lan->roster()->round));
                if(!round_valid||!lan||!lan->replay_ready()||a->lan_replay_terrain!=lan->terrain_generation()||lan->snapshot_tick()<*a->lan_replay_tick||lan->snapshot_tick()-*a->lan_replay_tick>UINT32_MAX)a->recording.stop();
                else{
                    const auto tick=lan->snapshot_tick();
                    lan->replay_audio(a->lan_replay_audio,a->lan_replay_module_tick,frame->audio);
                    std::optional<std::uint32_t> viewer;
                    if(lan->roster()&&lan->player()&&std::binary_search(lan->roster()->players.begin(),lan->roster()->players.end(),lan->player()))viewer=lan->player();
                    const auto captured=a->recording.observe(App::replay_now(),static_cast<unsigned>(tick-*a->lan_replay_tick),*frame->replay_scene,a->session.camera(),frame->audio.packed(),lan->roster()?&*lan->roster():nullptr,lan->cargo()?&*lan->cargo():nullptr,viewer,lan->cargo_marker());
                    a->lan_replay_tick=tick;
                    // Wait for a real sampled terminal frame, rather than losing the result
                    // at the 20 Hz sampling boundary. Round-change guard remains above.
                    if(a->recording.automatic()&&lan->roster()&&lan->roster()->phase!=net::MatchPhase::running&&captured!=replay::Timeline::Append::ignored)a->recording.stop();
                }
            }else if(!a->session.lan()){
                const auto local=a->local_objective();const auto ai=a->ai_objective();
                const auto detail=local?a->convoy_detail(*local,frame->alpha):std::nullopt;
                replay::ReplayDetails extras;
                if(local&&(local->kind==replay::LocalKind::training||local->kind==replay::LocalKind::combined))extras.targets=std::move(frame->replay_target_bars);
                if(detail&&a->session.convoy()){
                    const auto& c=*a->session.convoy();replay::ConvoyCondition condition;
                    for(const auto& [id,v]:c.arena().vehicles())if(id>=1&&id<=3)condition.integrity[id-1]=v.block_integrity();
                    condition.maintenance_damage=c.maintenance_damage();condition.overhaul_price=c.overhaul_price();
                    extras.condition=condition;
                }
                const auto captured=a->recording.observe(App::replay_now(),frame->ticks,*frame->replay_scene,a->session.camera(),frame->audio.packed(),nullptr,nullptr,{},{},local,ai,detail,extras);
                const bool terminal=(local&&local->result!=maps::Result::running)||(ai&&ai->result!=0);
                a->local_terminal_pending=terminal&&captured==replay::Timeline::Append::ignored;
                if(terminal&&!a->local_terminal_pending){a->collect_results();a->finish_automatic();}
            }
            else a->recording.stop();
            if(frame->audio.cues&(play::AudioFrame::success|play::AudioFrame::failure)){a->collect_results();a->finish_automatic();}
        }
        const double sim_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(a->session.editing()||a->session.lan())a->audio_cues=a->audio_engine=0;
        else{
            a->audio_cues|=frame->audio.cues;
            if(frame->ticks)a->audio_engine=frame->audio.engine;
        }
        if(gpu_sample)a->gpu.begin();
        a->renderer.set_vegetation_quality(static_cast<unsigned>(vegetation_quality));
        auto stats=a->renderer.render(frame->batches,*matrix,width,height,quality_scale,linear,material,fxaa,texture,brightness,samples);
        a->frame_storage=std::move(frame->batches);
        a->gpu.end();
        // GPU queries sampled at 5 Hz, including with extended HUD disabled.
        if(!stats)return str(env,"ERROR: "+a->renderer.error());
        if(a->last_render_width!=stats->render_width||a->last_render_height!=stats->render_height||a->last_scale_fallback!=stats->scale_fallback||a->last_effective_fxaa!=stats->fxaa||a->last_effective_texture!=stats->texture||a->last_effective_brightness!=stats->brightness||a->last_post_fallback!=stats->post_fallback||a->last_effective_samples!=stats->samples||a->last_msaa_fallback!=stats->msaa_fallback){
            a->last_render_width=stats->render_width;a->last_render_height=stats->render_height;a->last_scale_fallback=stats->scale_fallback;a->last_effective_fxaa=stats->fxaa;a->last_effective_texture=stats->texture;a->last_effective_brightness=stats->brightness;a->last_post_fallback=stats->post_fallback;a->last_effective_samples=stats->samples;a->last_msaa_fallback=stats->msaa_fallback;
            log(*a,"render_target="+std::to_string(stats->render_width)+"x"+std::to_string(stats->render_height)+" scale_fallback="+std::to_string(stats->scale_fallback)+" fxaa="+std::to_string(stats->fxaa)+" texture="+std::to_string(stats->texture)+" brightness="+std::to_string(stats->brightness)+" post_fallback="+std::to_string(stats->post_fallback)+" msaa="+std::to_string(stats->samples)+" msaa_fallback="+std::to_string(stats->msaa_fallback));
        }
        const double submit_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(details&&(a->metrics.last==Clock::time_point{}||now-a->metrics.last>=std::chrono::seconds(1)))a->metrics.sample(now);
        if(elapsed.count()>0){
            cv::diagnostics::Frame f;
            f.ms=std::chrono::duration<double,std::milli>(elapsed).count();
            ++a->interval_frames;a->interval_ms+=f.ms;
            f.cpu_ms=submit_ms;f.gpu_ms=a->gpu.latest();
            if(details){f.cpu_percent=a->metrics.cpu;f.resident_bytes=a->metrics.rss;}
            f.physics_ticks=frame->ticks;f.dropped_ticks=frame->dropped;
            ++a->perf_frames;a->perf_ms+=f.ms;a->perf_sim_ms+=sim_ms;a->perf_submit_ms+=submit_ms;
            a->perf_ticks+=f.physics_ticks;a->perf_dropped+=f.dropped_ticks;
            if(std::isfinite(input_age_ms)&&input_age_ms>=0&&input_age_ms<=60000){
                const double age=input_age_ms+std::chrono::duration<double,std::milli>(now-entered).count();
                ++a->perf_inputs;a->perf_input_ms+=age;a->perf_input_max=std::max(a->perf_input_max,age);
            }
            if(a->bench_measure){
                if(a->bench_skip)a->bench_skip=false;
                else{
                    ++a->bench_frames;a->bench_ms+=f.ms;a->bench_cpu+=submit_ms;a->bench_sim+=sim_ms;
                    a->bench_max=std::max(a->bench_max,f.ms);
                    a->bench_ticks+=f.physics_ticks;a->bench_dropped+=f.dropped_ticks;
                    a->bench_world.merge(frame->world_metrics);
                    a->bench_over+=f.ms>1000.0/120.0;a->bench_stalls+=f.ms>25;
                    if(a->bench_times.size()<65536)a->bench_times.push_back(f.ms);
                    if(a->gpu.serial()!=a->bench_gpu_serial){
                        a->bench_gpu_serial=a->gpu.serial();
                        if(auto ms=a->gpu.latest()){a->bench_gpu+=*ms;++a->bench_gpu_count;}
                    }
                    a->bench_fallbacks+=stats->scale_fallback||stats->post_fallback||stats->msaa_fallback||stats->texture!=texture||stats->fxaa!=fxaa||stats->samples!=samples||stats->brightness!=brightness;
                    a->bench_components+=stats->source_components;
                    a->bench_box_saved+=stats->box_lod_saved;
                    a->bench_merged+=stats->merged_components_saved;
                    a->bench_culled+=stats->culled_components;
                    a->bench_cylinder_lod+=stats->cylinder_lod_components;
                    a->bench_upload_bytes+=stats->uploaded_bytes;
                    a->bench_reused_bytes+=stats->reused_bytes;
                    a->bench_triangles+=stats->triangles;a->bench_draws+=stats->draws;
                    a->bench_last=*stats;
                }
            }
            const auto e=a->monitor.record(f);
            if(details&&e&&(e->stutter||e->physics_overrun)&&
               (a->last_event==Clock::time_point{}||now-a->last_event>=std::chrono::seconds(1))){
                a->last_event=now;
                log(*a,"lag frame_ms="+std::to_string(f.ms)+" budget_ms="+std::to_string(1000.0/a->target_hz)
                    +" mode="+(a->session.editing()?"edit":"play")+" terrain_rev="+std::to_string(a->session.terrain_revision())
                    +" dropped="+std::to_string(f.dropped_ticks)+" freeze="+std::to_string(e->freeze)
                    +" draws="+std::to_string(stats->draws)+" tris="+std::to_string(stats->triangles));
            }
        }
        if(a->perf_ms>=2000&&a->perf_frames){
            const auto s=a->monitor.snapshot();
            std::ostringstream line;line<<std::fixed<<std::setprecision(2)
                <<"perf fps="<<1000.0*a->perf_frames/a->perf_ms<<" frames="<<a->perf_frames<<" window_ms="<<a->perf_ms
                <<" low1="<<s.low1<<" low01="<<s.low01<<" max_ms="<<s.max_ms<<" rolling_frames="<<s.count<<" sim_and_batches_ms="<<a->perf_sim_ms/a->perf_frames
                <<" cpu_frame_work_ms="<<a->perf_submit_ms/a->perf_frames<<" gpu_draw_sample_ms=";
            if(auto gpu=a->gpu.latest())line<<*gpu;else line<<"N/A";
            diagnostics::write_simulation_metrics(line,a->session.editing(),a->session.lan().has_value(),a->perf_ticks,a->perf_dropped,a->perf_ms);
            line<<" input_samples="<<a->perf_inputs<<" input_to_frame_avg_ms=";
            if(a->perf_inputs)line<<a->perf_input_ms/a->perf_inputs<<" input_to_frame_max_ms="<<a->perf_input_max;
            else line<<"N/A input_to_frame_max_ms=N/A";
            line<<" render="<<stats->render_width<<"x"<<stats->render_height<<" material="<<material<<" coil="<<coils<<" texture="<<stats->texture
                <<" base_shader="<<stats->base_shader<<" fxaa="<<stats->fxaa<<" msaa="<<stats->samples<<" post_draws="<<stats->post_draws<<" draws="<<stats->draws
                <<" instances="<<stats->instances<<" tris="<<stats->triangles<<" upload_bytes="<<stats->uploaded_bytes
                <<" reused_bytes="<<stats->reused_bytes<<" upload_batches="<<stats->upload_batches<<" reused_batches="<<stats->reused_batches
                <<" source_components="<<stats->source_components<<" box_lod_saved="<<stats->box_lod_saved
                <<" culled_components="<<stats->culled_components<<" cylinder_lod_components="<<stats->cylinder_lod_components
                <<" merged_components_saved="<<stats->merged_components_saved
                <<" terrain_chunks="<<stats->terrain_chunks<<" terrain_culled_chunks="<<stats->terrain_culled_chunks
                <<" terrain_triangles="<<stats->terrain_triangles<<" terrain_culled_triangles="<<stats->terrain_culled_triangles
                <<" terrain_lod_chunks="<<stats->terrain_lod_chunks<<" terrain_lod_saved="<<stats->terrain_lod_saved
                <<" vegetation_chunks="<<stats->vegetation_chunks<<" vegetation_culled_chunks="<<stats->vegetation_culled_chunks
                <<" vegetation_triangles="<<stats->vegetation_triangles<<" vegetation_lod_saved="<<stats->vegetation_lod_saved
                <<" vegetation_draws="<<stats->vegetation_draws<<" vegetation_instances="<<stats->vegetation_instances
                <<" vegetation_shared_vertices="<<stats->vegetation_shared_vertices;
            log(*a,line.str());a->reset_perf();
        }
        if(a->interval_ms<1000)return nullptr;
        const double current=1000.0*a->interval_frames/a->interval_ms;
        a->peak_fps=std::max(a->peak_fps,current);
        a->interval_frames=0;a->interval_ms=0;
        std::ostringstream out;out<<std::fixed<<std::setprecision(1)<<"FPS "<<current;
        std::ostringstream diagnostic,gameplay,priority;
        // Presentation-only values from this report's authoritative snapshot.
        // -1 means unavailable, never a fabricated zero.
        double speed=-1,heat=-1,integrity=-1,seconds=-1;
        long long overheated=-1,completed=-1,total=-1,loaded=-1,reserve=-1,group=-1;
        int objective=0; // 0 none, 1 mission, 2 training, 3 combined, 4 match, 5 network race, 6 cooperative cargo
        int timer=0; // 0 none, 1 elapsed, 2 remaining
        diagnostic<<std::fixed<<std::setprecision(1);
        gameplay<<std::fixed<<std::setprecision(1);
        priority<<std::fixed<<std::setprecision(1);
        if(details){
            diagnostic<<"\nRender "<<stats->render_width<<"x"<<stats->render_height<<" | scale "<<quality_scale<<"% | fallback "<<stats->scale_fallback<<" | FXAA "<<stats->fxaa<<" | texture "<<stats->texture<<" | brightness "<<stats->brightness<<"% | post fallback "<<stats->post_fallback<<" | post draws "<<stats->post_draws<<" | MSAA "<<stats->samples<<"/"<<samples<<" | MSAA fallback "<<stats->msaa_fallback;
            const auto s=a->monitor.snapshot();
            diagnostic<<"\nAvg "<<s.fps<<" | peak "<<a->peak_fps<<" | 1% "<<s.low1<<" | 0.1% "<<s.low01<<" | window "<<s.count
               <<"\nCPU (process/all cores) ";
            if(a->metrics.cpu)diagnostic<<*a->metrics.cpu<<"%";else diagnostic<<"N/A";
            diagnostic<<" | GPU N/A | RSS ";
            if(a->metrics.rss)diagnostic<<double(*a->metrics.rss)/(1024*1024)<<" MiB";else diagnostic<<"N/A";
            diagnostic<<"\nCPU frame work "<<submit_ms<<" ms | GPU draw ";
            if(auto gpu=a->gpu.latest())diagnostic<<*gpu<<" ms";else diagnostic<<"N/A";
            diagnostic<<" | max "<<s.max_ms
               <<" ms | budget "<<s.budget_ms<<" ms | display Hz ";
            if(a->display_hz>0)diagnostic<<a->display_hz;else diagnostic<<"N/A";
            diagnostic<<"\nOver budget (window) "<<s.window_over_budget<<"/"<<s.count
               <<" | long intervals (>1.5x) "<<s.window_long_intervals<<"/"<<s.count
               <<"\nEpoch frames "<<s.total_frames<<" | over budget "<<s.over_budget<<" | long "<<s.long_intervals
               <<" | stalls "<<s.stutters<<" | freezes "<<s.freezes<<" | dropped ticks "<<s.dropped_ticks
               <<"\nDraws "<<stats->draws<<" | tris "<<stats->triangles<<" | bodies "<<(a->session.lan()?std::string("N/A"):std::to_string(a->session.editing()?0:a->session.vehicle().world().body_count()))
               <<" | mode "<<(a->session.editing()?"edit":"play")
               <<"\nTerrain chunks "<<(stats->terrain_chunks-stats->terrain_culled_chunks)<<"/"<<stats->terrain_chunks<<" | tris "<<stats->terrain_triangles<<" | LOD saved "<<stats->terrain_lod_saved
               <<"\nVegetation tris "<<stats->vegetation_triangles<<" | LOD saved "<<stats->vegetation_lod_saved
               <<" | plants "<<stats->vegetation_instances<<" | draws "<<stats->vegetation_draws
               <<" | spring "<<(coil==JNI_TRUE?"coil":"simple")<<" | cap "<<a->cap<<" | swap request "<<(a->swap_ok?"OK":"N/A");
        }
        if(a->session.editing()){auto shared=a->session.shared_status();if(!shared.empty())gameplay<<"\nShared editor | "<<shared;}
        if(!a->session.editing()&&a->session.report()){
            const auto& r=*a->session.report();
            speed=std::abs(r.speed);heat=std::max(0.0,r.heat*100);overheated=static_cast<long long>(r.overheated);
            gameplay<<"\nHeat "<<r.heat*100<<"% | overheated "<<r.overheated<<" | speed "<<r.speed<<" m/s";
            if(details){
                const auto& w=r.world;
                diagnostic<<"\nVehicle impacts "<<w.impacts.size()<<" | damage events "<<r.damage_events
                   <<"\nPhysics: sleep "<<w.sleeping<<" | skipped "<<w.skipped_integrations
                   <<" | groups "<<w.sleeping_groups<<"/"<<w.group_sleeping<<" | group wakes "<<w.group_wakes
                   <<"\nPairs "<<w.broad_pairs<<" | SAT "<<w.box_tests<<" | contacts "<<w.contacts
                   <<" | passes "<<w.solver_passes<<" | CCD "<<w.ccd_contacts<<"/"<<w.sweep_tests
                   <<" | swept pairs "<<w.sweep_broad_checks<<" | angular CCD "<<w.angular_ccd<<"/"<<w.angular_probes<<" | exhausted "<<w.angular_exhausted
                   <<"\nShape AABB "<<w.shape_aabb_checks<<" | swept "<<w.swept_shape_checks<<" | static cache "<<w.static_cache_hits<<"/"<<w.static_cache_misses
                   <<" | BVH refit/build "<<w.index_refits<<"/"<<w.index_rebuilds<<" | swept builds "<<w.swept_index_builds
                   <<"\nPhysics ms (last tick): "<<w.total_ms<<" | integrate "<<w.integrate_ms<<" | CCD "<<w.ccd_ms<<" | contacts "<<w.contacts_ms<<" | solve "<<w.solve_ms;
            }
        }
        if(!a->session.editing()&&!a->session.lan()){
            const auto& vehicle=a->session.vehicle();
            if(!a->session.convoy()){
                const auto selected=a->session.selected_group();
                for(const auto& w:vehicle.weapon_states())if(w.available&&w.group==selected){
                    if(group<0){group=selected;loaded=0;reserve=0;}
                    loaded+=w.loaded;reserve+=w.reserve;
                }
            }
            if(!vehicle.weapon_states().empty())gameplay<<"\nSelected pulse group: "<<a->session.selected_group();
            if(!vehicle.pulse_orbs().empty())gameplay<<"\nEnergy packets in flight: "<<vehicle.pulse_orbs().size();
            for(const auto& w:vehicle.weapon_states())if(w.available)
                gameplay<<"\nPulse #"<<w.part<<" G"<<w.group<<" | "<<w.loaded<<"/"<<w.reserve<<" | reload "<<w.reload<<" | cooldown "<<w.cooldown;
            if(auto id=vehicle.first_winch())if(auto w=vehicle.winch_state(*id)){
                gameplay<<"\nWinch #"<<w->part<<" | ";
                if(w->attached)gameplay<<"cargo "<<w->cargo<<" | "<<w->length<<"/"<<w->target<<" m | "<<w->force<<" N | power "<<w->power*100<<"%";
                else gameplay<<"released";
            }
        }
        if(!a->session.editing()&&!a->session.lan()){
            const auto& vehicle=a->session.vehicle();
            for(auto id:vehicle.gripper_ids())if(auto g=vehicle.grip_state(id)){
                gameplay<<"\nGrip #"<<id<<" | "<<(g->attached?"cargo "+std::to_string(g->cargo):g->queued?"pending":"open")<<" | power "<<g->power*100<<"%";
            }
            if(details&&!vehicle.sensor_values().empty()){
                gameplay<<"\nSensors";for(const auto& [id,value]:vehicle.sensor_values())gameplay<<" #"<<id<<"="<<value;
            }
            for(const auto& m:vehicle.mechanism_states()){
                gameplay<<"\n"<<(m.kind==physics::JointKind::hinge?"Servo #":"Piston #")<<m.part<<" | "<<m.position<<" / "<<m.target<<(m.automatic?" | logic":"");
                if(details)diagnostic<<"\nActuator #"<<m.part<<" | load "<<m.load*100<<"% | work "<<m.work<<" J | braking "<<m.braking<<" J | energy "<<m.energy;
            }
        }
        if(!a->session.editing()&&a->session.lan()){
            const auto& lan=*a->session.lan();
            priority<<"\nLAN "<<(lan.hosting()?"host":"client")<<" | "<<lan.status();
            if(lan.connected()&&!lan.controls_armed())priority<<(lan.stalled()?" | awaiting fresh snapshot":" | release controls");
            diagnostic<<"\nLAN "<<(lan.hosting()?"host":"client")<<" | "<<lan.status()<<" | port "<<lan.port()
               <<" | player "<<lan.player()<<" | snapshot "<<lan.snapshot_tick()<<" | shapes "<<lan.shapes();
            if(lan.hosting())diagnostic<<" | discovery "<<(lan.discoverable()?"on":"off/unavailable");
            else diagnostic<<" | reconnects "<<lan.reconnects()<<" | retry "<<lan.retry_attempts()<<" | visual lead "<<lan.visual_lead_ms()<<" ms | presentation delay "<<lan.presentation_delay_ms()<<" ms | snaps "<<lan.presentation_discontinuities();
            if(lan.connected()&&!lan.controls_armed())diagnostic<<(lan.stalled()?" | awaiting fresh snapshot":" | release controls");
            if(lan.connected()){
                diagnostic<<" | TLS 1.3 "<<(lan.authenticated()?"PSK":"open")<<" | wire TX/RX "<<lan.wire_tx()<<"/"<<lan.wire_rx()<<" B";
                const auto& link=lan.telemetry();
                diagnostic<<"\nRTT ";
                if(link.rtt())diagnostic<<*link.rtt()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | jitter ";
                if(link.jitter())diagnostic<<*link.jitter()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | probes "<<link.samples()<<" | timeouts "<<link.timeouts();
                if(auto p95=link.rtt_p95())diagnostic<<" | RTT p95 "<<*p95<<" ms";
                diagnostic<<"\nSnapshot age ";
                if(auto age=link.snapshot_age())diagnostic<<*age<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | arrival variation ";
                if(link.arrival_variation())diagnostic<<*link.arrival_variation()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | gaps "<<link.gap_events()<<" | 20Hz gap estimate "<<link.skipped_snapshots()<<" | arrival stalls "<<link.stall_events()<<" | control stalls "<<lan.control_stalls();
                if(auto maximum=link.max_arrival_ms())diagnostic<<" | max interval "<<*maximum<<" ms";
                diagnostic<<"\nState keyframes "<<lan.keyframes()<<" | deltas "<<lan.deltas()<<" | RX state "<<lan.state_bytes()<<" B | recovered "<<lan.recoveries();
                if(lan.hosting())diagnostic<<" | encoded "<<lan.host_state_bytes()<<"/"<<lan.host_full_equivalent()<<" B (full equivalent) | delta builds/reuses "<<lan.delta_builds()<<"/"<<lan.delta_reuses()<<" | throttled "<<lan.throttled_peers()<<" | state skips "<<lan.adaptive_skips()<<" | deferrals "<<lan.deferred_frames();
                diagnostic<<"\nTX queued "<<lan.pending_bytes()<<" B | superseded inputs "<<lan.replaced_inputs();
                if(lan.hosting())diagnostic<<" | host peak "<<lan.host_peak_pending()<<" B | superseded snapshots "<<lan.replaced_snapshots()<<" | slow disconnects "<<lan.slow_disconnects()<<"\n"<<lan.host_diagnostics();
            }
            if(lan.roster()){
                const auto& roster=*lan.roster();
                priority<<"\nRoom "<<roster.players.size()<<"/"<<roster.capacity<<" | "<<(roster.cooperative?"cargo co-op":net::competition_name(roster.competition))<<" | players";
                for(auto id:roster.players)priority<<" #"<<id<<(std::binary_search(roster.detached.begin(),roster.detached.end(),id)?" (reconnecting)":"");
                if(roster.competition!=net::Competition::none){
                    objective=4;seconds=std::max(0.0,180.0-double(roster.elapsed)/120);timer=2;
                    if(net::is_race(roster.competition))for(const auto& member:roster.members)if(member.id==lan.player()){
                        objective=5;completed=member.checkpoints;total=net::gate_count(roster.competition);break;
                    }
                    priority<<"\nRound "<<roster.round<<" | history "<<lan.history_count()<<" | "<<double(roster.elapsed)/120<<"/180 s | ";
                    switch(roster.phase){
                        case net::MatchPhase::waiting:if(roster.countdown)priority<<"START IN "<<(roster.countdown+119)/120;else priority<<"ready "<<roster.ready.size()<<"/"<<roster.capacity<<" (Game actions > Current room)";break;
                        case net::MatchPhase::running:priority<<"running";break;
                        case net::MatchPhase::first_wins:priority<<"team 1 wins";break;
                        case net::MatchPhase::second_wins:priority<<"team 2 wins";break;
                        case net::MatchPhase::draw:priority<<"draw";break;
                        default:break;
                    }
                    if(roster.phase>=net::MatchPhase::first_wins)priority<<" | rematch votes "<<roster.ready.size();
                    if(net::is_capture(roster.competition)){
                        priority<<"\nControl "<<double(roster.capture.first)/120<<" : "<<double(roster.capture.second)/120<<" / 30 zone-s";
                        for(unsigned zone=0;zone<net::capture_x.size();++zone)priority<<" | "<<net::capture_zone_name(zone)<<": "<<net::capture_occupancy_name(roster.capture.zone(zone));
                    }
                    for(const auto& member:roster.members){
                        if(net::is_race(roster.competition)){priority<<"\nRacer #"<<member.id<<" | checkpoints "<<member.checkpoints<<"/"<<net::gate_count(roster.competition)<<" | finish ticks "<<member.finish_tick;continue;}
                        priority<<"\nTeam "<<member.team<<" | #"<<member.id<<(member.alive?" alive":" eliminated")<<" | hits "<<member.hits<<" | activations "<<member.activations<<" | damage "<<member.damage_events;
                        if(roster.competition==net::Competition::service_duel)priority<<" | credits "<<member.credits<<" | repairs "<<member.repairs;
                    }
                }
            }
            if(lan.cargo()){
                const auto& progress=*lan.cargo();
                objective=6;completed=progress.completed;total=progress.total;seconds=double(progress.elapsed_ticks)/120;timer=1;
                priority<<"\nCo-op cargo "<<progress.completed<<"/"<<progress.total<<" | "<<double(progress.elapsed_ticks)/120<<" s | ";
                switch(progress.result){
                    case maps::Result::running:priority<<"running";break;
                    case maps::Result::success:priority<<"complete";break;
                    case maps::Result::timeout:priority<<"timeout";break;
                    case maps::Result::failed:priority<<"failed";break;
                }
                priority<<" | hold "<<double(progress.hold_ticks)/120<<" s";
            }
            if(auto receipt=lan.receipt())priority<<"\nCommand #"<<receipt->sequence<<" | "<<(receipt->accepted?"accepted":"refused");
            if(lan.modules())for(const auto& m:lan.modules()->entries){
                priority<<"\nModule #"<<m.part;
                if(m.kind==net::ModuleKind::winch)priority<<" winch "<<m.position<<"/"<<m.target<<" m";
                else if(m.kind==net::ModuleKind::gripper)priority<<" grip";
                else priority<<" actuator "<<m.position<<"/"<<m.target;
                if(m.cargo)priority<<" cargo "<<m.cargo;
            }
        }
        if(!a->session.editing()&&a->session.convoy()){
            const auto& c=*a->session.convoy();
            priority<<"\nConvoy | vehicle "<<c.selected()<<"/3 | "<<(c.following()?"follow":"hold")
               <<" | cargo #"<<c.active_cargo()<<" | "<<(c.cargo_owner()?std::to_string(*c.cargo_owner()):"free");
            if(c.route())priority<<" | credits "<<c.credits();
            if(c.supply_route())priority<<" | supply "<<(c.supplied()?"delivered":"pending");
            if(c.recovery())priority<<" | recovery #"<<c.recovery_body();
            if(c.maintenance())priority<<" | maintenance "<<(c.maintenance_pending()?"pending":"repaired")<<" | repair "<<c.maintenance_damage();
            if(c.overhaul_price())priority<<" | overhaul "<<c.overhaul_price()<<" credits";
            if(c.automatic_switches())priority<<" | auto switches "<<c.automatic_switches();
        }
        if(!a->session.editing()&&a->session.match()){
            const auto& m=*a->session.match();const auto& stats=m.stats();
            objective=4;seconds=m.remaining();timer=2;
            if(m.objectives()){completed=m.objective_done();total=m.objective_total();}
            priority<<"\n"<<m.mode_name()<<" | "<<m.status()<<" | "<<m.remaining()<<" s";
            if(m.racing()){
                completed=m.racers()[0].checkpoints;total=m.race_gates();
                if(m.countdown())priority<<"\nRace starts in "<<(m.countdown()+119)/120;
                priority<<"\nYour checkpoints "<<m.racers()[0].checkpoints<<"/"<<m.race_gates()
                    <<" | Rival checkpoints "<<m.racers()[1].checkpoints<<"/"<<m.race_gates();
                if(m.circuit())priority<<"\nYour laps "<<m.race_laps(0)<<"/"<<play::circuit_laps<<" | Rival laps "<<m.race_laps(1)<<"/"<<play::circuit_laps;
            }else if(m.free_for_all())priority<<"\nSurvivors "<<stats.friendly_alive+stats.enemy_alive<<"/4 | Rivals "<<stats.enemy_alive;
            else priority<<"\nTeam "<<stats.friendly_alive<<" vs "<<stats.enemy_alive;
            if(!m.racing())priority<<" | pulses "<<stats.activations<<" | contacts "<<stats.contacts<<" | damage events "<<stats.damage_received;
            if(m.capture_enabled()){
                const auto& capture=m.capture_state();
                priority<<"\nZone score "<<capture.first<<" / "<<net::capture_target<<" vs "<<capture.second<<" / "<<net::capture_target;
                for(unsigned zone=0;zone<net::capture_x.size();++zone)
                    priority<<" | "<<net::capture_zone_name(zone)<<": "<<net::capture_occupancy_name(capture.zone(zone));
            }
            if(m.objectives())priority<<"\nCombined mission "<<m.objective_done()<<"/"<<m.objective_total()<<" | checkpoints "<<m.objectives()->completed()<<"/"<<m.objectives()->total();
            if(m.service_enabled())priority<<"\nService credits "<<stats.credits<<" | restored "<<stats.restored<<" | actions "<<stats.service_actions;
            if(m.resource_enabled())priority<<"\nSupply containers "<<m.supply().remaining(1)<<"/2 | Reserve replenished "<<m.restocked();
        }
        if(const auto hint=a->session.lesson_hint();!hint.empty())priority<<"\n"<<hint;
        if(!a->session.editing()&&a->session.combined()){
            const auto& c=*a->session.combined();
            objective=3;completed=c.completed();total=c.total();seconds=c.elapsed();timer=1;
            priority<<"\nCombined mission "<<c.completed()<<"/"<<c.total()<<" | "<<c.status()<<" | "<<c.elapsed()<<" s";
        }
        if(!a->session.editing()&&a->session.training()){
            const auto& t=*a->session.training();
            if(objective==0){objective=2;completed=t.completed();total=t.targets().size();seconds=t.elapsed();timer=1;}
            priority<<"\nTraining "<<t.status()<<" | targets "<<t.completed()<<"/"<<t.targets().size()<<" | score "<<t.score()
               <<" | hits "<<t.hits()<<"/"<<t.attempts()<<" | "<<t.elapsed()<<" s";
        }
        if(!a->session.editing()&&a->session.mission()&&a->session.mission()->total()>0){
            const auto& m=*a->session.mission();
            integrity=std::clamp(m.integrity()*100.0,0.0,100.0);
            if(objective==0){objective=1;completed=m.completed();total=m.total();seconds=m.elapsed();timer=1;}
            priority<<"\nMission "<<m.completed()<<"/"<<m.total()<<" | "<<m.elapsed()<<" s | ";
            switch(m.result()){
                case maps::Result::running:priority<<"running";break;
                case maps::Result::success:priority<<"complete";break;
                case maps::Result::timeout:priority<<"timeout";break;
                case maps::Result::failed:priority<<"failed";break;
            }
            priority<<" | block integrity "<<m.integrity()*100<<"%";
            if(m.result()==maps::Result::success)priority<<" | medal "<<m.medal_name();
            if(m.rules().min_block_integrity>0)priority<<" | minimum "<<m.rules().min_block_integrity*100<<"%";
            if(!a->session.convoy()||!a->session.convoy()->maintenance_pending())if(const auto* g=m.active_goal()){
                priority<<"\nGoal: "<<(g->body?"cargo "+std::to_string(g->body):"vehicle")<<" | ";
                switch(g->condition){
                    case maps::CargoCondition::any:priority<<"reach zone";break;
                    case maps::CargoCondition::attached:priority<<"attach/carry";break;
                    case maps::CargoCondition::released:priority<<"release in zone";break;
                }
                priority<<" | hold "<<m.hold()<<"/"<<g->dwell<<" s";
                if(auto status=m.goal_status(a->session.vehicle()))priority<<"\nGoal distance "<<status->distance<<" / "<<g->radius<<" m | speed "<<status->speed<<" / "<<g->max_speed<<" m/s | "<<(status->inside?"inside":"outside")<<" | "<<(status->condition?"condition OK":"condition pending");
            }
        }
        // Keep all original gameplay/technical fields accessible and in
        // extended journal reports. The Android UI no longer displays diagnostics
        // by default or infers actions from translated telemetry.
        const std::string fps_text=out.str(),objectives=priority.str(),equipment=gameplay.str(),technical=diagnostic.str();
        if(details)log(*a,fps_text+technical+objectives+equipment);
        std::ostringstream metrics;metrics<<std::fixed<<std::setprecision(2)<<speed<<'\t'<<heat<<'\t'<<overheated
            <<'\t'<<objective<<'\t'<<completed<<'\t'<<total<<'\t'<<timer<<'\t'<<seconds
            <<'\t'<<integrity<<'\t'<<group<<'\t'<<loaded<<'\t'<<reserve;
        std::ostringstream actual;actual<<stats->render_width<<'\t'<<stats->render_height<<'\t'<<quality_scale<<'\t'<<samples<<'\t'<<stats->samples
            <<'\t'<<stats->scale_fallback<<'\t'<<stats->msaa_fallback<<'\t'<<stats->post_fallback<<'\t'<<stats->fxaa<<'\t'<<stats->texture
            <<'\t'<<stats->brightness<<'\t'<<std::fixed<<std::setprecision(1)<<a->display_hz<<'\t'<<a->swap_ok;
        return str(env,std::string("HUD3\n")+fps_text+"\n"+std::to_string(a->session.game_ui_flags())+
            "\n"+metrics.str()+"\n"+actual.str()+"\nHUD_PRIMARY"+objectives+"\nHUD_GAME"+equipment+"\nHUD_DIAG"+technical);
    }catch(...){return str(env,"ERROR: frame exception");}
}

// Read-only catalog viewer, GL owner only. Independent renderer and
// camera ensure the active terrain, editor draft and session stay intact.
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryFrame(JNIEnv*,jclass,jlong handle,jint index,jint width,jint height,jboolean detailed,jboolean texture,jint orientation,jint health,jint state,jfloat yaw,jfloat pitch,jfloat zoom,jboolean reset){
    auto* a=get(handle);
    if(!a||index<0||width<=0||height<=0||orientation<0||health<0||health>100||state<-1||state>100)return JNI_FALSE;
    try{
        if(a->session.lan()||!a->session.shared_status().empty())return JNI_FALSE;
        if(!a->gallery_renderer.initialize())return JNI_FALSE;
        const bool changed=a->gallery_index!=index;
        if(changed||a->gallery_detailed!=bool(detailed)||a->gallery_orientation!=orientation||
           a->gallery_health!=health||a->gallery_state!=state){
            auto models=render::gallery_models(static_cast<std::size_t>(index),static_cast<unsigned>(orientation),
                health/100.0,state<0?-1.0:state/100.0,detailed);
            if(!models)return JNI_FALSE;
            a->gallery_batches=std::move(*models);
            a->gallery_index=index;a->gallery_detailed=detailed;a->gallery_orientation=orientation;
            a->gallery_health=health;a->gallery_state=state;
        }
        const double aspect=double(width)/height;
        if(changed||reset){
            a->gallery_camera={};
            a->gallery_camera.distance=std::clamp(1.7*render::gallery_extent(static_cast<std::size_t>(index))/std::min(1.0,aspect),2.0,80.0);
        }
        a->gallery_camera.orbit(yaw,pitch);a->gallery_camera.zoom(zoom);
        const auto vp=a->gallery_camera.matrix(aspect);
        return vp&&a->gallery_renderer.render(a->gallery_batches,*vp,width,height,100,true,false,false,texture)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
// Matched square capture on the GL owner thread. Reuse the gallery's
// renderer, but not its camera or cached batches; no simulation advances.
// The caller redraws the regular viewport before presentation.
extern "C" JNIEXPORT jintArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryCapture(JNIEnv* env,jclass,jlong handle,jint index,jint side,jboolean texture,jint orientation,jint health,jint state){
    auto* a=get(handle);
    if(!a||index<0||side<=0||side>render::gallery_capture_limit||orientation<0||
       health<0||health>100||state<-1||state>100)return nullptr;
    try{
        if(a->session.lan()||!a->session.shared_status().empty()||!a->gallery_renderer.initialize())return nullptr;
        const auto extent=render::gallery_extent(static_cast<std::size_t>(index));
        if(extent<=0)return nullptr;
        auto camera=render::OrbitCamera{};
        camera.distance=std::clamp(1.7*extent,2.0,80.0);
        const auto vp=camera.matrix(1.0);if(!vp)return nullptr;
        const auto count=std::size_t(side)*side;
        std::vector<std::uint8_t> rgba(count*4);
        std::vector<std::uint32_t> argb;
        std::vector<jint> pixels(count*2);
        for(unsigned mode=0;mode<2;++mode){
            auto models=render::gallery_models(static_cast<std::size_t>(index),static_cast<unsigned>(orientation),
                health/100.0,state<0?-1.0:state/100.0,mode==1);
            if(!models)return nullptr;
            auto stats=a->gallery_renderer.render(*models,*vp,side,side,100,true,false,false,texture);
            if(!stats||stats->texture!=bool(texture)||stats->render_width!=side||stats->render_height!=side)return nullptr;
            glReadPixels(0,0,side,side,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
            if(glGetError()!=GL_NO_ERROR||!render::gallery_argb(rgba,side,argb))return nullptr;
            for(std::size_t k=0;k<count;++k)pixels[mode*count+k]=static_cast<jint>(argb[k]);
        }
        auto result=env->NewIntArray(static_cast<jsize>(pixels.size()));
        if(result)env->SetIntArrayRegion(result,0,static_cast<jsize>(pixels.size()),pixels.data());
        return result;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryClose(JNIEnv*,jclass,jlong handle,jboolean current_context){
    if(auto* a=get(handle)){
        if(current_context)a->gallery_renderer.release();else a->gallery_renderer.abandon();
        a->gallery_batches={};a->gallery_index=-1;
        a->reset_clock();
    }
}
// GL owner only. Destructive read of the bounded coalesced cue mask.
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkCreate(JNIEnv*,jclass,jlong live,jint scene){
    try{
        auto* a=get(live);
        if(!a||a->session.lan()||!a->session.shared_status().empty())return 0;
        auto work=editor::Workbench::create();if(!work)return 0;
        if(work->command("edit")!="OK EDIT")return 0;
        if(scene==1){
            if(work->command("map_stress")!="Physics stress yard selected"||work->command("play")!="OK PLAY")return 0;
        }else if(scene==2){
            if(work->command("convoy_route")!="OK PLAY")return 0;
        }else if(scene!=0)return 0;
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(new App(std::move(*work),true)));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkBegin(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle))try{a->begin_bench();}catch(...){a->bench_measure=false;}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkResult(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->bench_frames||a->bench_ms<=0||a->bench_times.empty())return str(env,"ERROR: no samples");
    a->bench_measure=false;
    auto& times=a->bench_times;std::sort(times.begin(),times.end());
    const auto low=[&](double fraction){
        const auto n=std::max<std::size_t>(1,static_cast<std::size_t>(std::ceil(times.size()*fraction)));
        double total=0;for(std::size_t i=0;i<n;++i)total+=times[times.size()-1-i];
        return 1000.0*n/total;
    };
    const auto& s=a->bench_last;
    std::ostringstream o;o<<std::fixed<<std::setprecision(3)
      <<"fps="<<1000.0*a->bench_frames/a->bench_ms<<" frames="<<a->bench_frames<<" ms="<<a->bench_ms
      <<" low1="<<low(.01)<<" low01="<<low(.001)<<" p99_ms="<<times[static_cast<std::size_t>(std::ceil(times.size()*.99))-1]<<" tail_samples="<<times.size()
      <<" max_ms="<<a->bench_max<<" over120="<<a->bench_over<<" stalls="<<a->bench_stalls
      <<" cpu_ms="<<a->bench_cpu/a->bench_frames<<" sim_ms="<<a->bench_sim/a->bench_frames<<" gpu_ms=";
    if(a->bench_gpu_count)o<<a->bench_gpu/a->bench_gpu_count;else o<<"N/A";
    o<<" gpu_samples="<<a->bench_gpu_count;
    diagnostics::write_simulation_metrics(o,a->session.editing(),false,a->bench_ticks,a->bench_dropped,a->bench_ms);
    a->bench_world.write(o);
    o<<" display_hz="<<a->display_hz<<" swap_accepted="<<a->swap_ok<<" render="<<s.render_width<<"x"<<s.render_height
      <<" actual_fxaa="<<s.fxaa<<" actual_texture="<<s.texture<<" actual_msaa="<<s.samples<<" actual_brightness="<<s.brightness
      <<" fallback_frames="<<a->bench_fallbacks<<" base_shader="<<s.base_shader<<" single_sample_depth="<<s.single_sample_depth<<" draws="<<s.draws<<" tris="<<s.triangles
      <<" bodies="<<(a->session.editing()?0:a->session.vehicle().world().body_count());
    const auto avg=[&](std::uint64_t value){return double(value)/a->bench_frames;};
    o<<" source_components_avg="<<avg(a->bench_components)<<" box_lod_saved_avg="<<avg(a->bench_box_saved)
      <<" merged_components_saved_avg="<<avg(a->bench_merged)
      <<" culled_components_avg="<<avg(a->bench_culled)<<" cylinder_lod_components_avg="<<avg(a->bench_cylinder_lod)
      <<" upload_bytes_avg="<<avg(a->bench_upload_bytes)<<" reused_bytes_avg="<<avg(a->bench_reused_bytes)
      <<" tris_avg="<<avg(a->bench_triangles)<<" draws_avg="<<avg(a->bench_draws);
    if(!a->session.editing()){
        unsigned grounded=0,sides=0;double max_side=0,max_bump=0;
        for(const auto& w:a->session.vehicle().wheels()){
            grounded+=w.contact;sides+=w.side_contact;max_side=std::max(max_side,w.side_penetration);max_bump=std::max(max_bump,w.bump_penetration);
        }
        o<<" wheel_grounded_last="<<grounded<<" wheel_side_last="<<sides<<" wheel_side_depth_last="<<max_side<<" wheel_bump_last="<<max_bump;
    }
    return str(env,o.str());
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkClose(JNIEnv*,jclass,jlong handle,jlong live){
    if(auto* a=get(handle)){a->gpu.release();a->renderer.release();delete a;}
    // Swap interval belongs to the EGL surface, not the benchmark App.
    if(auto* a=get(live)){a->cap=-1;a->swap=-1;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_audioSample(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);if(!a)return 0;
    try{
        play::AudioFrame audio;audio.cues=a->audio_cues;audio.engine=a->audio_engine;a->audio_cues=0;
        if(a->session.editing()){a->audio_presentation.reset();a->audio_vehicle=0;a->audio_module_tick.reset();return 0;}
        const auto read_equipment=[](const physics::Vehicle& vehicle){
            std::vector<play::AudioEquipment> modules;modules.reserve(128);
            for(auto id:vehicle.winch_ids())if(auto w=vehicle.winch_state(id)){
                if(modules.size()>=128)break;
                modules.push_back({id,w->cargo,w->length,w->attached,false});
            }
            for(auto id:vehicle.gripper_ids())if(auto g=vehicle.grip_state(id)){
                if(modules.size()>=128)break;
                modules.push_back({id,g->cargo,0,false,false});
            }
            for(const auto& m:vehicle.mechanism_states()){
                if(modules.size()>=128)break;
                modules.push_back({m.part,0,m.position,true,false});
            }
            return modules;
        };
        std::vector<play::AudioEquipment> modules;
        bool sample_equipment=true;
        if(const auto& lan=a->session.lan()){
            if(!lan->audio_ready()){a->audio_presentation.reset();a->audio_module_tick.reset();return 0;}
            if(a->audio_recoveries!=lan->recoveries()){
                a->audio_recoveries=lan->recoveries();a->audio_presentation.reset();a->audio_module_tick.reset();
            }
            if(lan->roster())a->audio_presentation.roster(*lan->roster(),lan->player(),[&](physics::PlayerId id){
                const auto source=lan->audio_source(id);
                return source?play::audio_location(*source,lan->camera.target,lan->camera.yaw):play::AudioLocation{};
            },audio);
            if(lan->cargo())a->audio_presentation.cargo(*lan->cargo(),audio);
            lan->audio_rolling(audio);
            sample_equipment=lan->roster()&&lan->roster()->sounds.empty()&&lan->modules()&&a->audio_module_tick!=lan->modules()->tick;
            if(sample_equipment){
                a->audio_module_tick=lan->modules()->tick;
                for(const auto& m:lan->modules()->entries){
                    const bool winch=m.kind==net::ModuleKind::winch;
                    const bool actuator=m.kind==net::ModuleKind::servo||m.kind==net::ModuleKind::piston;
                    modules.push_back({m.part,m.cargo,m.position,actuator||(winch&&m.cargo!=0),false});
                }
            }
        }else{
            const auto selected=a->session.convoy()?a->session.convoy()->selected():0u;
            if(selected!=a->audio_vehicle){a->audio_presentation.reset_equipment();a->audio_vehicle=selected;}
            modules=read_equipment(a->session.vehicle());
            const auto* arena=a->session.convoy()?&a->session.convoy()->arena():a->session.match()?&a->session.match()->arena():nullptr;
            if(arena&&(!a->session.match()||a->session.match()->stats().result==play::MatchResult::running)){
                const auto local=selected?selected:1u;
                const auto& camera=a->session.camera();
                for(const auto& [id,v]:arena->vehicles())if(id!=local){
                    const auto at=play::audio_location(v.body().pose().center,camera.target,camera.yaw);
                    if(!v.wheels().empty()&&v.cab_operational()){
                        auto velocity=v.body().velocity();velocity.y=0;
                        play::rolling_source(audio,physics::norm(velocity),at);
                    }
                    a->audio_presentation.remote_equipment(id,read_equipment(v),at,audio);
                }
            }
        }
        if(sample_equipment)a->audio_presentation.equipment(std::move(modules),audio);
        if((audio.cues&(play::AudioFrame::success|play::AudioFrame::failure))!=0){audio.engine=0;audio.rolling=0;}
        return static_cast<jlong>(audio.packed());
    }catch(...){a->audio_presentation.reset();a->audio_module_tick.reset();return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_suspendNetwork(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle))a->session.suspend_network();
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportJournal(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);
    try{return str(env,a?a->journal.snapshot():"No session");}catch(...){return str(env,"ERROR: journal export");}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorCommand(JNIEnv* env,jclass,jlong handle,jstring command,jstring payload){
    auto* a=get(handle);if(!a||!command||!payload)return str(env,"Invalid command");
    if(env->GetStringUTFLength(command)>64||env->GetStringUTFLength(payload)>static_cast<jsize>(cv::json::max_bytes))return str(env,"Command too large");
    const char* cmd=env->GetStringUTFChars(command,nullptr);
    if(!cmd)return nullptr;
    const char* data=env->GetStringUTFChars(payload,nullptr);
    if(!data){env->ReleaseStringUTFChars(command,cmd);return nullptr;}
    std::string result;
    try{
        const bool previous=a->session.editing();const auto rev=a->session.terrain_revision();
        const std::string_view action(cmd);
        if(action=="replay_status")result=a->recording.status();
        else if(action=="replay_auto"){
            a->replay_auto=std::string_view(data)=="1";
            if(!a->replay_auto&&a->recording.automatic()&&!a->lan_replay_tick)a->recording.stop();
            result=a->recording.status();
        }
        else if(action=="replay_lan_auto"){
            a->lan_replay_auto=std::string_view(data)=="1";
            if(!a->lan_replay_auto&&a->recording.automatic()&&a->lan_replay_tick)a->recording.stop();
            result=a->recording.status();
        }
        else if(action=="replay_start"){
            const auto& lan=a->session.lan();
            if(previous||a->session.draft_trial_active())result="Local driving session required";
            else if(lan&&!lan->replay_ready())result="Wait for synchronized LAN scene";
            else if(!a->start_replay(false))result="Recording active or unsaved";
            else result=a->recording.status();
        }
        else if(action=="replay_stop"){
            const auto& lan=a->session.lan();
            if(lan&&lan->roster()&&lan->roster()->competition!=net::Competition::none&&lan->roster()->phase==net::MatchPhase::running)a->lan_round_capture.mark(lan->roster()->round);
            a->recording.stop();result=a->recording.status();
        }
        else if(action=="replay_ack"){
            std::uint64_t id=0;std::string_view value(data);
            auto parsed=std::from_chars(value.data(),value.data()+value.size(),id);
            result=parsed.ec==std::errc{}&&parsed.ptr==value.data()+value.size()&&a->recording.acknowledge(id)?"OK":"Invalid replay acknowledgment";
        }
        else if(action=="career_ack")result=a->results.ack(data)?"OK":"Invalid result acknowledgment";
        else{
            a->collect_results();a->finish_automatic();
            if(action=="career_pending")result=a->results.pending();
            else if(action=="edit"&&!previous&&a->results.backpressure())result="Save pending results before starting another run";
            else{
                result=a->session.command(cmd,data);
                if(result=="OK PLAY"){
                    a->results.new_run();a->recording.stop();a->lan_replay_tick.reset();a->lan_round_capture.reset();
                    if(a->replay_auto&&!a->session.lan()&&!a->session.draft_trial_active())a->start_replay(true);
                }else if(result=="OK EDIT")a->recording.stop();
                else if(auto event=a->results.observe(result);!event.empty())result=std::move(event);
                if(previous!=a->session.editing()||rev!=a->session.terrain_revision()){a->reset_clock();log(*a,result);}
            }
        }
        if(action=="lan_join"||action.starts_with("lan_join_")){
            // Fixed stage/result strings only: never log the payload, IP, room code or design.
            if(action!="lan_join_poll"||result!=a->last_join_stage)log(*a,"network_join stage="+result);
            a->last_join_stage=result;
        }
    }catch(...){result="Editor error";if(std::string_view(cmd).starts_with("lan_join")){a->session.command("lan_join_cancel");log(*a,"network_join stage=internal_error");}}
    env->ReleaseStringUTFChars(payload,data);env->ReleaseStringUTFChars(command,cmd);
    return str(env,result);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_mapHud(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return str(env,"");
    try{return str(env,a->session.map_hud());}catch(...){return str(env,"");}
}
extern "C" JNIEXPORT jint JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorUiState(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);return a?static_cast<jint>(a->session.editor_ui_state()):0;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorTap(JNIEnv* env,jclass,jlong handle,jfloat x,jfloat y,jfloat aspect){
    auto* a=get(handle);if(!a)return str(env,"No session");
    try{return str(env,a->session.tap(x,y,aspect));}catch(...){return str(env,"Editor error");}
}
// Background file validation: no live App, GL state, or career data.
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_inspectReplayArchive(JNIEnv* env,jclass,jbyteArray bytes){
    if(!bytes)return nullptr;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return nullptr;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return nullptr;
        auto archive=replay::Archive::decode(data);
        if(!archive)return nullptr;
        const auto& timeline=archive->timeline;
        return str(env,"REPLAY1\tREADY\t1\t"+std::to_string(timeline.count())+"\t"+
            std::to_string(timeline.duration())+"\t"+std::to_string(size)+"\t"+std::to_string(timeline.missed())+"\t0");
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_loadReplay(JNIEnv* env,jclass,jlong handle,jbyteArray bytes,jint count,jlong duration,jlong missed){
    auto* a=get(handle);
    if(!a||!bytes||!a->session.replay_allowed()||a->recording.active()||a->playback||count<1||duration<0||missed<0)return JNI_FALSE;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return JNI_FALSE;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        auto archive=replay::Archive::decode(data);
        if(!archive||archive->timeline.count()!=static_cast<std::size_t>(count)||archive->timeline.duration()!=static_cast<std::uint64_t>(duration)||archive->timeline.missed()!=static_cast<std::uint64_t>(missed))return JNI_FALSE;
        // CRP1 has an explicitly neutral terrain; CRP2 owns recorded terrain.
        // On exit the renderer reloads the untouched garage terrain.
        a->uploaded_terrain=UINT64_MAX;
        if(!a->renderer.set_terrain(archive->ground,120))return JNI_FALSE;
        a->playback.emplace(std::move(*archive));a->replay_frame_last={};
        return JNI_TRUE;
    }catch(...){a->playback.reset();return JNI_FALSE;}
}
// Shared override used by preview and offline export. Java owns the path;
// native validates every pose before using it for a projection matrix.
namespace {
bool replay_camera_override(JNIEnv* env,jdoubleArray values,render::OrbitCamera& camera){
    if(!values)return true;
    if(env->GetArrayLength(values)!=7)return false;
    jdouble pose[7]{};env->GetDoubleArrayRegion(values,0,7,pose);
    if(env->ExceptionCheck())return false;
    camera.target={pose[0],pose[1],pose[2]};camera.yaw=pose[3];camera.pitch=pose[4];camera.distance=pose[5];camera.fov=pose[6];
    return replay::valid_camera(camera);
}
}
// Isolated encoder context owned by the Java export worker, no live App.
namespace {
struct ReplayVideo {
    replay::Playback playback;
    render::GlesRenderer renderer;
    explicit ReplayVideo(replay::Archive archive):playback(std::move(archive)){}
};
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_open(JNIEnv* env,jclass,jbyteArray bytes){
    if(!bytes)return 0;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return 0;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return 0;
        auto archive=replay::Archive::decode(data);if(!archive)return 0;
        auto video=std::make_unique<ReplayVideo>(std::move(*archive));
        try{
            if(!video->renderer.initialize()||!video->renderer.set_terrain(video->playback.ground(),120)){video->renderer.release();return 0;}
        }catch(...){video->renderer.release();return 0;}
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(video.release()));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_render(JNIEnv* env,jclass,jlong owner,jint width,jint height,jlong time,jboolean coil,jboolean material,jboolean texture,jboolean models,jboolean fxaa,jint brightness,jint msaa,jdoubleArray camera_override){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video||time<0||static_cast<std::uint64_t>(time)>video->playback.duration()||
        brightness<80||brightness>120||(msaa!=0&&msaa!=2&&msaa!=4)||
        !((width==640&&height==360)||(width==1280&&height==720)||(width==1920&&height==1080)))return JNI_FALSE;
    try{
        auto& player=video->playback;
        if(!player.select(static_cast<std::uint64_t>(time),true,coil==JNI_TRUE?render::SpringStyle::coil:render::SpringStyle::simple,0,0,1,0,0,models==JNI_TRUE))return JNI_FALSE;
        auto camera=player.camera();
        if(!replay_camera_override(env,camera_override,camera))return JNI_FALSE;
        auto matrix=camera.matrix(double(width)/height);if(!matrix)return JNI_FALSE;
        auto result=video->renderer.render(player.batches(),*matrix,width,height,100,true,material==JNI_TRUE,fxaa==JNI_TRUE,texture==JNI_TRUE,brightness,msaa);
        // Exports are explicit quality requests; never silently degrade them.
        return result&&!result->post_fallback&&!result->msaa_fallback&&!result->scale_fallback&&
            result->texture==bool(texture)&&result->fxaa==bool(fxaa)&&result->brightness==brightness&&result->samples==msaa&&
            result->render_width==width&&result->render_height==height?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_audioTrack(JNIEnv* env,jclass,jlong owner,jlong start,jlong end){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video||start<0||end<=start||static_cast<std::uint64_t>(end)>video->playback.duration()||end-start>120000000)return nullptr;
    try{
        const auto track=video->playback.audio_track(static_cast<std::uint64_t>(start),static_cast<std::uint64_t>(end));
        std::vector<jlong> values;values.reserve(track.size());
        for(auto value:track)values.push_back(static_cast<jlong>(value));
        auto out=env->NewLongArray(static_cast<jsize>(values.size()));
        if(out&&!values.empty())env->SetLongArrayRegion(out,0,static_cast<jsize>(values.size()),values.data());
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_close(JNIEnv*,jclass,jlong owner){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(video){video->renderer.release();delete video;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayAudio(JNIEnv*,jclass,jlong handle,jlong from,jlong time){
    auto* a=get(handle);
    if(!a||!a->playback||from<-1||time<0)return 0;
    return static_cast<jlong>(a->playback->audio_between(static_cast<std::int64_t>(from),static_cast<std::uint64_t>(time)));
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_stepReplay(JNIEnv*,jclass,jlong handle,jlong time,jint direction){
    auto* a=get(handle);if(!a||!a->playback||time<0)return -1;
    return static_cast<jlong>(a->playback->step(static_cast<std::uint64_t>(time),direction));
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_closeReplay(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle);a&&a->playback){
        a->playback.reset();a->uploaded_terrain=UINT64_MAX;
        a->replay_frame_last={};a->reset_clock();
    }
}
extern "C" JNIEXPORT jdoubleArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayCameraPose(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->playback)return nullptr;
    const auto& camera=a->playback->camera();
    const jdouble pose[]={camera.target.x,camera.target.y,camera.target.z,camera.yaw,camera.pitch,camera.distance,camera.fov};
    auto result=env->NewDoubleArray(7);
    if(result)env->SetDoubleArrayRegion(result,0,7,pose);
    return result;
}
static jlongArray replay_context_values(JNIEnv* env,const replay::Sample* sample,bool empty_if_missing){
    if(!sample||(!sample->roster&&!sample->cargo&&!sample->local&&!sample->ai))return empty_if_missing?env->NewLongArray(0):nullptr;
    try{
        const auto* r=sample->roster?&*sample->roster:nullptr;const auto* c=sample->cargo?&*sample->cargo:nullptr;
        std::vector<jlong> values{r?static_cast<jlong>(r->competition):-1,r?static_cast<jlong>(r->phase):0,r?r->round:0,r?static_cast<jlong>(r->elapsed):0,r?r->capture.first:0,r?r->capture.second:0,r?r->capture.occupancy:0,r?r->countdown:0,c?c->completed:0,c?c->total:0,c?static_cast<jlong>(c->result):-1,r?static_cast<jlong>(r->members.size()):0,sample->viewer.value_or(0)};
        if(r)for(const auto& m:r->members){values.push_back(m.id);values.push_back(m.team);values.push_back(m.alive?1:0);values.push_back(m.checkpoints);values.push_back(m.finish_tick);}
        if(sample->local){const auto& o=*sample->local;values={-2,static_cast<jlong>(o.kind),static_cast<jlong>(o.result),o.completed,o.total,static_cast<jlong>(o.elapsed_ticks),static_cast<jlong>(o.score),static_cast<jlong>(o.medal)};}
        if(sample->convoy){const auto& d=*sample->convoy;
            for(const auto v:{d.flags,d.selected,d.credits,d.services,d.switches,d.service,d.staging,d.relay_vehicle,d.cargo_owner,d.states})values.push_back(v);
            for(const auto& point:d.waypoints){values.push_back(point?1:0);values.push_back(point?static_cast<jlong>(std::llround(point->x)):0);values.push_back(point?static_cast<jlong>(std::llround(point->z)):0);}
        }
        if(sample->details.condition){
            const auto& condition=*sample->details.condition;
            for(double integrity:condition.integrity)values.push_back(static_cast<jlong>(std::llround(integrity*100)));
            values.push_back(static_cast<jlong>(std::ceil(std::max(0.0,condition.maintenance_damage-1e-8))));
            values.push_back(condition.overhaul_price);
        }
        if(sample->ai){const auto& m=*sample->ai;values={-3,m.mode,m.result,m.ticks,m.friendly,m.enemy,m.progress,m.opponent_progress,m.gates,m.finish,m.opponent_finish,m.countdown,m.first_score,m.second_score,m.occupancy,m.done,m.total,m.credits,m.services,m.layout};}
        auto out=env->NewLongArray(static_cast<jsize>(values.size()));if(out)env->SetLongArrayRegion(out,0,static_cast<jsize>(values.size()),values.data());return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayContext(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->playback)return nullptr;
    return replay_context_values(env,a->playback->context(),false);
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_context(JNIEnv* env,jclass,jlong owner){
    const auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video)return nullptr;
    return replay_context_values(env,video->playback.context(),true);
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frameReplay(JNIEnv* env,jclass,jlong handle,jint width,jint height,jlong time,jboolean original,jfloat yaw,jfloat pitch,jfloat zoom,jfloat dx,jfloat dz,jboolean coil,jint cap,jint scale,jboolean linear,jboolean material,jboolean fxaa,jboolean texture,jint brightness,jint samples,jboolean models,jint vegetation_quality,jdoubleArray camera_override){
    auto* a=get(handle);if(!a||!a->playback||width<=0||height<=0||time<0)return JNI_FALSE;
    try{
        if(cap>0&&diagnostics::valid_fps_cap(cap)&&a->replay_frame_last!=Clock::time_point{})
            std::this_thread::sleep_until(a->replay_frame_last+std::chrono::nanoseconds(1000000000/cap));
        a->replay_frame_last=Clock::now();
        auto& player=*a->playback;
        if(!player.select(static_cast<std::uint64_t>(time),original==JNI_TRUE,coil==JNI_TRUE?render::SpringStyle::coil:render::SpringStyle::simple,yaw,pitch,zoom,dx,dz,models==JNI_TRUE))return JNI_FALSE;
        auto camera=player.camera();
        if(!replay_camera_override(env,camera_override,camera))return JNI_FALSE;
        auto matrix=camera.matrix(double(width)/height);
        if(!matrix)return JNI_FALSE;
        a->renderer.set_vegetation_quality(static_cast<unsigned>(vegetation_quality));
        return a->renderer.render(player.batches(),*matrix,width,height,std::clamp(static_cast<int>(scale),50,100),
            linear==JNI_TRUE,material==JNI_TRUE,fxaa==JNI_TRUE,texture==JNI_TRUE,std::clamp(static_cast<int>(brightness),80,120),samples==2||samples==4?samples:0)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_checkpointReplay(JNIEnv* env,jclass,jlong handle,jlong serial,jint first){
    auto* a=get(handle);if(!a||serial<=0||first<0)return nullptr;
    try{
        auto bytes=a->recording.checkpoint(static_cast<std::uint64_t>(serial),static_cast<std::size_t>(first));
        if(!bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportReplay(JNIEnv* env,jclass,jlong handle,jlong serial){
    auto* a=get(handle);if(!a||serial<=0)return nullptr;
    try{
        auto bytes=a->recording.archive(static_cast<std::uint64_t>(serial));if(!bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportBlueprint(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.save();if(!bytes||bytes->size()>cv::json::max_bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportRecoveryDraft(JNIEnv* env,jclass,jlong handle,jboolean maps){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.recovery_snapshot(maps==JNI_TRUE);
        if(!bytes||bytes->empty()||bytes->size()>cv::json::max_bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_validateLibraryPayload(JNIEnv* env,jclass,jboolean maps,jbyteArray bytes){
    if(!bytes)return JNI_FALSE;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<=0||static_cast<std::size_t>(size)>cv::json::max_bytes)return JNI_FALSE;
        std::string data(static_cast<std::size_t>(size),'\0');
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        if(maps){cv::maps::Editor scratch;return scratch.import(data)?JNI_TRUE:JNI_FALSE;}
        cv::editor::Editor scratch;return scratch.load(data)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_importBlueprint(JNIEnv* env,jclass,jlong handle,jbyteArray bytes){
    auto* a=get(handle);if(!a||!bytes)return JNI_FALSE;
    try{
        auto size=env->GetArrayLength(bytes);
        if(size<=0||static_cast<std::size_t>(size)>cv::json::max_bytes)return JNI_FALSE;
        std::string data(static_cast<std::size_t>(size),'\0');
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        return a->session.load(data)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportSharedRoom(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.shared_checkpoint();if(!bytes||bytes->size()>cv::net::room_checkpoint_limit)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_sharedRoomRevision(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);
    return a?static_cast<jlong>(a->session.shared_checkpoint_revision()):0;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_restoreSharedRoom(JNIEnv* env,jclass,jlong handle,jbyteArray bytes,jint port,jstring invitation){
    auto* a=get(handle);if(!a||!bytes||!invitation||port<1024||port>65535||env->GetStringUTFLength(invitation)>64)return JNI_FALSE;
    const char* code=env->GetStringUTFChars(invitation,nullptr);if(!code)return JNI_FALSE;
    bool ok=false;
    try{
        auto size=env->GetArrayLength(bytes);
        if(size>0&&static_cast<std::size_t>(size)<=cv::net::room_checkpoint_limit){
            std::string data(static_cast<std::size_t>(size),'\0');
            env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
            if(!env->ExceptionCheck())ok=a->session.restore_shared(data,static_cast<std::uint16_t>(port),code);
        }
    }catch(...){}
    env->ReleaseStringUTFChars(invitation,code);return ok?JNI_TRUE:JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_orientationCatalog(JNIEnv* env,jclass){
    std::string out;
    for(const auto& basis:cv::domain::bases){
        if(!out.empty())out+='\n';
        bool first=true;
        for(const auto& axis:{basis.x,basis.y,basis.z})
            for(int v:{axis.x,axis.y,axis.z}){
                if(!first)out+='\t';
                first=false;out+=std::to_string(v);
            }
    }
    return str(env,out);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_catalog(JNIEnv* env,jclass){
    std::string out;
    for(const auto& part:cv::domain::specs){
        const char* category=part.has(cv::domain::Flag::wheel)||part.has(cv::domain::Flag::wheel_mount)||part.power>0?"Drive and wheels":part.has(cv::domain::Flag::weapon)||part.armor>0?"Combat and armor":!part.logic.empty()?"Sensors and logic":!part.actuator.empty()||!part.equipment.empty()||part.has(cv::domain::Flag::freight)||part.has(cv::domain::Flag::coupler)?"Mechanisms and freight":part.has(cv::domain::Flag::electric)||part.capacity>0||part.generation>0||part.draw>0?"Power and electricity":"Structure and cab";
        out+=part.id;out+='\t';out+=part.name;out+='\t';out+=category;out+='\t';out+=std::to_string(part.size.x)+"×"+std::to_string(part.size.y)+"×"+std::to_string(part.size.z);out+='\t';out+=std::to_string(part.mass);out+='\n';
    }
    return str(env,out);
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryCatalog(JNIEnv* env,jclass cls){
    // Reuse the exact normal catalog order; only gallery adds hybrid rows.
    auto base=Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_catalog(env,cls);
    if(!base)return nullptr;
    const char* text=env->GetStringUTFChars(base,nullptr);if(!text)return nullptr;
    std::string out(text);env->ReleaseStringUTFChars(base,text);env->DeleteLocalRef(base);
    for(const auto& item:render::gallery_hybrid){
        out+=item.id;out+='\t';out+=item.name;out+="\tMechanisms and freight\t";out+=item.dimensions;out+="\t0\n";
    }
    return str(env,out);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_discoverLan(JNIEnv* env,jclass,jstring destinations,jobject cancel_token){
    // Scan-owned cancellation token; no renderer or simulation state.
    if(!cancel_token)return str(env,"ERROR: discovery token unavailable");
    auto token_class=env->GetObjectClass(cancel_token);
    if(!token_class)return nullptr;
    auto get=env->GetMethodID(token_class,"get","()Z");
    env->DeleteLocalRef(token_class);
    if(!get)return nullptr;
    const auto cancelled=[&]{return env->ExceptionCheck()||env->CallBooleanMethod(cancel_token,get)==JNI_TRUE||env->ExceptionCheck();};
    const auto cancelled_result=[&]()->jstring{return env->ExceptionCheck()?nullptr:str(env,"CANCELLED");};
    try{
        cv::net::SocketRuntime runtime;if(!runtime.ready())return str(env,"ERROR: network unavailable");
        std::random_device random;const auto nonce=(std::uint64_t(random())<<32)^std::uint64_t(random());
        auto probe=cv::net::DiscoveryProbe::create(nonce?nonce:1);
        if(!probe)return str(env,"ERROR: discovery socket unavailable");
        std::string extra;
        if(destinations&&env->GetStringUTFLength(destinations)<=128){
            const char* data=env->GetStringUTFChars(destinations,nullptr);
            if(!data)return nullptr;
            extra=data;env->ReleaseStringUTFChars(destinations,data);
        }
        const auto targets=net::discovery_destinations(extra);
        bool sent=false;
        const auto query=[&]{
            for(const auto& ip:targets){
                if(cancelled())break;
                if(probe->query(ip))sent=true;
                if(probe->query(ip,net::editor_discovery_fallback_port))sent=true;
            }
        };
        const auto start=Clock::now();
        if(cancelled())return cancelled_result();
        query();
        unsigned rounds=1;
        while(Clock::now()-start<std::chrono::milliseconds(750)){
            if(cancelled())return cancelled_result();
            probe->poll();
            if(rounds<3&&Clock::now()-start>=std::chrono::milliseconds(250*rounds)){
                ++rounds;query();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if(cancelled())return cancelled_result();
        if(!sent)return str(env,"ERROR: discovery send failed");
        probe->poll();std::string out;
        for(const auto& room:probe->rooms()){
            const auto& info=room.info;
            out+=room.ip+"\t"+std::to_string(info.tcp_port)+"\t"+std::to_string(info.players)+"\t"+std::to_string(info.capacity)+"\t"+(info.shared?"Shared editor":info.cooperative?"co-op":net::competition_name(info.competition))+"\t"+(info.code_required?"1":"0")+"\n";
        }
        return str(env,out);
    }catch(...){return str(env,"ERROR: discovery failed");}
}
