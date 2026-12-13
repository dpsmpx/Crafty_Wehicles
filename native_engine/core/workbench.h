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
    std::string apply_map_brush(Vec3 p){
        bool ok=false;
        if(map_tool_=="paint")ok=map_editor_.paint(p,map_surface_,map_brush_);
        else if(map_tool_=="raise"||map_tool_=="lower")ok=map_editor_.height(p,map_tool_=="raise"?map_height_step_:-map_height_step_,map_height_radius_);
        else if(map_tool_=="level")ok=map_editor_.height(p,map_level_height_,map_height_radius_,true);
        else if(map_tool_=="rock_outcrop"||map_tool_=="rock_ridge")ok=map_editor_.rock(p,map_tool_=="rock_ridge");
        else if(map_tool_=="plant_tree")ok=map_editor_.plant_at(p,PlantKind::tree);
        else if(map_tool_=="plant_solid_tree")ok=map_editor_.plant_at(p,PlantKind::solid_tree);
        else if(map_tool_=="plant_bush")ok=map_editor_.plant_at(p,PlantKind::bush);
        else if(map_tool_=="plant_grass")ok=map_editor_.plant_at(p,PlantKind::grass);
        else if(map_tool_=="plant_erase")ok=map_editor_.erase_plant_at(p);
        else return "Choose a terrain brush first";
        if(ok)map_changed();
        return ok?"Map updated":"Map edit rejected (geometry or budget)";
    }
    void focus_map(Vec3 point,double distance,double pitch){
        map_camera_.target=point;map_camera_.distance=std::clamp(distance,2.0,80.0);
        map_camera_.pitch=pitch;map_camera_.yaw=0;
    }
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
    void clear_map_stage(){map_stage_point_.reset();map_stage_candidate_.reset();map_stage_preview_.clear();bridge_start_.reset();bridge_waiting_second_=false;
        link_start_.reset();map_link_selected_.reset();link_waiting_second_=false;
        move_start_.reset();move_waiting_destination_=false;}
    bool map_link_tool()const{return map_tool_=="link_create"||map_tool_=="link_spring"||map_tool_=="link_damper";}
    std::string stage_map_link(maps::LinkEndpoint endpoint){
        if(!maps::location(endpoint.point))return "Invalid map links";
        if(!link_start_){
            if(!endpoint.id)return "Tap a dynamic map body first";
            map_selected_.reset();map_link_selected_.reset();link_start_=endpoint;link_waiting_second_=true;
            map_stage_point_=endpoint.point;invalidate();return "Tap second body or terrain anchor";
        }
        link_waiting_second_=false;map_stage_candidate_.reset();map_stage_point_=endpoint.point;invalidate();
        if(link_start_->id==endpoint.id)return "Invalid map links";
        maps::Link l;l.a=link_start_->id;l.b=endpoint.id;l.pa=link_start_->point;l.pb=endpoint.point;
        if(map_tool_=="link_spring"){l.kind=frame::FlexKind::spring;l.stiffness=800;l.damping=80;}
        else if(map_tool_=="link_damper"){l.kind=frame::FlexKind::damper;l.damping=80;}
        l.rest=norm(l.pb-l.pa);
        if(!maps::range(l.rest,0.05,100))return "Invalid map links";
        auto candidate=map_editor_;
        if(candidate.configure_link(0,l)!=std::optional<bool>(true))return "Invalid map links";
        map_stage_candidate_=std::move(candidate);return "Map placement ready; confirm to apply";
    }
    bool map_transform_tool()const{return map_tool_=="move_object"||map_tool_=="rotate_object"||map_tool_=="scale_object"||map_tool_=="copy_object";}
    const char* map_transform_source_hint()const{
        if(map_tool_=="rotate_object")return "Tap a map object to rotate";
        if(map_tool_=="scale_object")return "Tap a map object to scale";
        if(map_tool_=="copy_object")return "Tap a map object to copy";
        return "Tap a map object to move";
    }
    const char* map_transform_locked_hint()const{
        if(map_tool_=="rotate_object")return "Linked object cannot be rotated";
        if(map_tool_=="scale_object")return "Linked object cannot be scaled";
        return "Linked object cannot be moved";
    }
    const char* map_transform_destination_hint()const{
        if(map_tool_=="rotate_object")return "Choose map rotation direction";
        if(map_tool_=="scale_object")return "Choose map scale radius";
        if(map_tool_=="copy_object")return "Choose copy destination (no external links)";
        return "Choose map move destination";
    }
    std::string start_map_move(std::optional<maps::Selection> hit){
        if(!hit||hit->kind!=maps::Element::object)return map_transform_source_hint();
        const auto& d=map_editor_.design();
        const auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==hit->id;});
        if(it==d.objects.end())return map_transform_source_hint();
        if(map_tool_!="copy_object"&&maps::object_linked(d,hit->id))return map_transform_locked_hint();
        map_selected_.reset();clear_map_stage();
        move_start_=maps::LinkEndpoint{hit->id,it->prop.center};
        move_waiting_destination_=true;map_stage_point_=it->prop.center;invalidate();
        return map_transform_destination_hint();
    }
    std::string stage_map_move(Vec3 p){
        if(!move_start_)return map_transform_source_hint();
        if(!maps::location(p))return "Invalid map placement coordinates";
        const auto& d=map_editor_.design();
        const auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==move_start_->id;});
        move_waiting_destination_=false;map_stage_candidate_.reset();map_stage_point_=p;invalidate();
        if(it==d.objects.end())return map_transform_source_hint();
        if(map_tool_!="copy_object"&&maps::object_linked(d,move_start_->id))return map_transform_locked_hint();
        if(map_tool_=="rotate_object"){
            const auto yaw=maps::visual_yaw(it->prop.rotation,p-it->prop.center);
            if(!yaw)return "Choose a horizontal direction for rotation";
            if(std::abs(*yaw)<1e-8)return "Choose a different map rotation direction";
            auto candidate=map_editor_;
            const auto values=maps::object_values(d,*it);
            if(candidate.configure_object(it->prop.id,values,{0,*yaw,0})!=std::optional<bool>(true))
                return "Map edit rejected (geometry or budget)";
            map_stage_candidate_=std::move(candidate);return "Map placement ready; confirm to apply";
        }
        if(map_tool_=="scale_object"){
            const auto factor=maps::visual_scale(it->prop.half,p-it->prop.center);
            if(!factor)return "Choose a scale radius within 0.25 to 4 times";
            if(*factor==1)return "Choose a different map scale radius";
            auto values=maps::object_values(d,*it);
            for(unsigned i=3;i<6;++i)values[i]*=*factor;
            auto candidate=map_editor_;
            if(candidate.configure_object(it->prop.id,values)!=std::optional<bool>(true))
                return "Map edit rejected (geometry or budget)";
            map_stage_candidate_=std::move(candidate);return "Map placement ready; confirm to apply";
        }
        // Same half-metre horizontal snap as new objects; preserve center
        // height relative to the terrain, orientation and every other field.
        p.x=std::round(p.x*2)*0.5;p.z=std::round(p.z*2)*0.5;
        const auto old=it->prop.center;
        p.y=map_ground_.sample(p).height+(old.y-map_ground_.sample(old).height);
        map_stage_point_=p;
        if(!maps::location(p))return "Map edit rejected (geometry or budget)";
        auto values=maps::object_values(d,*it);
        values[0]=p.x;values[1]=p.y;values[2]=p.z;
        auto candidate=map_editor_;
        if(map_tool_=="copy_object"){
            if(norm(p-old)<1e-8)return "Choose a different copy destination";
            if(!candidate.duplicate({maps::Element::object,it->prop.id},p-old))return "Map edit rejected (geometry or budget)";
            map_stage_candidate_=std::move(candidate);return "Map placement ready; confirm to apply";
        }
        const auto changed=candidate.configure_object(it->prop.id,values);
        if(!changed.has_value())return "Map edit rejected (geometry or budget)";
        if(!*changed)return "Choose a different map move destination";
        map_stage_candidate_=std::move(candidate);return "Map placement ready; confirm to apply";
    }
    bool map_place_tool()const{
        return map_tool_=="crate"||map_tool_=="container"||map_tool_=="plank"||map_tool_=="barrel"||map_tool_=="boulder"||map_tool_=="fixed_boulder"||
            map_tool_=="platform"||map_tool_=="lift"||map_tool_=="shuttle"||map_tool_=="target"||
            map_tool_=="goal"||map_tool_=="spawn"||map_tool_=="bridge";
    }
    std::string stage_map_point(Vec3 p){
        if(!map_place_tool())return "Choose a map placement tool first";
        if(!maps::location(p))return "Invalid map placement coordinates";
        map_selected_.reset();map_stage_candidate_.reset();map_stage_point_=p;invalidate();
        if(map_tool_=="bridge"&&!bridge_start_){bridge_start_=p;bridge_waiting_second_=true;return "Tap second bridge endpoint";}
        bridge_waiting_second_=false;
        auto candidate=map_editor_;
        bool ok=false;
        if(map_tool_=="crate")ok=candidate.object(PropKind::crate,p,{0.5,0.5,0.5},25,false);
        else if(map_tool_=="container")ok=candidate.object(PropKind::container,p,{1,0.75,1.5},100,false);
        else if(map_tool_=="plank")ok=candidate.object(PropKind::plank,p,{0.25,0.1,2},20,false);
        else if(map_tool_=="barrel")ok=candidate.object(PropKind::barrel,p,{0.5,0.7,0.5},35,false);
        else if(map_tool_=="boulder")ok=candidate.object(PropKind::boulder,p,{0.6,0.45,0.6},2400,false);
        else if(map_tool_=="fixed_boulder")ok=candidate.object(PropKind::boulder,p,{1.5,0.9,1.5},15000,true);
        else if(map_tool_=="platform")ok=candidate.object(PropKind::platform,p,{2,0.25,2},100,true);
        else if(map_tool_=="lift")ok=candidate.moving_platform(p,{{0,2,0},10});
        else if(map_tool_=="shuttle")ok=candidate.moving_platform(p,{{0,0,8},20});
        else if(map_tool_=="target")ok=candidate.target(p);
        else if(map_tool_=="goal")ok=candidate.goal(p);
        else if(map_tool_=="spawn")ok=candidate.spawn(p);
        else if(map_tool_=="bridge")ok=candidate.bridge(*bridge_start_,p);
        if(ok)map_stage_candidate_=std::move(candidate);
        return ok?"Map placement ready; confirm to apply":"Map edit rejected (geometry or budget)";
    }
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
    std::string join_failure(const char* reason){pending_join_.reset();return std::string("LAN join failed: ")+reason;}
    std::string begin_join(std::string_view payload,bool shared_mode=false){
        if(pending_join_)return "LAN join already pending";
        if(!editing_||map_editing_||shared_)return "Open the private vehicle editor first";
        json::Value value;int port=0;
        if(!json::Parser(payload).parse(value))return "LAN join failed: invalid settings";
        const auto* row=value.as<json::Value::Array>();
        if(!row||row->size()!=3||!domain::integer(&(*row)[1],1024,65535,port))return "LAN join failed: invalid address or port";
        const auto* ip=(*row)[0].as<std::string>();const auto* code=(*row)[2].as<std::string>();
        if(!ip||!net::TcpSocket::valid_ipv4(*ip))return "LAN join failed: invalid IPv4 address";
        if(!code||!net::valid_room_code(*code))return "LAN join failed: invalid room code";
        if(!shared_mode&&!play::LanPlay::valid_join_design(editor_.design()))return "LAN join failed: invalid vehicle";
        auto next=std::make_unique<PendingJoin>();
        next->shared_mode=shared_mode;
        next->runtime=std::make_unique<net::SocketRuntime>();
        if(!next->runtime->ready())return "LAN join failed: socket runtime";
        next->ip=*ip;next->code=*code;next->port=static_cast<std::uint16_t>(port);
        int error=0;
        next->socket=net::TcpSocket::begin_connect(next->ip,next->port,next->tcp_pending,&error);
        if(!next->socket)return std::string("LAN join failed: ")+net::tcp_connect_failure(error);
        next->deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        pending_join_=std::move(next);return pending_join_->stage;
    }
    std::string poll_join(){
        if(!pending_join_)return "LAN join not pending";
        auto& j=*pending_join_;
        const auto now=std::chrono::steady_clock::now();
        if(now>=j.deadline)return join_failure(j.stage=="LAN JOIN TCP"?"TCP timeout":j.stage=="LAN JOIN TLS"?"TLS timeout":j.stage=="LAN JOIN GAME"?"room admission timeout":j.stage=="LAN JOIN READY"?"commit expired":"first snapshot timeout");
        if(j.stage=="LAN JOIN READY")return j.stage;
        if(j.socket){
            int error=0;
            const auto state=j.tcp_pending?j.socket->connect_status(&error):net::IoStatus::progress;
            if(state==net::IoStatus::again)return j.stage;
            if(state!=net::IoStatus::progress)return join_failure(net::tcp_connect_failure(error));
            if(j.shared_mode)j.shared_candidate=net::SharedEditorRoom::join_socket(j.ip,j.port,j.code,std::move(j.runtime),std::move(*j.socket));
            else j.candidate=play::LanPlay::join_socket(editor_.design(),j.ip,j.port,j.code,std::move(j.runtime),std::move(*j.socket));
            j.socket.reset();
            if(!j.code.empty())OPENSSL_cleanse(j.code.data(),j.code.size());
            j.code.clear();
            if(!j.candidate&&!j.shared_candidate)return join_failure("TLS setup");
            j.stage="LAN JOIN TLS";j.deadline=now+std::chrono::seconds(5);return j.stage;
        }
        if(j.shared_mode){
            if(!j.shared_candidate||!j.shared_candidate->pump())return join_failure(j.stage=="LAN JOIN TLS"?"TLS or transport closed":"room admission or transport closed");
            const std::string stage=j.shared_candidate->ready()?"LAN JOIN READY":j.shared_candidate->secure()?"LAN JOIN GAME":"LAN JOIN TLS";
            if(stage!=j.stage){j.stage=stage;j.deadline=now+std::chrono::seconds(5);}
            return j.stage;
        }
        if(!j.candidate||!j.candidate->poll_initial_join())
            return join_failure(j.stage=="LAN JOIN TLS"?"TLS or transport closed":j.stage=="LAN JOIN GAME"?"room admission or transport closed":"first snapshot or transport closed");
        const std::string stage=j.candidate->initial_join_stage();
        if(stage!=j.stage){j.stage=stage;j.deadline=now+std::chrono::seconds(5);}
        return j.stage;
    }
    std::string commit_join(){
        if(!pending_join_||pending_join_->stage!="LAN JOIN READY")return "LAN join not ready";
        if(pending_join_->shared_mode){
            if(std::chrono::steady_clock::now()>=pending_join_->deadline)return join_failure("commit expired");
            auto& room=pending_join_->shared_candidate;
            if(!room||!room->pump()||!room->ready())return join_failure("connection closed before commit");
            Editor workspace;
            if(!workspace.load(room->latest())||!room->pulled())return join_failure("room admission or transport closed");
            private_editor_=editor_;shared_=std::move(*room);room.reset();pending_join_.reset();
            editor_=std::move(workspace);clear_selection();
            return "Shared editor opened. Latest draft loaded.";
        }
        if(!pending_join_->candidate)return "LAN join not ready";
        if(std::chrono::steady_clock::now()>=pending_join_->deadline)return join_failure("commit expired");
        if(!pending_join_->candidate->poll_initial_join()||!pending_join_->candidate->connected())return join_failure("connection closed before commit");
        lan_=std::move(*pending_join_->candidate);pending_join_->candidate.reset();pending_join_.reset();
        editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
    }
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
    void invalidate(){placement_pending_.reset();group_candidate_.reset();group_base_.reset();group_preview_copy_=false;group_preview_erase_=false;group_removed_.clear();dirty_=true;}
    std::string stage_group(const std::set<Selection>& selection,Cell delta,bool copy,unsigned rotation=0,Cell pivot={}){
        invalidate();
        auto candidate=editor_;
        const auto result=candidate.transform_group(selection,delta,copy,rotation,pivot);
        if(result!=Fault::none)return std::string("Group preview rejected: ")+fault_text(result);
        if(candidate.design()==editor_.design())return "Group transform has no changes";
        group_base_=editor_.design();group_candidate_=std::move(candidate);group_preview_copy_=copy;
        return "Group preview ready; confirm to apply";
    }
    std::string stage_erase(){
        if(placement_pending_)return "Confirm or cancel placement first";
        auto selection=group_;if(selection.empty()&&selected_)selection.insert(*selected_);
        if(selection.empty())return "Select an element first";
        invalidate();
        auto candidate=editor_;
        const auto result=candidate.erase_group(selection);
        if(result!=Fault::none)return std::string("Group preview rejected: ")+fault_text(result);
        const auto& before=editor_.design();const auto& after=candidate.design();
        if(before==after)return "Group transform has no changes";
        bool cab=false;
        const auto removed=[&](const auto& old,const auto& next,ObjectKind kind){
            std::set<Id> remaining;for(const auto& item:next)remaining.insert(item.id);
            unsigned count=0;for(const auto& item:old)if(!remaining.contains(item.id)){
                group_removed_.insert({kind,item.id});++count;
            }
            return count;
        };
        const auto parts=removed(before.blocks.parts,after.blocks.parts,ObjectKind::part);
        const auto nodes=removed(before.nodes,after.nodes,ObjectKind::node);
        const auto beams=removed(before.beams,after.beams,ObjectKind::beam);
        const auto flex=removed(before.flex,after.flex,ObjectKind::flex);
        for(const auto& part:before.blocks.parts)if(part.kind=="cab"&&group_removed_.contains({ObjectKind::part,part.id}))cab=true;
        group_base_=before;group_candidate_=std::move(candidate);group_preview_erase_=true;dirty_=true;
        return "GROUP ERASE1\t"+std::to_string(parts)+"\t"+std::to_string(nodes)+"\t"+
            std::to_string(beams)+"\t"+std::to_string(flex)+"\t"+std::to_string(cab);
    }
    std::string stage_placement(Cell at){
        placement_pending_=at;placement_fault_=editor_.placement_fault(part_,at,orientation_,mirror_);dirty_=true;
        return placement_fault_==Fault::none?"Preview ready; choose PLACE":std::string("Placement rejected: ")+fault_text(placement_fault_);
    }
    std::string confirm_placement(){
        if(tool_!=Tool::part||!placement_pending_)return "No placement preview";
        const auto at=*placement_pending_;
        const auto result=place(at);
        if(result==Fault::none)invalidate();
        else{placement_fault_=result;dirty_=true;}
        return fault_text(result);
    }
    std::string tap_place(Cell at){return precise_placement_?stage_placement(at):apply(place(at));}
    void stop_shared_auto(){shared_auto_=false;shared_submitted_.clear();}
    bool pull_shared(){
        if(!shared_||!shared_->ready()||shared_->pending())return false;
        Editor workspace;if(!workspace.load(shared_->latest())||!shared_->pulled())return false;
        editor_=std::move(workspace);clear_selection();return true;
    }
    void sync_shared(){
        if(!shared_){stop_shared_auto();return;}
        shared_->pump();
        if(!shared_->ready()){stop_shared_auto();return;}
        if(!shared_auto_||shared_->pending())return;
        const auto now=std::chrono::steady_clock::now();if(now<shared_due_)return;
        shared_due_=now+std::chrono::milliseconds(200);
        if(!shared_->ready()||!shared_->base()){stop_shared_auto();return;}
        auto local=editor_.save();if(!local){stop_shared_auto();return;}
        if(!shared_submitted_.empty()){
            const auto answer=shared_->result();
            if(answer!=net::DraftResult::accepted&&answer!=net::DraftResult::merged){stop_shared_auto();return;}
            if(shared_->needs_pull()){
                if(*local!=shared_submitted_||!pull_shared()){stop_shared_auto();return;}
                local=editor_.save();if(!local){stop_shared_auto();return;}
            }
            shared_submitted_.clear();
        }
        if(shared_->needs_pull()){stop_shared_auto();return;}
        if(*local==shared_->base_json()){
            if(shared_->revision()!=shared_->base()&&!pull_shared())stop_shared_auto();
            return;
        }
        if(shared_->publish(editor_.design(),true))shared_submitted_=std::move(*local);
        else stop_shared_auto();
    }
    void clear_selection(){selected_.reset();beam_start_.reset();group_.clear();invalidate();}
    std::string apply(Fault f){
        if(f==Fault::none){invalidate();return "OK";}
        return fault_text(f);
    }
    void map_changed(){
        map_identity_cache_.reset();
        auto g=maps::ground(map_editor_.design());if(g)map_ground_=std::move(*g);
        map_selected_.reset();clear_map_stage();invalidate();++terrain_revision_;
    }
    // Diagram lives above the design so the support outline remains readable
    // through opaque chassis geometry. It is not a collider or pick target.
    void append_engineering_overlay(){
        const auto& d=editor_.design();
        if(!engineering_overlay_design_||*engineering_overlay_design_!=d){
            engineering_overlay_stats_=engineering::inspect(d);
            engineering_overlay_design_=d;
        }
        if(!engineering_overlay_stats_||engineering_overlay_stats_->mass<=0)return;
        const auto& s=*engineering_overlay_stats_;
        const auto center=s.center+lift_;
        const double y=s.high.y+lift_.y+0.35;
        const Vec3 point{center.x,y,center.z},gold{1,0.82,0.16},cyan{0.12,0.85,1};
        const Vec3 support=s.support_margin<0?Vec3{1,0.15,0.2}:cyan;
        render::append_link(cache_,center,point,0.025,gold);
        render::append_link(cache_,point+Vec3{-0.24,0,0},point+Vec3{0.24,0,0},0.055,gold);
        render::append_link(cache_,point+Vec3{0,0,-0.24},point+Vec3{0,0,0.24},0.055,gold);
        for(std::size_t i=0;i<s.support_hull.size();++i){
            const auto a=s.support_hull[i],b=s.support_hull[(i+1)%s.support_hull.size()];
            render::append_link(cache_,{a.first,y,a.second},{b.first,y,b.second},0.035,support);
        }
        if(s.axle_estimate){
            const double x=s.high.x+0.45;
            for(const auto& row:*s.axle_estimate){
                // Common one-metre scale = total vehicle mass, bars outside hull.
                const double length=std::clamp(row.kg/s.mass,0.0,1.0);
                const Vec3 origin{x,y,row.z};
                render::append_link(cache_,origin+Vec3{0,0,-0.09},origin+Vec3{0,0,0.09},0.025,cyan);
                if(length>1e-6)render::append_link(cache_,origin,origin+Vec3{length,0,0},0.055,cyan);
            }
        }
    }
    void rebuild(){
        if(map_editing_){
            const auto& base=map_preview_.get(map_editor_);
            if(map_stage_candidate_){
                const auto& staged=map_stage_preview_.get(*map_stage_candidate_);
                auto scene=staged.scene;
                std::set<maps::Selection> existing;
                for(const auto& pick:base.picks)existing.insert(pick.first);
                // Keep cached geometry pristine; tint only the displayed copy.
                maps::tint_picks(scene,staged,[&](maps::Selection selection){
                    return (move_start_&&map_tool_!="copy_object"&&selection==maps::Selection{maps::Element::object,move_start_->id})||
                           !existing.contains(selection);
                },{0.12,0.95,0.28});
                render::scene_batches_into(cache_,scene,spring_style);
            }else{
                map_stage_preview_.clear();
                if(map_selected_){
                    auto scene=base.scene;
                    maps::tint_picks(scene,base,[&](maps::Selection selection){return selection==*map_selected_;},{1,0.65,0.12});
                    render::scene_batches_into(cache_,scene,spring_style);
                }else render::scene_batches_into(cache_,base.scene,spring_style);
            }
            if(map_grid_){
                const auto& t=map_editor_.design().terrain;
                const auto node=[&](unsigned x,unsigned z){return Vec3{t.x+x*t.spacing,t.heights[z*t.nx+x]+0.035,t.z+z*t.spacing};};
                // Bound extra geometry: every fourth row/column and both edges.
                const auto line=[](unsigned i,unsigned n){return i%4==0||i+1==n;};
                for(unsigned z=0;z<t.nz;++z)if(line(z,t.nz))
                    for(unsigned x=0;x+1<t.nx;++x)render::append_link(cache_,node(x,z),node(x+1,z),0.018,{0.32,0.46,0.52});
                for(unsigned x=0;x<t.nx;++x)if(line(x,t.nx))
                    for(unsigned z=0;z+1<t.nz;++z)render::append_link(cache_,node(x,z),node(x,z+1),0.018,{0.32,0.46,0.52});
            }
            if(map_link_selected_&&*map_link_selected_<=map_editor_.design().links.size()){
                const auto& l=map_editor_.design().links[*map_link_selected_-1];
                render::append_link(cache_,l.pa,l.pb,0.07,{1,0.65,0.12});
            }
            if(map_stage_point_){
                const auto color=map_stage_candidate_?Vec3{0.12,0.95,0.28}:(bridge_waiting_second_||link_waiting_second_||move_waiting_destination_)?Vec3{1,0.65,0.12}:Vec3{1,0.12,0.16};
                const auto marker=[&](Vec3 p,Vec3 c){
                    p.y+=0.12;
                    render::append_link(cache_,p+Vec3{-0.5,0,0},p+Vec3{0.5,0,0},0.04,c);
                    render::append_link(cache_,p+Vec3{0,0,-0.5},p+Vec3{0,0,0.5},0.04,c);
                    render::append_link(cache_,p,p+Vec3{0,1,0},0.04,c);
                };
                marker(*map_stage_point_,color);
                if(link_start_){
                    marker(link_start_->point,{1,0.65,0.12});
                    render::append_link(cache_,link_start_->point,*map_stage_point_,0.05,color);
                }
                if(move_start_){
                    marker(move_start_->point,{1,0.65,0.12});
                    if(norm(*map_stage_point_-move_start_->point)>0.01)
                        render::append_link(cache_,move_start_->point,*map_stage_point_,0.035,color);
                    if(map_tool_=="rotate_object"&&map_stage_candidate_){
                        const auto& d=map_stage_candidate_->design();
                        const auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==move_start_->id;});
                        if(it!=d.objects.end()){
                            const auto forward=rotate(it->prop.rotation,{0,0,1});
                            const auto length=std::max(1.0,norm(it->prop.half)+0.4);
                            const auto end=it->prop.center+forward*length;
                            render::append_link(cache_,it->prop.center,end,0.07,{0.15,0.8,1});
                        }
                    }
                }
                if(bridge_start_){
                    marker(*bridge_start_,{1,0.65,0.12});
                    if(norm(*map_stage_point_-*bridge_start_)>0.01)
                        render::append_link(cache_,*bridge_start_+Vec3{0,0.2,0},*map_stage_point_+Vec3{0,0.2,0},0.03,color);
                }
            }
            dirty_=false;return;
        }
        const auto& visible_design=group_candidate_&&!group_preview_erase_?group_candidate_->design():editor_.design();
        auto scene=preview(visible_design);
        std::set<Selection> original;
        if(group_candidate_){
            const auto& d=editor_.design();
            for(const auto& p:d.blocks.parts)original.insert({ObjectKind::part,p.id});
            for(const auto& n:d.nodes)original.insert({ObjectKind::node,n.id});
            for(const auto& b:d.beams)original.insert({ObjectKind::beam,b.id});
            for(const auto& l:d.flex)original.insert({ObjectKind::flex,l.id});
        }
        const auto preview_highlight=[&](Selection s){return group_candidate_&&(!original.contains(s)||(!group_preview_copy_&&(selected_==s||group_.contains(s))));};
        for(auto& i:scene.instances){
            i.shape.center=i.shape.center+lift_;
            const Selection s{object_kind(i.key.kind),i.key.id};
            if(group_preview_erase_&&group_removed_.contains(s))i.color={1,0.12,0.16};
            else if(!group_preview_erase_&&preview_highlight(s))i.color={0.12,0.95,0.28};
            else if(selected_==s||group_.contains(s))i.color={1,0.65,0.12};
        }
        render::Batches connection_models;
        if(detailed_models){
            std::map<frame::Id,frame::FlexKind> kinds;
            for(const auto& f:visible_design.flex)kinds.emplace(f.id,f.kind);
            std::erase_if(scene.instances,[&](const render::Instance& i){
                if(i.key.kind!=render::Kind::flex)return false;
                const auto kind=kinds.find(i.key.id);
                if(kind==kinds.end())return false;
                render::append_editor_flex(connection_models,i,kind->second);
                return true;
            });
        }
        for(const auto& n:visible_design.nodes){
            const Selection s{ObjectKind::node,n.id};
            const auto color=group_preview_erase_&&group_removed_.contains(s)?Vec3{1,0.12,0.16}:!group_preview_erase_&&preview_highlight(s)?Vec3{0.12,0.95,0.28}:(selected_==s||group_.contains(s)||beam_start_==n.id)?Vec3{1,0.65,0.12}:Vec3{0.12,0.82,0.92};
            const auto center=frame::position(n.quarter)+lift_;
            if(detailed_models){
                std::optional<Vec3> normal;
                if(n.port)normal=Vec3{double(n.port->normal.x),double(n.port->normal.y),double(n.port->normal.z)};
                render::append_editor_node(connection_models,center,normal,color);
            }else scene.instances.push_back({{render::Kind::prop,n.id,0},0,{center,{0.10,0.10,0.10}},color});
        }
        for(auto& wheel:scene.wheel_mounts){wheel.attachment=wheel.attachment+lift_;wheel.mount=wheel.mount+lift_;wheel.hub=wheel.hub+lift_;}
        render::scene_batches_into(cache_,scene,spring_style,detailed_models);
        cache_.boxes.insert(cache_.boxes.end(),connection_models.boxes.begin(),connection_models.boxes.end());
        cache_.cylinders.insert(cache_.cylinders.end(),connection_models.cylinders.begin(),connection_models.cylinders.end());
        if(grid_){
            const double y=double(layer_)+0.012;
            for(int i=-16;i<=16;++i){
                const auto color=i==0?Vec3{0.35,0.60,0.72}:Vec3{0.24,0.28,0.31};
                render::append_link(cache_,{double(i),y,-16},{double(i),y,16},0.009,color);
                render::append_link(cache_,{-16,y,double(i)},{16,y,double(i)},0.009,color);
            }
        }
        if(mirror_)render::append_link(cache_,{0,double(layer_)+0.04,-16},{0,double(layer_)+0.04,16},0.035,{0.8,0.3,0.75});
        if(engineering_overlay_&&!group_candidate_&&!placement_pending_)append_engineering_overlay();
        if(placement_pending_&&tool_==Tool::part){
            const auto color=placement_fault_==Fault::none?Vec3{0.12,0.95,0.28}:Vec3{1,0.12,0.16};
            const auto outline=[&](Cell at,unsigned yaw){
                auto cells=domain::footprint(*domain::find_spec(part_),at,yaw);
                if(cells.empty())cells.push_back(at);
                for(const auto& cell:cells){
                    const Vec3 center=Vec3{double(cell.x),double(cell.y),double(cell.z)}+lift_;
                    constexpr double h=0.525;
                    for(int axis=0;axis<3;++axis)for(int a:{-1,1})for(int b:{-1,1}){
                        Vec3 from=center,to=center;
                        if(axis==0){from=from+Vec3{-h,a*h,b*h};to=to+Vec3{h,a*h,b*h};}
                        else if(axis==1){from=from+Vec3{a*h,-h,b*h};to=to+Vec3{a*h,h,b*h};}
                        else{from=from+Vec3{a*h,b*h,-h};to=to+Vec3{a*h,b*h,h};}
                        render::append_link(cache_,from,to,0.018,color);
                    }
                }
            };
            const auto at=*placement_pending_;outline(at,orientation_);
            if(mirror_&&at.x!=0)if(const auto reflected=Editor::reflected_orientation(orientation_))outline({-at.x,at.y,at.z},*reflected);
        }
        dirty_=false;
    }
    Fault place(Cell p){return mirror_?editor_.add_mirrored(part_,p,orientation_):editor_.add_part(part_,p,orientation_);}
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
    std::string draft_trial_report()const{
        if(!draft_trial_active()){
            if(last_draft_trial_.empty())return "No draft test result";
            if(!last_draft_trial_design_||*last_draft_trial_design_!=editor_.design())
                return last_draft_trial_+"\nWarning: Current draft differs from tested construction";
            return last_draft_trial_;
        }
        const auto& trial=*session_.draft_trial();
        const auto num=[](double v){std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(2)<<v;return s.str();};
        return "DRAFT TRIAL1\nSimulation time (s): "+num(trial.seconds)+
            "\nPhysics ticks: "+std::to_string(trial.ticks)+
            "\nPeak longitudinal speed (km/h): "+num(trial.peak_longitudinal_speed*3.6)+
            "\nPeak normalized heat: "+num(trial.peak_heat)+
            "\nRemaining integrity (%): "+num(vehicle().block_integrity()*100)+
            "\nCab operational: "+(vehicle().cab_operational()?"yes":"no")+
            (trial.automatic?
                "\nRequested electrical energy (game units): "+num(trial.requested_energy)+
                "\nDelivered electrical energy (game units): "+num(trial.delivered_energy)+
                (trial.complete()?
                    "\nHorizontal path (m): "+num(trial.path)+
                    "\nMean acceleration-phase speed change (m/s2): "+num((trial.accel_end_speed-trial.accel_start_speed)/3.0)+
                    "\nBrake entry speed (km/h): "+num(trial.brake_start_speed*3.6)+
                    "\nBrake exit speed (km/h): "+num(trial.brake_end_speed*3.6)+
                    "\nOne-second brake path (m): "+num(trial.brake_path)+
                    "\nPeak turn tilt (deg): "+num(trial.peak_turn_tilt):std::string{})+
                "\nTest surface: "+std::string(play::DraftTrial::surface_name(trial.surface))+
                "\nNote: "+(trial.complete()?std::string("Standard drive v1 complete"):std::string("Standard drive v1 incomplete")):
                std::string("\nNote: Free-drive test, not a standardized performance benchmark"));
    }
    bool replay_allowed()const{return editing_&&!map_editing_&&!shared_&&!pending_join_;}
    bool lesson_complete()const{
        if(editing_||lesson_.empty()||lan_||match_||convoy_)return false;
        if(lesson_=="target")return session_.training()&&session_.training()->result()==play::TrainingResult::complete;
        return session_.mission()&&session_.mission()->result()==maps::Result::success;
    }
    std::string lesson_hint()const{
        if(editing_||lesson_.empty()||lan_||match_||convoy_)return {};
        if(lesson_complete())return "LESSON COMPLETE — Game actions > View lesson result";
        if(lesson_=="target"){
            const auto& t=session_.training();
            if(!t||t->result()!=play::TrainingResult::running)return "Lesson ended — return to EDIT and retry";
            return "LESSON 1/1: Game actions > Group 1; align with center target and use Fire pulse. Reload if needed.";
        }
        const auto& m=session_.mission();
        if(!m||m->result()!=maps::Result::running)return "Lesson ended — return to EDIT and retry";
        const auto step=m->completed();
        if(lesson_=="drive")return step==0?"LESSON 1/2: Hold DRIVE toward the first green goal. LEFT/RIGHT steer.":"LESSON 2/2: Approach the next goal slowly, hold BRAKE inside for half a second.";
        if(lesson_=="reverse"){
            if(step==0)return "LESSON 1/3: Reverse slowly toward the first marker.";
            if(step==1)return "LESSON 2/3: Reverse into the far bay and hold BRAKE for one second.";
            return "LESSON 3/3: Drive back to the start and stop for one second.";
        }
        if(lesson_=="steering"){
            if(step==0)return "LESSON 1/3: Steer around the first barrier toward the left marker.";
            if(step==1)return "LESSON 2/3: Cross to the right marker without hitting the barrier.";
            return "LESSON 3/3: Straighten the vehicle and park at the final marker.";
        }
        if(lesson_=="cargo"){
            if(step==0)return "LESSON 1/3: Reverse toward the crate; Equipment > winch attach.";
            if(step==1)return "LESSON 2/3: Tow the attached crate to the marked delivery zone.";
            return "LESSON 3/3: Stop and release the winch inside the delivery zone.";
        }
        return {};
    }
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
    std::string map_hud()const{
        if(!editing_||!map_editing_)return {};
        const auto& d=map_editor_.design();
        const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
        std::string kind="none";BodyId id=0;Vec3 point{};
        if(map_selected_){
            const auto s=*map_selected_;
            if(s.kind==maps::Element::object){
                auto o=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& v){return v.prop.id==s.id;});
                if(o!=d.objects.end()){
                    constexpr const char* names[]={"crate","container","plank","platform","barrel","boulder"};
                    kind=maps::object_target(d,s.id)?"target":o->motion?"moving":names[static_cast<unsigned>(o->prop.kind)];
                    id=s.id;point=o->prop.center;
                }
            }else if(s.kind==maps::Element::bridge){
                auto b=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& v){return v.first_id==s.id;});
                if(b!=d.bridges.end()){kind="bridge";id=s.id;point=(b->start+b->end)*0.5;}
            }else if(s.kind==maps::Element::goal&&s.id&&s.id<=d.goals.size()){
                kind="goal";id=s.id;point=d.goals[s.id-1].center;
            }
        }
        unsigned stage=0;
        if(map_stage_point_){
            stage=map_stage_candidate_?3u:(bridge_waiting_second_||link_waiting_second_||move_waiting_destination_)?1u:2u;
            point=*map_stage_point_;
        }
        return "MAP HUD1\t"+map_tool_+"\t"+std::to_string(map_grid_)+"\t"+std::to_string(stage)+"\t"+kind+"\t"+
            std::to_string(id)+"\t"+number(point.x)+"\t"+number(point.y)+"\t"+number(point.z)+"\t"+
            std::to_string(d.objects.size())+"\t"+std::to_string(d.bridges.size())+"\t"+std::to_string(d.goals.size())+"\t"+
            std::to_string(static_cast<unsigned>(map_surface_))+"\t"+std::to_string(map_tool_=="paint"?map_brush_:map_height_radius_)+"\t"+
            number(map_height_step_)+"\t"+number(map_level_height_);
    }
    std::uint32_t editor_ui_state()const{
        if(!editing_)return 0;
        std::uint32_t state=ui_edit;
        if(map_editing_){
            state|=ui_map;
            if(map_stage_point_){state|=ui_preview;if(map_stage_candidate_)state|=ui_valid;}
            if(map_selected_){state|=ui_selection;if(map_selected_->kind==maps::Element::object)state|=ui_map_object;}
            if(map_editor_.can_undo())state|=ui_undo;
            if(map_editor_.can_redo())state|=ui_redo;
            return state;
        }
        if(placement_pending_&&tool_==Tool::part){
            state|=ui_preview;
            if(placement_fault_==Fault::none)state|=ui_valid;
        }
        if(group_candidate_){state|=ui_preview|ui_valid|ui_group_preview;if(group_preview_erase_)state|=ui_erase_preview;}
        if(selected_||!group_.empty())state|=ui_selection;
        if(group_.empty()&&selected_){
            if(selected_->kind==ObjectKind::beam)state|=ui_beam;
            if(selected_->kind==ObjectKind::part)state|=ui_part;
        }
        if(!group_.empty())state|=ui_group;
        if(editor_.can_undo())state|=ui_undo;
        if(editor_.can_redo())state|=ui_redo;
        if(precise_placement_)state|=ui_precise;
        return state;
    }
    // Read-only structured inspector, queried on demand on the GL owner thread.
    std::string selection_inspector()const{
        if(!editing_||map_editing_)return {};
        constexpr unsigned pos=1,beam=2,logic=4,tune=8,flex=16;
        const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
        const auto header=[](std::string_view kind,Id id,std::size_t count,unsigned caps,std::string_view name){
            return std::string("INSPECTOR1\n")+std::string(kind)+"\t"+std::to_string(id)+"\t"+std::to_string(count)+"\t"+std::to_string(caps)+"\t"+std::string(name);
        };
        const auto cell=[](Cell c){return std::to_string(c.x)+", "+std::to_string(c.y)+", "+std::to_string(c.z);};
        const auto& d=editor_.design();
        if(!group_.empty())return header("GROUP",0,group_.size(),0,"Group selection");
        if(!selected_)return header("NONE",0,0,0,"No selection");
        const auto id=selected_->id;
        switch(selected_->kind){
            case ObjectKind::part:
                for(const auto& p:d.blocks.parts)if(p.id==id){
                    const auto* spec=domain::find_spec(p.kind);if(!spec)break;
                    unsigned caps=pos;
                    if(editor_.logic_config(id))caps|=logic;
                    for(const auto* k:{"wheel_config","transmission","actuator_config","weapon_config"})
                        if(editor_.tuning(id,k)){caps|=tune;break;}
                    return header("PART",id,1,caps,spec->name)+"\nPosition\t"+cell(p.anchor)+
                        "\nOrientation\t"+std::to_string(p.yaw)+"\nDimensions\t"+std::to_string(spec->size.x)+"x"+std::to_string(spec->size.y)+"x"+std::to_string(spec->size.z)+
                        "\nMass (kg)\t"+std::to_string(spec->mass);
                }
                break;
            case ObjectKind::node:
                for(const auto& n:d.nodes)if(n.id==id)
                    return header(n.port?"PORT":"NODE",id,1,n.port?0u:pos,n.port?"Face port":"Free node")+
                        "\nQuarter-cell coordinates\t"+cell(n.quarter)+(n.port?"\nAttached part\t"+std::to_string(n.port->part):std::string{});
                break;
            case ObjectKind::beam:
                for(const auto& b:d.beams)if(b.id==id)
                    return header("BEAM",id,1,beam,"Beam")+"\nEndpoint nodes\t"+std::to_string(b.a)+" / "+std::to_string(b.b)+
                        "\nMaterial\t"+std::to_string(static_cast<unsigned>(b.material))+"\nSection\t"+std::to_string(static_cast<unsigned>(b.section));
                break;
            case ObjectKind::flex:
                for(const auto& f:d.flex)if(f.id==id)
                    return header("FLEX",id,1,flex,f.kind==frame::FlexKind::spring?"Spring":f.kind==frame::FlexKind::rope?"Rope":"Damper")+
                        "\nEndpoint nodes\t"+std::to_string(f.a)+" / "+std::to_string(f.b)+"\nFree length (m)\t"+number(f.rest)+
                        "\nStiffness\t"+number(f.stiffness)+"\nDamping\t"+number(f.damping)+"\nForce limit (N)\t"+number(f.max_force)+"\nBreak force (N)\t"+number(f.break_force);
                break;
        }
        return header("NONE",0,0,0,"No selection");
    }
    std::string shared_status()const{return shared_?shared_->status()+(shared_auto_?" | AUTO ON":" | AUTO OFF"):std::string{};}
    std::uint64_t terrain_revision()const{return terrain_revision_;}
    const std::optional<maps::Mission>& mission()const{static const std::optional<maps::Mission> empty;return lan_?empty:convoy_?convoy_->mission():match_?empty:session_.mission();}
    const std::optional<VehicleReport>& report()const{static const std::optional<VehicleReport> empty;return lan_?empty:convoy_?convoy_->report():match_?match_->report():session_.report();}
    const std::optional<play::Training>& training()const{static const std::optional<play::Training> empty;return (lan_||convoy_||match_)?empty:session_.training();}
    const std::optional<play::CombinedObjective>& combined()const{static const std::optional<play::CombinedObjective> empty;return (lan_||convoy_||match_)?empty:session_.combined();}
    const std::optional<play::MatchSession>& match()const{return match_;}
    const std::optional<play::ConvoySession>& convoy()const{return convoy_;}
    const std::optional<play::LanPlay>& lan()const{return lan_;}
    void suspend_network(){pending_join_.reset();if(lan_)lan_->suspend();if(shared_)shared_->close();stop_shared_auto();}
    unsigned selected_group()const{return convoy_?1:match_?match_->selected_group():session_.selected_group();}
    render::OrbitCamera& camera(){return editing_?(map_editing_?map_camera_:edit_camera_):(lan_?lan_->camera:convoy_?convoy_->camera:match_?match_->camera:session_.camera);}
    const Ground& ground()const{return editing_?(map_editing_?map_ground_:edit_ground_):(lan_?lan_->ground():convoy_?convoy_->ground():match_?match_->ground():session_.ground());}
    const Vehicle& vehicle()const{return convoy_?convoy_->vehicle():match_?match_->vehicle():session_.vehicle();}
    // Presentation token binds equipment actions to the current controlled vehicle.
    // No new wire protocol or remote authorization: existing commands validate
    // all physics and server permissions after this additional local guard.
    std::string equipment_ui_context()const{
        if(editing_)return {};
        if(lan_)return "lan:"+std::to_string(lan_->player());
        if(convoy_)return "convoy:"+std::to_string(convoy_->selected());
        return match_?"match":"local";
    }
    unsigned equipment_ui_aux()const{
        if(editing_)return 0;
        if(lan_)return 2;
        if(convoy_)return 2|4;
        if(match_)return (match_->objectives()?2u:0u)|4u;
        return 1|2|4; // logic, transmission, wheel inspection
    }
    static bool equipment_ui_allowed(std::string_view kind,std::string_view action){
        if(kind=="winch")return action=="winch_attach"||action=="winch_in"||action=="winch_out"||action=="winch_stop"||action=="winch_release";
        if(kind=="gripper")return action=="grip_close"||action=="grip_open";
        if(kind=="servo"||kind=="piston")return action=="mechanism_min"||action=="mechanism_mid"||action=="mechanism_max"||action=="mechanism_hold";
        if(kind=="pulse"||kind=="pulse turret")return action=="weapon_fire"||action=="weapon_reload"||
            (kind=="pulse turret"&&(action=="weapon_left"||action=="weapon_right"||action=="weapon_center"));
        return false;
    }
    // Android HUD capabilities; separate from gameplay commands and permissions.
    enum GameUiFlag : std::uint32_t {
        hud_driving=1u,hud_lan=2u,hud_host=4u,hud_competitive=8u,hud_pulse=16u,
        hud_fleet=32u,hud_match=64u,hud_service=128u,hud_mission=256u,
        hud_training=512u,hud_lesson=1024u,hud_guide=2048u,hud_draft_trial=4096u,hud_auto_trial=8192u,hud_sandbox=16384u
    };
    std::uint32_t game_ui_flags()const{
        if(editing_)return 0;
        std::uint32_t flags=hud_driving;
        if(lan_){
            flags|=hud_lan;
            if(lan_->hosting())flags|=hud_host;
            if(lan_->roster()&&lan_->roster()->competition!=net::Competition::none){
                flags|=hud_competitive;
                if(!net::is_race(lan_->roster()->competition))flags|=hud_pulse;
                if(lan_->roster()->competition==net::Competition::service_duel)flags|=hud_service;
            }
            return flags;
        }
        if(convoy_)return flags|hud_fleet|hud_mission;
        flags|=hud_guide;
        if(!vehicle().weapon_states().empty())flags|=hud_pulse;
        if(automatic_draft_trial())return hud_driving|hud_draft_trial|hud_auto_trial;
        if(draft_trial_active())return flags|hud_draft_trial;
        if(match_){
            flags|=hud_match|hud_mission;
            if(match_->racing())flags&=~(hud_pulse|hud_guide);
            if(match_->service_enabled())flags|=hud_service;
        }
        if(!match_&&lesson_.empty()&&session_.sandbox_enabled())flags|=hud_sandbox;
        if(!lesson_.empty())flags|=hud_lesson;
        else{
            if(combined()||(mission()&&!(flags&hud_sandbox)))flags|=hud_mission;
            if(!combined()&&training())flags|=hud_training;
        }
        return flags;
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
    std::string tap(double x,double y,double aspect){
        if(pending_join_)return "LAN join already pending";
        if(!editing_)return "Open EDIT first";
        if(map_editing_){
            auto ray=screen_ray(map_camera_,x,y,aspect);if(!ray)return "Invalid touch";
            if(dirty_)rebuild();
            if(map_tool_=="link_pick"){
                map_link_selected_=maps::pick_link(map_editor_.design(),ray->origin,ray->direction);invalidate();
                if(!map_link_selected_)return "No map link selected";
                return "MAP LINK SELECTED1\n"+std::to_string(*map_link_selected_)+"\n"+command("map_links_ui");
            }
            if(map_link_tool()){
                if(auto endpoint=maps::pick_link_endpoint(map_preview_.get(map_editor_),ray->origin,ray->direction))
                    return stage_map_link(*endpoint);
                if(!link_start_)return "Tap a dynamic map body first";
            }
            if(map_transform_tool()&&!move_start_)
                return start_map_move(maps::pick(map_preview_.get(map_editor_),ray->origin,ray->direction));
            if(map_tool_=="select"){
                map_selected_=maps::pick(map_preview_.get(map_editor_),ray->origin,ray->direction);invalidate();
                return map_selected_?"Selected map element #"+std::to_string(map_selected_->id):"No selection";
            }
            const auto gap=[&](double t){const auto p=ray->origin+ray->direction*t;return p.y-map_ground_.sample(p).height;};
            std::optional<Vec3> point;
            for(double t=0.5;t<=200;t+=0.5)if(gap(t)<=0&&gap(t-0.5)>=0){
                double lo=t-0.5,hi=t;for(int i=0;i<12;++i){const double mid=(lo+hi)*0.5;if(gap(mid)>0)lo=mid;else hi=mid;}
                point=ray->origin+ray->direction*hi;point->y=map_ground_.sample(*point).height;break;
            }
            if(!point)return "No terrain point";
            if(map_transform_tool())return stage_map_move(*point);
            if(map_link_tool())return stage_map_link({0,*point});
            if(map_place_tool())return stage_map_point(*point);
            return apply_map_brush(*point);
        }
        if(group_candidate_)return "Confirm or cancel group preview first";
        if(tool_==Tool::part&&precise_placement_)invalidate();
        auto ray=screen_ray(edit_camera_,x,y,aspect);
        if(!ray)return "Invalid touch";
        ray->origin=ray->origin-lift_;
        auto hit=pick(editor_.design(),ray->origin,ray->direction,200);
        if(tool_==Tool::select){
            if(multi_){
                if(hit){
                    if(group_.contains(hit->object)){group_.erase(hit->object);selected_.reset();}
                    else{group_.insert(hit->object);selected_=hit->object;}
                    invalidate();
                }
                return "Selected group: "+std::to_string(group_.size());
            }
            selected_=hit?std::optional<Selection>(hit->object):std::nullopt;
            invalidate();
            return hit?"Selected #"+std::to_string(hit->object.id):"No selection";
        }
        if(tool_==Tool::beam||tool_==Tool::flex){
            if(!hit||hit->object.kind!=ObjectKind::node)return "Tap a cyan node";
            const auto id=hit->object.id;
            if(!beam_start_){beam_start_=id;selected_=hit->object;invalidate();return "Tap second node";}
            Fault f;
            if(tool_==Tool::flex){auto link=pending_flex_;link.a=*beam_start_;link.b=id;f=editor_.add_flex(link);}
            else f=editor_.add_beam(*beam_start_,id,beam_material_,beam_section_);
            if(f==Fault::none){clear_selection();return tool_==Tool::flex?"Flexible link added":"Beam added";}
            return fault_text(f);
        }
        if(tool_==Tool::node&&hit){
            if(hit->object.kind==ObjectKind::node){selected_=hit->object;invalidate();return "Node already exists";}
            if(hit->object.kind!=ObjectKind::part)return "Choose a block face or empty grid";
            const auto cell=snap(hit->point-hit->normal*0.001),normal=snap(hit->normal);
            return apply(editor_.add_port(hit->object.id,cell,normal));
        }
        if(tool_==Tool::part&&hit){
            if(hit->object.kind!=ObjectKind::part)return "Choose a block face or empty grid";
            const auto cell=snap(hit->point-hit->normal*0.001);
            return tap_place(face_anchor(*domain::find_spec(part_),cell,snap(hit->normal),orientation_));
        }
        auto p=plane_hit(*ray,double(layer_));
        if(!p)return "No placement point";
        if(tool_==Tool::node)return apply(editor_.add_node(snap(*p,4)));
        return tap_place(snap(*p));
    }
    // Only the authoritative, published draft is checkpointed. Restore starts
    // a new room/epoch; guest messages and keys are not restored.
    std::optional<std::string> shared_snapshot()const{
        if(!editing_||!shared_||!shared_->hosting()||!shared_->ready())return std::nullopt;
        return shared_->latest();
    }
    std::optional<std::string> shared_checkpoint()const{
        if(!editing_||!shared_)return std::nullopt;
        return shared_->checkpoint();
    }
    std::uint64_t shared_checkpoint_revision()const{
        return editing_&&shared_&&shared_->hosting()&&shared_->ready()?shared_->revision():0;
    }
    bool restore_shared(std::string_view bytes,std::uint16_t port,std::string_view code,std::string_view bind="0.0.0.0"){
        // Zero requests an OS-assigned port for native integration tests or
        // embedded callers; the Android UI still requires an explicit port.
        if(!editing_||map_editing_||shared_||(port&&port<1024)||!net::valid_room_code(code))return false;
        auto room=net::SharedEditorRoom::restore(bytes,port,code,bind);
        if(!room)return false;
        Editor workspace;if(!workspace.load(room->latest()))return false;
        room->enable_discovery();
        private_editor_=editor_;shared_=std::move(*room);
        editor_=std::move(workspace);clear_selection();return true;
    }
    // Recovery captures only a private editor; a pending join is not private.
    std::optional<std::string> recovery_snapshot(bool maps)const{
        if(!editing_||shared_||pending_join_||map_editing_!=maps)return std::nullopt;
        return maps?map_editor_.save():editor_.save();
    }
    std::optional<std::string> save()const{return shared_?std::nullopt:editor_.save();}
    bool load(std::string_view bytes){
        if(!editing_||shared_||!editor_.load(bytes))return false;
        clear_selection();return true;
    }
};
}

#include "workbench_commands_active.h"
#include "workbench_commands_sessions.h"
#include "workbench_commands_maps.h"
#include "workbench_commands_launch.h"
#include "workbench_commands_construction.h"
