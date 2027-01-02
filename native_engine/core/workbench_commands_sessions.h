#pragma once
// Included by workbench.h after the class declaration. Keep dispatch order in command().
namespace cv::editor {
inline std::optional<std::string> Workbench::command_sessions(std::string_view action,std::string_view payload){
        if(action=="shared_host"){
            if(shared_||map_editing_)return "Leave current workspace and open vehicle editor first";
            json::Value value;int port=0;
            if(!json::Parser(payload).parse(value))return "Invalid shared editor settings";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=3||!domain::integer(&(*row)[1],1024,65535,port))return "Invalid port";
            const auto* ip=(*row)[0].as<std::string>();const auto* code=(*row)[2].as<std::string>();
            if(!ip||!code||!net::valid_room_code(*code))return "Invalid address or invitation";
            auto room=net::SharedEditorRoom::host(editor_.design(),static_cast<std::uint16_t>(port),*code);
            if(!room)return "Could not open shared editor";
            room->enable_discovery(); // manual IP/invitation remains usable if UDP is unavailable
            private_editor_=editor_;shared_=std::move(*room);
            Editor workspace;
            if(action=="shared_host")workspace.set_design(editor_.design());
            editor_=std::move(workspace);clear_selection();
            return "Shared editor opened. Pull latest draft before guest editing.";
        }
        if(action=="shared_invitation"){
            auto invite=shared_?shared_->invitation():std::nullopt;
            return invite?"SHARED INVITATION\n"+*invite:"Only the active shared editor host can share an invitation";
        }
        if(action.starts_with("shared_")){
            if(!shared_)return "No shared editor room";
            if(action=="shared_status")return "SHARED EDITOR\n"+shared_status();
            if(action=="shared_auto"){
                if(shared_auto_){stop_shared_auto();return "Automatic sync OFF";}
                if(!shared_->ready()||!shared_->base()||shared_->pending()||shared_->needs_pull())return "Pull latest draft and wait for pending changes first";
                shared_auto_=true;shared_due_={};return "Automatic sync ON; conflicts pause synchronization";
            }
            if(action=="shared_pull"){
                stop_shared_auto();return pull_shared()?"Shared revision loaded":"Wait for room synchronization";
            }
            if(action=="shared_publish"||action=="shared_merge"){
                stop_shared_auto();
                return shared_->publish(editor_.design(),action=="shared_merge")?"Proposal submitted; check room status":shared_->status();
            }
            if(action=="shared_undo"||action=="shared_redo"){
                if(!shared_->hosting())return "Only host can change room history";
                stop_shared_auto();
                return shared_->history_step(action=="shared_redo")?"New room revision; pull latest to update workspace":"No room history operation available";
            }
            if(action=="shared_leave"||action=="shared_keep"){
                if(action=="shared_leave")editor_=std::move(*private_editor_);
                stop_shared_auto();shared_.reset();private_editor_.reset();clear_selection();
                return action=="shared_keep"?"Local workspace kept; disconnected":"Original private draft restored";
            }
            return "Unknown shared editor command";
        }
        if(shared_&&(action=="play"||action.starts_with("lan_")||action.starts_with("match_")||action.starts_with("convoy_")||action.starts_with("map_")||action=="blueprint_export"))
            return "Leave shared room with Keep local draft before playing, exporting or editing maps";
        if(action=="lan_host"||action=="lan_host_coop"||action=="lan_host_duel"||action=="lan_host_teams"||action=="lan_host_service"||action=="lan_host_race"||action=="lan_host_capture"||action=="lan_host_slalom"){
            if(map_editing_)return "Return to vehicle editor first";
            json::Value value;int port=0;
            if(!json::Parser(payload).parse(value))return "Invalid LAN settings";
            std::optional<play::LanPlay> candidate;
            {
                int capacity=8,selected=0,discover=0;
                const auto* row=value.as<json::Value::Array>();
                if(!row||row->size()!=5||!domain::integer(&(*row)[0],1024,65535,port)||
                   !domain::integer(&(*row)[1],1,8,capacity)||!domain::integer(&(*row)[2],0,5,selected)||
                   !domain::integer(&(*row)[3],0,1,discover))return "Invalid room settings";
                const auto* code=(*row)[4].as<std::string>();if(!code||!net::valid_room_code(*code))return "Invalid room code";
                const bool cooperative=action=="lan_host_coop";
                const bool highland=selected==5;
                const auto competition=action=="lan_host_duel"?net::Competition::duel:action=="lan_host_teams"?net::Competition::teams:action=="lan_host_service"?net::Competition::service_duel:action=="lan_host_race"?net::Competition::race:action=="lan_host_capture"?(highland?net::Competition::highland_capture:net::Competition::capture):action=="lan_host_slalom"?net::Competition::slalom:net::Competition::none;
                if(highland&&(cooperative||(competition!=net::Competition::duel&&competition!=net::Competition::teams&&competition!=net::Competition::highland_capture)))return "Highland LAN supports duel, teams and capture only";
                if(competition!=net::Competition::none&&(static_cast<unsigned>(capacity)!=net::match_capacity(competition)||(selected&&!highland)))return "Match requires configured team size and built-in arena";
                if(selected>1&&!cooperative&&!highland)return "Invalid room settings";
                if(selected==1&&!map_enabled_)return "Select or import a map first";
                std::optional<maps::Definition> builtin;
                if(selected==2)builtin=play::convoy_route();
                if(selected==3)builtin=play::convoy_supply_route();
                if(selected==4)builtin=net::cooperative_relay_map();
                const auto* map=selected==1?&map_editor_.design():builtin?&*builtin:nullptr;
                if(map){
                    const auto reason=maps::admission(*map,editor_.design());if(!reason.empty())return reason;
                    if(cooperative){
                        const auto contract=net::CoopCargo::create(*map);
                        if(!contract)return "Selected map requires supported cargo-only goals for co-op";
                        if(contract->relay()&&capacity<2)return "Cargo relay requires at least two player slots";
                    }
                }
                candidate=play::LanPlay::host(editor_.design(),static_cast<std::uint16_t>(port),"0.0.0.0",cooperative,static_cast<unsigned>(capacity),map,discover!=0,competition,*code,highland);
            }
            if(!candidate)return "LAN start failed: check draft, address, port and network";
            lan_=std::move(*candidate);editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
        if(action=="convoy_start"||action=="convoy_route"||action=="convoy_supply"||action=="convoy_recovery"||action=="convoy_maintenance"||action=="convoy_workshop"||action=="convoy_funded_repair"||action=="convoy_funded_workshop"||action=="convoy_relay"){
            if(map_editing_)return "Return to vehicle editor first";
            auto c=play::ConvoySession::create(editor_.design(),action=="convoy_route",action=="convoy_supply",action=="convoy_recovery",action=="convoy_maintenance",action=="convoy_workshop"||action=="convoy_funded_workshop",action=="convoy_funded_repair"||action=="convoy_funded_workshop",action=="convoy_relay");if(!c)return "Convoy spawn invalid or body budget exceeded";
            convoy_=std::move(*c);editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
        // Preserve the original drill and duration payloads. An optional
        // suffix selects match-local behavior without modifying the draft.
        auto style=play::BotStyle::standard;
        std::optional<play::BotStyle> requested_profile;
        if(action=="match_tanks"||action=="match_duel"||action=="match_free"){
            const auto split=payload.find(':');
            if(split!=std::string_view::npos){
                const auto parsed=play::bot_style(payload.substr(split+1));
                if(!parsed)return "Unknown bot profile";
                requested_profile=parsed;
                style=*parsed;
                payload=payload.substr(0,split);
            }
            if(action=="match_duel"&&!payload.empty())return "Unknown bot profile";
            if(style==play::BotStyle::mixed&&action!="match_free"&&payload!="ffa")return "Unknown bot profile";
        }
        if(action=="match_tanks"){
            if(payload=="map"||payload=="flank"||payload=="crossroads"){
                if(payload=="map"&&style!=play::BotStyle::standard)return "Unknown bot profile";
                if(map_stage_point_||placement_pending_)return "Confirm or cancel placement first";
                auto scenario=map_editor_.snapshot();
                if(payload=="map"){
                    if(!map_enabled_||!scenario->tanks||scenario->tanks->rivals.empty())
                        return "Add a rival start in Map objectives first";
                }else{
                    auto preset=play::tank_scenario_template(payload,requested_profile);
                    if(!preset)return "Invalid tank scenario";
                    scenario=std::make_shared<const maps::Definition>(std::move(*preset));
                }
                auto next=play::MatchSession::create_tanks(play::TankDrill::duel,style,scenario);
                if(!next)return "Check tank starts and patrol points for space, terrain and obstacles";
                match_=std::move(*next);editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
            }
            if(map_editing_||placement_pending_)return "Open the private vehicle editor without pending previews";
            auto drill=play::tank_drill(payload);
            if(!drill)return "Unknown tank drill";
            auto next=play::MatchSession::create_tanks(*drill,style);
            if(!next)return "Tank training unavailable";
            match_=std::move(*next);editing_=false;++terrain_revision_;return "OK PLAY";
        }
        if(action=="match_highland_capture"||action=="match_highland_duel"||action=="match_highland_teams"||action=="match_duel"||action=="match_teams"||action=="match_service_duel"||action=="match_patrol"||action=="match_freight"||action=="match_free"||action=="match_capture"||action=="match_resource"||action=="match_race_sprint"||action=="match_race_slalom"||action=="match_race_mixed"||action=="match_race_circuit"){
            if(map_editing_)return "Return to vehicle editor first";
            unsigned seconds=180;
            if(action=="match_free"&&!payload.empty()){
                json::Value value;int duration=0;
                if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,600,duration))return "Invalid match duration";
                seconds=static_cast<unsigned>(duration);
            }
            auto m=play::MatchSession::create(editor_.design(),(action=="match_duel"||action=="match_highland_duel")?play::MatchMode::duel:(action=="match_teams"||action=="match_highland_teams")?play::MatchMode::teams:action=="match_patrol"?play::MatchMode::patrol:action=="match_freight"?play::MatchMode::freight:action=="match_free"?play::MatchMode::free_for_all:(action=="match_capture"||action=="match_highland_capture")?play::MatchMode::capture:action=="match_resource"?play::MatchMode::resource_duel:action=="match_race_sprint"?play::MatchMode::race_sprint:action=="match_race_slalom"?play::MatchMode::race_slalom:action=="match_race_mixed"?play::MatchMode::race_mixed:action=="match_race_circuit"?play::MatchMode::race_circuit:play::MatchMode::service_duel,seconds,action=="match_highland_duel"||action=="match_highland_teams"||action=="match_highland_capture",style);
            if(!m)return "Match spawn invalid; check design and body budget";
            match_=std::move(*m);editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
    return std::nullopt;
}
}
