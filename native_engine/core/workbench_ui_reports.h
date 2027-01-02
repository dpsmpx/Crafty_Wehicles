#pragma once
// Inline definitions included after Workbench is declared.
namespace cv::editor {
inline std::string Workbench::draft_trial_report()const{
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

inline bool Workbench::lesson_complete()const{
        if(editing_||lesson_.empty()||lan_||match_||convoy_)return false;
        if(lesson_=="target")return session_.training()&&session_.training()->result()==play::TrainingResult::complete;
        return session_.mission()&&session_.mission()->result()==maps::Result::success;
    }

inline std::string Workbench::lesson_hint()const{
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

inline std::string Workbench::map_hud()const{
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

inline std::uint32_t Workbench::editor_ui_state()const{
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

inline std::string Workbench::selection_inspector()const{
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
                    for(const auto* k:{"wheel_config","transmission","actuator_config","weapon_config","suspension_joint"})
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

inline std::string Workbench::equipment_ui_context()const{
        if(editing_)return {};
        if(lan_)return "lan:"+std::to_string(lan_->player());
        if(convoy_)return "convoy:"+std::to_string(convoy_->selected());
        return match_?"match":"local";
    }

inline unsigned Workbench::equipment_ui_aux()const{
        if(editing_)return 0;
        if(lan_)return 2;
        if(convoy_)return 2|4;
        if(match_)return (match_->objectives()?2u:0u)|4u;
        return 1|2|4; // logic, transmission, wheel inspection
    }

inline bool Workbench::equipment_ui_allowed(std::string_view kind,std::string_view action){
        if(kind=="winch")return action=="winch_attach"||action=="winch_in"||action=="winch_out"||action=="winch_stop"||action=="winch_release";
        if(kind=="gripper")return action=="grip_close"||action=="grip_open";
        if(kind=="servo"||kind=="piston")return action=="mechanism_min"||action=="mechanism_mid"||action=="mechanism_max"||action=="mechanism_hold";
        if(kind=="pulse"||kind=="pulse turret")return action=="weapon_fire"||action=="weapon_reload"||
            (kind=="pulse turret"&&(action=="weapon_left"||action=="weapon_right"||action=="weapon_center"));
        return false;
    }

inline std::uint32_t Workbench::game_ui_flags()const{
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
        const auto weapons=vehicle().weapon_states();
        if(!weapons.empty())flags|=hud_pulse;
        if(!match_||(!match_->racing()&&match_->stats().result==play::MatchResult::running)){
            for(const auto& w:weapons)if(w.available&&w.turret&&w.group==selected_group()){
                flags|=hud_turret;
                if(match_?match_->camera_aim():session_.camera_aim())flags|=hud_camera_aim;
                if(match_?match_->scoped():session_.scoped())flags|=hud_scope;
                if(match_&&match_->locked_target())flags|=hud_target_lock;
                break;
            }
        }
        if(automatic_draft_trial())return hud_driving|hud_draft_trial|hud_auto_trial;
        if(draft_trial_active())return flags|hud_draft_trial;
        if(match_){
            flags|=hud_match;
            if(match_->tanks()){
                flags|=hud_tanks;
                if(match_->stats().result!=play::MatchResult::running)flags|=hud_tank_review;
            }
            else flags|=hud_mission;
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
} // namespace cv::editor
