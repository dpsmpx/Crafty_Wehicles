#pragma once
#include "play_session.h"
#include "editor.h"
#include "map_editor.h"
#include "engineering_presets.h"
#include "match_session.h"
#include "convoy_session.h"
#include "lan_play.h"
#include "shared_editor.h"
#include <string_view>
#include <sstream>
#include <iomanip>
#include <locale>
#include "editor_geometry.h"
#include "editor_report.h"
namespace cv::editor {
// Owns both the editable design and a disposable simulation. Only the GL
// thread mutates it. Editor never writes into an active physical vehicle.
class Workbench {
    Editor editor_;
    std::optional<Editor> private_editor_;
    std::optional<net::SharedEditorRoom> shared_;
    bool shared_auto_{};
    std::string shared_submitted_;
    std::chrono::steady_clock::time_point shared_due_{};
    maps::Editor map_editor_;
    std::optional<std::string> map_identity_cache_;
    bool map_enabled_=false,map_editing_=false;
    std::string last_draft_trial_;
    std::optional<Design> last_draft_trial_design_;
    std::uint64_t draft_trial_serial_{};
    bool draft_trial_has_ticks_{};
    render::OrbitCamera map_camera_;
    Ground edit_ground_,map_ground_;
    std::uint64_t terrain_revision_=1;
    std::string map_tool_="select";
    Surface map_surface_=Surface::asphalt;
    unsigned map_brush_=0;
    unsigned map_height_radius_=0;
    double map_height_step_=0.5,map_level_height_=0;
    bool map_grid_=false;
    std::string apply_map_brush(Vec3 p);
    void focus_map(Vec3 point,double distance,double pitch);
    std::optional<maps::Selection> map_selected_;
    std::optional<Vec3> bridge_start_;
    maps::PreviewCache map_preview_,map_stage_preview_;
    std::optional<Vec3> map_stage_point_;
    std::optional<maps::Editor> map_stage_candidate_;
    bool bridge_waiting_second_=false;
    std::optional<maps::LinkEndpoint> link_start_;
    std::optional<std::size_t> map_link_selected_;
    bool link_waiting_second_=false;
    std::optional<maps::LinkEndpoint> move_start_;
    bool move_waiting_destination_=false;
    void clear_map_stage();
    bool map_link_tool()const;
    std::string stage_map_link(maps::LinkEndpoint endpoint);
    bool map_transform_tool()const;
    const char* map_transform_source_hint()const;
    const char* map_transform_locked_hint()const;
    const char* map_transform_destination_hint()const;
    std::string start_map_move(std::optional<maps::Selection> hit);
    std::string stage_map_move(Vec3 p);
    bool map_place_tool()const;
    std::string stage_map_point(Vec3 p);
    play::Session session_;
    std::string lesson_; // active disposable local lesson; never serialized into a map
    std::string career_map_; // identity captured at successful local play admission
    std::optional<play::MatchSession> match_;
    std::optional<play::ConvoySession> convoy_;
    std::optional<play::LanPlay> lan_;
    // Socket/runtime and staged game live on the GL owner, but no network wait is blocking.
    // The draft stays untouched until explicit commit after the first validated snapshot.
    struct PendingJoin {
        std::unique_ptr<net::SocketRuntime> runtime;
        std::optional<net::TcpSocket> socket;
        std::optional<play::LanPlay> candidate;
        std::optional<net::SharedEditorRoom> shared_candidate;
        bool shared_mode{};
        std::string ip,code;
        std::uint16_t port{};
        bool tcp_pending{};
        std::string stage="LAN JOIN TCP";
        std::chrono::steady_clock::time_point deadline;
        ~PendingJoin(){
            if(candidate)candidate->suspend();
            if(shared_candidate)shared_candidate->close();
            if(!code.empty())OPENSSL_cleanse(code.data(),code.size());
        }
    };
    std::unique_ptr<PendingJoin> pending_join_;
    std::string join_failure(const char* reason);
    std::string begin_join(std::string_view payload,bool shared_mode=false);
    std::string poll_join();
    std::string commit_join();
    render::OrbitCamera edit_camera_;
    render::Batches cache_;
    bool editing_=false,dirty_=true;
    Tool tool_=Tool::select;
    std::string part_="block";
    unsigned orientation_=0;
    int layer_=0;
    std::optional<Selection> selected_;
    std::optional<Id> beam_start_;
    frame::Flex pending_flex_;
    frame::Material beam_material_=frame::Material::steel;
    frame::Section beam_section_=frame::Section::standard;
    bool grid_=true,mirror_=false,multi_=false;
    bool engineering_overlay_=false;
    std::optional<Design> engineering_overlay_design_;
    std::optional<engineering::Diagnostics> engineering_overlay_stats_;
    std::set<Selection> group_;
    std::optional<Editor> group_candidate_;
    std::optional<Design> group_base_;
    bool group_preview_copy_{},group_preview_erase_{};
    std::set<Selection> group_removed_;
    bool precise_placement_{};
    std::optional<Cell> placement_pending_;
    Fault placement_fault_=Fault::none;
    static constexpr Vec3 lift_{0,0.5,0};
    // Draft/tool changes invalidate the staged coordinates.
    void invalidate();
    std::string stage_group(const std::set<Selection>& selection,Cell delta,bool copy,unsigned rotation=0,Cell pivot={});
    std::string stage_erase();
    std::string stage_placement(Cell at);
    std::string confirm_placement();
    std::string tap_place(Cell at);
    void stop_shared_auto();
    bool pull_shared();
    void sync_shared();
    void clear_selection();
    std::string apply(Fault f);
    void map_changed();
    // Diagram lives above the design so the support outline remains readable
    // through opaque chassis geometry. It is not a collider or pick target.
    void append_engineering_overlay();
    void rebuild();
    Fault place(Cell p);
public:
    render::SpringStyle spring_style=render::SpringStyle::simple;
    bool detailed_models=false;
    void set_detailed_models(bool enabled){if(detailed_models!=enabled){detailed_models=enabled;dirty_=true;}}
    explicit Workbench(play::Session s):session_(std::move(s)){
        Design d;d.blocks=session_.vehicle().design();editor_.set_design(std::move(d));
        edit_camera_.distance=12;edit_camera_.pitch=0.65;edit_camera_.target={0,1,0};
        map_camera_.distance=32;map_camera_.pitch=0.85;map_camera_.target={0,0,15};
        map_changed();
    }
    static std::optional<Workbench> create(){auto s=play::Session::create();if(!s)return std::nullopt;return Workbench(std::move(*s));}
    bool editing()const{return editing_;}
    bool draft_trial_active()const{return !editing_&&!lan_&&!match_&&!convoy_&&session_.draft_trial().has_value();}
    bool automatic_draft_trial()const{return draft_trial_active()&&session_.draft_trial()->automatic;}
    std::string draft_trial_report()const;
    bool replay_allowed()const{return editing_&&!map_editing_&&!shared_&&!pending_join_;}
    bool lesson_complete()const;
    std::string lesson_hint()const;
    const Design& design()const{return editor_.design();}
    const std::optional<Selection>& selected()const{return selected_;}
    bool map_editing()const{return map_editing_;}
    // Compact presentation-only snapshot. Keep in sync with Android EditorUiState.
    // Called on the GL owner thread, never derived from translated command text.
    enum EditorUiFlag : std::uint32_t {
        ui_edit=1u,ui_map=2u,ui_preview=4u,ui_valid=8u,ui_selection=16u,
        ui_beam=32u,ui_part=64u,ui_undo=128u,ui_redo=256u,ui_group=512u,
        ui_precise=1024u,ui_map_object=2048u,ui_group_preview=4096u,ui_erase_preview=8192u
    };
    // Read-only, compact map HUD snapshot; no world compilation, serialization
    // of the map, or history mutation. The Android UI translates stable keys.
    std::string map_hud()const;
    std::uint32_t editor_ui_state()const;
    // Read-only structured inspector, queried on demand on the GL owner thread.
    std::string selection_inspector()const;
    std::string shared_status()const{return shared_?shared_->status()+(shared_auto_?" | AUTO ON":" | AUTO OFF"):std::string{};}
    std::uint64_t terrain_revision()const{return terrain_revision_;}
    const std::optional<maps::Mission>& mission()const{static const std::optional<maps::Mission> empty;return lan_?empty:convoy_?convoy_->mission():match_?empty:session_.mission();}
    const std::optional<VehicleReport>& report()const{static const std::optional<VehicleReport> empty;return lan_?empty:convoy_?convoy_->report():match_?match_->report():session_.report();}
    const std::optional<play::Training>& training()const{static const std::optional<play::Training> empty;return (lan_||convoy_||match_)?empty:session_.training();}
    const std::optional<play::CombinedObjective>& combined()const{static const std::optional<play::CombinedObjective> empty;return (lan_||convoy_||match_)?empty:session_.combined();}
    const std::optional<play::MatchSession>& match()const{return match_;}
    const std::optional<play::ConvoySession>& convoy()const{return convoy_;}
    const std::optional<play::LanPlay>& lan()const{return lan_;}
    void suspend_network();
    unsigned selected_group()const{return convoy_?1:match_?match_->selected_group():session_.selected_group();}
    render::OrbitCamera& camera(){return editing_?(map_editing_?map_camera_:edit_camera_):(lan_?lan_->camera:convoy_?convoy_->camera:match_?match_->camera:session_.camera);}
    const Ground& ground()const{return editing_?(map_editing_?map_ground_:edit_ground_):(lan_?lan_->ground():convoy_?convoy_->ground():match_?match_->ground():session_.ground());}
    const Vehicle& vehicle()const{return convoy_?convoy_->vehicle():match_?match_->vehicle():session_.vehicle();}
    // Presentation token binds equipment actions to the current controlled vehicle.
    // No new wire protocol or remote authorization: existing commands validate
    // all physics and server permissions after this additional local guard.
    std::string equipment_ui_context()const;
    unsigned equipment_ui_aux()const;
    static bool equipment_ui_allowed(std::string_view kind,std::string_view action);
    // Android HUD capabilities; separate from gameplay commands and permissions.
    enum GameUiFlag : std::uint32_t {
        hud_driving=1u,hud_lan=2u,hud_host=4u,hud_competitive=8u,hud_pulse=16u,
        hud_fleet=32u,hud_match=64u,hud_service=128u,hud_mission=256u,
        hud_training=512u,hud_lesson=1024u,hud_guide=2048u,hud_draft_trial=4096u,hud_auto_trial=8192u,hud_sandbox=16384u,hud_tanks=32768u,
        hud_turret=65536u,hud_camera_aim=131072u,hud_target_lock=262144u,hud_scope=524288u,hud_tank_review=1048576u
    };
    std::uint32_t game_ui_flags()const;
    void camera_input(double yaw,double pitch,double zoom){
        if(editing_||lan_||convoy_){camera().orbit(yaw,pitch);camera().zoom(zoom);}
        else if(match_)match_->camera_input(yaw,pitch,zoom);
        else session_.camera_input(yaw,pitch,zoom);
    }
    const render::OrbitCamera& view_camera(){
        if(editing_||lan_||convoy_)return camera();
        return match_?match_->view_camera():session_.view_camera();
    }
    void resume(){if(lan_)lan_->resume();else if(convoy_)convoy_->resume();else if(match_)match_->resume();else session_.resume();}
    std::optional<play::Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input,bool record_scene=false,render::Batches* reuse=nullptr){
        if(editing_){
            if(shared_)sync_shared();
            if(dirty_)rebuild();
            // The editor cache remains owned by the editor. Copy into the
            // caller's reusable capacity, never borrow a mutable snapshot.
            if(reuse){*reuse=cache_;return play::Frame{0,0,0,std::move(*reuse)};}
            return play::Frame{0,0,0,cache_};
        }
        if(lan_){
            lan_->spring_style=spring_style;lan_->detailed_models=detailed_models;const auto before=lan_->terrain_generation();
            auto f=lan_->advance(elapsed,input,reuse,record_scene);
            if(before!=lan_->terrain_generation())++terrain_revision_;
            return f;
        }
        if(convoy_){convoy_->spring_style=spring_style;convoy_->detailed_models=detailed_models;return convoy_->advance(elapsed,input,record_scene,reuse);}
        if(match_){match_->spring_style=spring_style;match_->detailed_models=detailed_models;return match_->advance(elapsed,input,record_scene,reuse);}
        session_.spring_style=spring_style;session_.detailed_models=detailed_models;
        return session_.advance(elapsed,input,record_scene,reuse);
    }
private:
    std::optional<std::string> command_active(std::string_view action,std::string_view payload);
    std::optional<std::string> command_sessions(std::string_view action,std::string_view payload);
    std::optional<std::string> command_maps(std::string_view action,std::string_view payload);
    std::optional<std::string> command_launch(std::string_view action,std::string_view payload);
    std::optional<std::string> command_construction(std::string_view action,std::string_view payload);
public:
    std::string command(std::string_view action,std::string_view payload={}){
        if(auto result=command_active(action,payload))return std::move(*result);
        if(auto result=command_sessions(action,payload))return std::move(*result);
        if(auto result=command_maps(action,payload))return std::move(*result);
        if(auto result=command_launch(action,payload))return std::move(*result);
        if(auto result=command_construction(action,payload))return std::move(*result);
        return "Unknown editor command";
    }
    std::string tap(double x,double y,double aspect);
    // Only the authoritative, published draft is checkpointed. Restore starts
    // a new room/epoch; guest messages and keys are not restored.
    std::optional<std::string> shared_snapshot()const;
    std::optional<std::string> shared_checkpoint()const;
    std::uint64_t shared_checkpoint_revision()const;
    bool restore_shared(std::string_view bytes,std::uint16_t port,std::string_view code,std::string_view bind="0.0.0.0");
    // Recovery captures only a private editor; a pending join is not private.
    std::optional<std::string> recovery_snapshot(bool maps)const;
    std::optional<std::string> save()const{return shared_?std::nullopt:editor_.save();}
    bool load(std::string_view bytes){
        if(!editing_||shared_||!editor_.load(bytes))return false;
        clear_selection();return true;
    }
};
}

#include "workbench_map_tools.h"
#include "workbench_network_runtime.h"
#include "workbench_editor_render.h"
#include "workbench_ui_reports.h"
#include "workbench_placement.h"

#include "workbench_commands_active.h"
#include "workbench_commands_sessions.h"
#include "workbench_commands_maps.h"
#include "workbench_commands_launch.h"
#include "workbench_commands_construction.h"
