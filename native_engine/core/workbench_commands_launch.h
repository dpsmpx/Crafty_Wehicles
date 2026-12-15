#pragma once
// Included by workbench.h after the class declaration. Keep dispatch order in command().
namespace cv::editor {
inline std::optional<std::string> Workbench::command_launch(std::string_view action,std::string_view payload){
        if(action=="draft_trial_start"){
            const auto surface=play::DraftTrial::standard_surface(payload);
            if((!payload.empty()&&!surface)||shared_||map_editing_||placement_pending_)return "Open the private vehicle editor without pending previews";
            const std::string_view reason=design_admission(editor_.design());if(reason!="OK")return std::string(reason);
            auto v=editor_.test_drive();if(!v)return "Vehicle initialization failed";
            const bool automatic=surface.has_value();
            if(!automatic&&!play::add_demo_props(*v))return "Cannot initialize test map";
            session_=play::Session(std::move(*v));session_.enable_draft_trial(automatic,surface.value_or(Surface::asphalt));
            session_.camera.yaw=std::acos(-1.0);lesson_.clear();career_map_.clear();last_draft_trial_.clear();last_draft_trial_design_.reset();
            ++draft_trial_serial_;draft_trial_has_ticks_=false;
            editing_=false;++terrain_revision_;return "OK PLAY";
        }
        if(action=="play"){
            if(map_editing_&&map_stage_point_)return "Confirm or cancel map placement first";
            if(frame::uses_multi(editor_.design())){
                frame::MultiAssembly plan;const auto fault=frame::compile_multi(editor_.design(),plan);
                if(fault!=Fault::none)return fault_text(fault);
            }
            if(map_enabled_){
                const auto reason=maps::admission(map_editor_.design(),editor_.design());if(!reason.empty())return reason;
                auto next=play::Session::from_map(map_editor_.design(),editor_.design());
                if(!next)return "Map/vehicle invalid or body budget exceeded";
                session_=std::move(*next);
                if(!map_identity_cache_)map_identity_cache_=engineering::career_map_id(map_editor_.design());
                career_map_=*map_identity_cache_;
            }else{
                const std::string_view reason=design_admission(editor_.design());
                if(reason!="OK")return std::string(reason);
                auto v=editor_.test_drive();
                if(!v)return "Vehicle initialization failed";
                if(!play::add_demo_props(*v))return "Cannot initialize test map";
                session_=play::Session(std::move(*v));career_map_.clear();
            }
            // View from behind the forward +Z chassis in driving mode.
            session_.camera.yaw=std::acos(-1.0);
            editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
        if(map_editing_)return "Use map tools or return to vehicle editor";
    return std::nullopt;
}
}
