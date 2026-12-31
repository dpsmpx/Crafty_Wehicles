#pragma once
// Included by workbench.h after the class declaration. Keep dispatch order in command().
namespace cv::editor {
inline std::optional<std::string> Workbench::command_active(std::string_view action,std::string_view payload){
        if(automatic_draft_trial()&&action!="edit"&&action!="draft_trial_result")
            return "Standard drive controls are automatic";
        if(group_candidate_&&action!="placement_confirm"&&action!="placement_cancel"&&action!="edit"&&
            action!="group_move_preview"&&action!="group_copy_preview"&&action!="group_rotate_preview"&&
            action!="blueprint_export"&&action!="design_stats"&&action!="design_check"&&action!="editor_inspect"&&
            action!="shared_ui"&&action!="active_room_ui"&&action!="element_list"&&action!="group_list")
            return "Confirm or cancel group preview first";
        if(action=="lan_join"||action=="lan_join_begin")return begin_join(payload);
        if(action=="shared_join")return begin_join(payload,true);
        if(action=="lan_join_poll")return poll_join();
        if(action=="lan_join_commit")return commit_join();
        if(action=="shared_join_cancel"){
            if(pending_join_&&pending_join_->shared_mode)pending_join_.reset();
            else if(shared_&&!shared_->hosting()&&private_editor_)return command("shared_leave");
            return "LAN join cancelled";
        }
        if(action=="lan_join_cancel"){
            if(pending_join_){pending_join_.reset();return "LAN join cancelled";}
            // Handles a pause racing the final commit callback.
            if(!editing_&&lan_&&!lan_->hosting())return command("edit");
            return "LAN join cancelled";
        }
        if(pending_join_&&action!="edit")return "LAN join already pending";
        if(action=="active_room_ui"){
            if(lan_&&!editing_)return lan_->command("lan_room_ui");
            if(editing_&&!map_editing_)return command("shared_ui");
            return "No active room";
        }
        if(action=="shared_ui"){
            if(!editing_||map_editing_)return "Open vehicle editor first";
            if(!shared_)return "SHARED_UI1\n0\t0\t0\t0\t0\t0\t0\t0\t0\n";
            unsigned role=shared_->hosting()?1:2;
            return "SHARED_UI1\n"+std::to_string(role)+"\t"+std::to_string(shared_->ready())+"\t"+std::to_string(shared_->pending())+
                "\t"+std::to_string(shared_->needs_pull())+"\t"+std::to_string(shared_auto_)+"\t"+std::to_string(shared_->revision())+
                "\t"+std::to_string(shared_->base())+"\t"+std::to_string(shared_->participants())+"\t"+std::to_string(shared_->reconnecting())+
                "\n"+shared_status();
        }
        if(action=="draft_trial_archive"){
            // Export only a completed nonempty run whose exact design is
            // still current. Java captures canonical bytes in the same GL task.
            if(!payload.empty()||!editing_||shared_||map_editing_||placement_pending_||
               !draft_trial_has_ticks_||!last_draft_trial_design_||*last_draft_trial_design_!=editor_.design())
                return "Draft test archive unavailable";
            return "DRAFT ARCHIVE1\n"+std::to_string(draft_trial_serial_)+"\n"+last_draft_trial_;
        }
        if(action=="draft_trial_result"){
            if(!payload.empty()||(!editing_&&!draft_trial_active())||map_editing_||shared_)return "Draft test result unavailable";
            return draft_trial_report();
        }
        if(action=="edit"){
            if(draft_trial_active()){
                last_draft_trial_=draft_trial_report();last_draft_trial_design_=editor_.design();
                draft_trial_has_ticks_=session_.draft_trial()->automatic?session_.draft_trial()->complete():session_.draft_trial()->ticks>0;
                editing_=true;map_editing_=false;dirty_=true;++terrain_revision_;
                return "OK EDIT";
            }
            pending_join_.reset();lan_.reset();convoy_.reset();match_.reset();lesson_.clear();career_map_.clear();clear_map_stage();editing_=true;map_editing_=false;clear_selection();++terrain_revision_;return "OK EDIT";
        }
        if(action=="lesson_record"){
            if(!lesson_complete())return "Finish the active lesson first";
            return "LESSON COMPLETE\n"+lesson_;
        }
        if(action=="lesson_start"){
            if(!editing_||map_editing_||shared_)return "Open the private vehicle editor first";
            auto spec=engineering::lesson(payload);if(!spec)return "Unknown lesson";
            auto draft=engineering::preset(spec->preset_key);if(!draft)return "Lesson vehicle invalid";
            auto next=play::Session::from_map(spec->map,*draft);if(!next)return "Lesson unavailable";
            session_=std::move(*next);session_.camera.yaw=std::acos(-1.0);lesson_=std::string(spec->key);
            editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
        if(action=="mission_record"||action=="training_record"){
            if(!lesson_.empty())return "Open Game actions > View lesson result";
            if(editing_||lan_)return "Local mission or training required";
            if(match_){
                if(action=="mission_record")if(auto record=match_->career_record())return "CAREER RECORD\n"+*record;
                return "No completed objective to record";
            }
            if(convoy_){
                if(action=="mission_record")if(auto record=convoy_->career_record())return "CAREER RECORD\n"+*record;
                return "No completed objective to record";
            }
            if(combined()){
                if(action=="training_record")return "Record combined result in mission results";
                if(auto record=combined()->career_record())return "CAREER RECORD\n"+*record+"\t"+career_map_;
                return "No completed objective to record";
            }
            if(action=="mission_record"){
                const auto& m=mission();if(m)if(auto record=m->career_record()){
                    if(career_map_.starts_with("race_")&&record->starts_with("ENGINEERING\t"))record->replace(0,11,"RACING");
                    return "CAREER RECORD\n"+*record+(career_map_.empty()?"":"\t"+career_map_);
                }
            }else{
                const auto& t=training();if(t)if(auto record=t->career_record())
                    return "CAREER RECORD\n"+*record+(career_map_.empty()?"":"\t"+career_map_);
            }
            return "No completed objective to record";
        }
        if(action=="wheel_details"){
            if(editing_||lan_)return "Local vehicle required";
            const auto& wheels=vehicle().wheels();
            if(wheels.empty())return "No wheels available";
            std::string out="WHEEL DETAILS";
            for(const auto& w:wheels){
                out+="\n"+std::to_string(w.id)+"\t"+std::to_string(w.owner)+"\t"+(w.contact?"1":"0")+"\t"+
                     std::to_string(w.angular_speed*60/(2*std::acos(-1.0)))+"\t"+std::to_string(w.slip_speed)+"\t"+
                     std::to_string(w.slip_ratio)+"\t"+std::to_string(w.load)+"\t"+std::to_string(w.drive_request)+"\t"+
                     std::to_string(w.longitudinal)+"\t"+std::to_string(w.friction_utilization)+"\t"+
                     std::to_string(static_cast<unsigned>(w.surface))+"\t"+std::to_string(w.support_body)+"\t"+
                     (w.side_contact?"1":"0")+"\t"+std::to_string(w.side_penetration)+"\t"+std::to_string(w.side_load);
            }
            return out;
        }
        if(action=="wheel_diagnostics"){
            if(editing_||lan_)return "Local vehicle required";
            const auto axles=axle_loads(vehicle().wheels());
            if(axles.empty())return "No wheels available";
            std::string out="WHEEL DIAGNOSTICS";
            for(const auto& a:axles)
                out+="\n"+std::to_string(a.owner)+"\t"+std::to_string(a.z)+"\t"+std::to_string(a.load)+"\t"+std::to_string(a.left)+"\t"+std::to_string(a.right)+"\t"+std::to_string(a.center)+"\t"+std::to_string(a.grounded)+"\t"+std::to_string(a.wheels)+"\t"+std::to_string(a.bottomed)+"\t"+std::to_string(a.limited);
            return out;
        }
        if(action=="equipment_ui"){
            const auto context=equipment_ui_context();if(context.empty())return "Open PLAY first";
            const auto rows=command("equipment_list");
            if(!rows.starts_with("EQUIPMENT\n"))return rows;
            return "EQUIPMENT_UI1\n"+context+"\t"+std::to_string(equipment_ui_aux())+"\n"+rows.substr(10);
        }
        if(action=="equipment_ui_apply"){
            if(editing_||payload.size()>256)return "Equipment selection changed";
            const auto a=payload.find('\t'),b=a==std::string_view::npos?a:payload.find('\t',a+1);
            if(a==std::string_view::npos||b==std::string_view::npos||payload.find('\t',b+1)!=std::string_view::npos)return "Invalid equipment action";
            const auto context=payload.substr(0,a),key=payload.substr(a+1,b-a-1),id=payload.substr(b+1);
            if(context!=equipment_ui_context())return "Equipment selection changed";
            if(id.empty()){
                const auto caps=equipment_ui_aux();
                if((key=="logic_list"&&(caps&1))||((key=="shift_up"||key=="shift_down")&&(caps&2))||
                   ((key=="wheel_details"||key=="wheel_diagnostics")&&(caps&4)))return command(key);
                return "Invalid equipment action";
            }
            json::Value value;int part=0;
            if(!json::Parser(id).parse(value)||!domain::integer(&value,1,100000000,part)||std::to_string(part)!=id)return "Invalid part ID";
            const auto rows=command("equipment_list");
            if(!rows.starts_with("EQUIPMENT\n"))return "Equipment selection changed";
            for(const auto* kind:{"winch","gripper","servo","piston","pulse","pulse turret"}){
                if(equipment_ui_allowed(kind,key)&&rows.find("\n"+std::to_string(part)+"\t"+kind+"\n")!=std::string::npos)
                    return command(key,id);
            }
            return "Equipment selection changed";
        }
        if(action.starts_with("sandbox_")){
            if(editing_||lan_||convoy_||match_||!lesson_.empty())return "Sandbox tools unavailable in this mode";
            return session_.sandbox_command(action,payload);
        }
        if(!editing_&&lan_)return lan_->command(action,payload);
        if(!editing_&&convoy_)return convoy_->command(action,payload);
        if(!editing_&&match_){
            if(action=="match_tanks_retry"&&payload.empty()&&match_->tanks()){
                auto next=play::MatchSession::create_tanks(match_->tanks()->drill,match_->style());
                if(!next)return "Tank training unavailable";
                match_=std::move(*next);++terrain_revision_;return "OK PLAY";
            }
            return match_->command(action,payload);
        }
        if(!editing_&&action.starts_with("weapon_"))return session_.weapon_command(action,payload);
        if(!editing_&&(action=="shift_up"||action=="shift_down"))return session_.shift(action=="shift_up"?1:-1);
        if(!editing_&&(action=="logic_list"||action=="logic_manual"||action=="logic_drive"))return session_.logic_command(action,payload);
        if(!editing_&&action.starts_with("winch_")&&payload.empty())return session_.winch_command(action);
        if(!editing_&&(action=="equipment_list"||action.starts_with("winch_")||action.starts_with("grip_")||action.starts_with("mechanism_")))return session_.equipment_command(action,payload);
        if(!editing_)return "Open EDIT first";
    return std::nullopt;
}
}
