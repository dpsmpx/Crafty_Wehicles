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
