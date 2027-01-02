#pragma once
// Included by workbench.h after the class declaration. Keep dispatch order in command().
namespace cv::editor {
inline std::optional<std::string> Workbench::command_maps(std::string_view action,std::string_view payload){
        if(action=="map_demo"){clear_map_stage();map_enabled_=false;map_editing_=false;++terrain_revision_;invalidate();return "OK EDIT";}
        if(action=="map_contract"){
            if(map_editing_)return "Return to vehicle editor first";
            auto map=engineering::contract(payload);
            if(!map||!map_editor_.replace(std::move(*map)))return "Invalid official contract";
            map_enabled_=true;map_changed();return "Official contract selected; choose PLAY";
        }
        if(action=="map_race_trial"){
            if(map_editing_)return "Return to vehicle editor first";
            auto map=engineering::race_trial(payload);
            if(!map||!map_editor_.replace(std::move(*map)))return "Invalid time trial";
            map_enabled_=true;map_changed();return "Time trial selected; choose PLAY";
        }
        if(action=="map_career_challenge"){
            if(map_editing_)return "Return to vehicle editor first";
            auto map=engineering::career_challenge(payload);
            if(!map||!map_editor_.replace(std::move(*map)))return "Invalid career challenge";
            map_enabled_=true;map_changed();return "Career challenge selected; choose PLAY to start";
        }
        if(action=="map_pulse"){if(!map_editor_.replace(engineering::pulse_yard()))return "Invalid pulse yard";map_enabled_=true;map_changed();return "Pulse training yard selected";}
        if(action=="map_stress"){if(!map_editor_.replace(maps::stress_yard()))return "Invalid stress yard";map_enabled_=true;map_changed();return "Physics stress yard selected";}
        if(action=="map_moving"){if(!map_editor_.replace(maps::moving_yard()))return "Invalid moving yard";map_enabled_=true;map_changed();return "Moving platform yard selected";}
        if(action=="map_proving"){map_editor_.replace(maps::proving_ground());map_enabled_=true;map_changed();return "Proving ground selected";}
        if(action=="map_delivery"||action=="map_crane"){
            if(!map_editor_.replace(engineering::yard(action=="map_crane")))return "Yard invalid";
            map_enabled_=true;map_changed();return "Engineering mission selected";
        }
        if(action=="map_edit"){map_enabled_=true;map_editing_=true;map_changed();return "OK MAP";}
        if(action=="map_exit"){clear_map_stage();map_editing_=false;++terrain_revision_;invalidate();return "OK EDIT";}
        if(action=="map_import"){if(!map_editor_.import(payload))return "Invalid map";map_enabled_=true;map_changed();return "Map imported";}
        if(action=="map_tank_template"){
            auto preset=play::tank_scenario_template(payload);
            if(!preset||!map_editor_.replace(std::move(*preset)))return "Invalid tank scenario";
            map_enabled_=true;map_editing_=true;map_tool_="select";map_changed();
            focus_map({0,0,0},65,1.18);map_camera_.yaw=play::TankTraining::pi;
            return "OK MAP";
        }
        if(action=="map_tanks_check"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            const auto& d=map_editor_.design();
            if(!d.tanks||d.tanks->rivals.empty())return "Add a rival start in Map objectives first";
            auto arena=physics::Arena::create(d);
            if(!arena||!play::TankTraining::routes_clear(*arena,d))return "Route blocked. Check cover positions and patrol paths";
            const auto design=engineering::preset("tracked_rover");
            if(!design||!play::TankTraining::spawn_scenario(*arena,*design,d,false))
                return "Check tank starts and patrol points for space, terrain and obstacles";
            return "Starts and routes checked. Moving obstacles may change the path";
        }
        if(action=="map_tanks_ui"||action=="map_tanks_set"){
            if(!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();
            const auto setup=d.tanks.value_or(maps::TankScenario{});
            if(action=="map_tanks_ui"){
                return "MAP TANKS1\t"+std::to_string(terrain_revision_)+"\t"+std::to_string(setup.seconds)+
                    "\t"+std::to_string(setup.survive)+"\t"+std::to_string(setup.profile)+
                    "\t"+std::to_string(setup.rivals.size())+"\t"+std::to_string(setup.patrol.size())+"\t"+std::to_string(setup.cover.size());
            }
            if(map_stage_point_||map_stage_candidate_)return "Confirm or cancel map placement first";
            json::Value data;
            if(!json::Parser(payload).parse(data))return "Invalid tank scenario";
            const auto* a=data.as<json::Value::Array>();
            if(!a||a->size()!=5)return "Invalid tank scenario";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen tank scenario";
            auto changed=d;changed.tanks=setup;
            auto& scenario=*changed.tanks;
            unsigned rule=0,operation=0;
            if(!maps::uint((*a)[1],30,120,scenario.seconds)||!maps::uint((*a)[2],0,1,rule)||
                !maps::uint((*a)[3],0,3,scenario.profile)||!maps::uint((*a)[4],0,4,operation))return "Invalid tank scenario";
            scenario.survive=rule!=0;
            if(operation==1||operation==2||operation==4){
                auto& points=operation==1?scenario.rivals:operation==2?scenario.patrol:scenario.cover;
                if(points.empty())return "Invalid tank scenario";
                points.pop_back();
            }else if(operation==3)changed.tanks.reset();
            if(!map_editor_.replace(std::move(changed)))return "Invalid tank scenario";
            map_changed();return "Tank scenario updated";
        }
        if(action=="map_briefing"){
            if(!map_enabled_)return "Select or import a map first";
            const auto& d=map_editor_.design();const auto& r=d.rules;
            // Reuse the canonical map identity used by career receipts.
            // map_changed invalidates it on edits and imports.
            if(!map_identity_cache_)map_identity_cache_=engineering::career_map_id(d);
            const auto advice=engineering::expedition_advice(*map_identity_cache_);
            std::string out="MAP BRIEFING\n"+std::to_string(d.time_limit)+"\t"+std::to_string(r.max_components)+"\t"+
                std::to_string(r.max_mass)+"\t"+std::to_string(r.min_block_integrity)+"\t"+
                std::to_string(r.gold_seconds)+"\t"+std::to_string(r.silver_seconds)+"\t"+
                std::to_string(d.goals.size())+"\t"+std::to_string(d.targets.size())+"\t"+
                std::string(advice.preset)+"\t"+std::string(advice.hint);
            for(const auto& g:d.goals)out+="\n"+std::to_string(g.body)+"\t"+std::to_string(g.center.x)+"\t"+
                std::to_string(g.center.y)+"\t"+std::to_string(g.center.z)+"\t"+std::to_string(g.radius)+"\t"+
                std::to_string(g.vertical)+"\t"+std::to_string(g.max_speed)+"\t"+std::to_string(g.dwell)+"\t"+
                std::to_string(static_cast<unsigned>(g.condition));
            const auto reason=maps::admission(d,editor_.design());
            return out+"\n"+(reason.empty()?"OK":reason);
        }
        if(action=="map_links_ui"){
            if(!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();
            const auto world=maps::compile_world(d);if(!world)return "Invalid map links";
            const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
            std::string out="MAP LINKS1\n"+std::to_string(terrain_revision_);
            for(const auto& [id,body]:world->bodies()){
                if(world->moving_platform(id))continue;
                const auto p=body.pose().center;
                out+="\nB\t"+std::to_string(id)+"\t"+number(p.x)+"\t"+number(p.y)+"\t"+number(p.z);
            }
            for(const auto& l:d.links){
                out+="\nL";
                for(double n:maps::link_values(l))out+="\t"+number(n);
            }
            return out;
        }
        if(action=="map_link_checked"||action=="map_link_delete"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            const bool erase=action=="map_link_delete";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map links";
            const auto* a=value.as<json::Value::Array>();unsigned index=0;
            if(!a||a->size()!=(erase?2u:16u)||!maps::uint((*a)[1],erase?1u:0u,128,index))return "Invalid map links";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen link inspector";
            if(erase){
                if(!map_editor_.erase_link(index))return "Invalid map links";
                map_changed();return "Map link deleted";
            }
            maps::Link l;unsigned kind=0;
            if(!maps::uint((*a)[2],1000,1000000,l.a)||!maps::uint((*a)[3],0,1000000,l.b)||
                !maps::uint((*a)[4],0,2,kind)||!maps::vec(*a,5,l.pa)||!maps::vec(*a,8,l.pb)||
                !maps::number((*a)[11],l.rest)||!maps::number((*a)[12],l.stiffness)||!maps::number((*a)[13],l.damping)||
                !maps::number((*a)[14],l.max_force)||!maps::number((*a)[15],l.break_force))return "Invalid map links";
            l.kind=static_cast<frame::FlexKind>(kind);
            auto changed=map_editor_.configure_link(index,l);
            if(!changed.has_value())return "Invalid map links";
            if(*changed)map_changed();
            return "Map link saved";
        }
        if(action=="map_operation_ui"||action=="map_operation_checked"){
            if(!map_editing_)return "Open map editor first";
            if(!map_selected_||map_stage_point_)return "Select a map element first";
            const auto s=*map_selected_;
            const unsigned kind=s.kind==maps::Element::object?0u:s.kind==maps::Element::bridge?1u:2u;
            if(action=="map_operation_ui"){
                if(payload!="duplicate"&&payload!="erase")return "Invalid map operation";
                const auto& d=map_editor_.design();
                unsigned count=kind==0?1u:0u;
                if(kind==1){
                    auto it=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& b){return b.first_id==s.id;});
                    if(it==d.bridges.end())return "Invalid map selection";
                    count=it->segments;
                }
                const auto member=[&](BodyId id){return count&&id>=s.id&&id-s.id<count;};
                const auto links=std::count_if(d.links.begin(),d.links.end(),[&](const auto& l){return member(l.a)||member(l.b);});
                const auto goals=std::count_if(d.goals.begin(),d.goals.end(),[&](const auto& g){return member(g.body);});
                const auto targets=std::count_if(d.targets.begin(),d.targets.end(),[&](const auto& t){return member(t.body);});
                return "MAP OP1\t"+std::string(payload)+"\t"+std::to_string(terrain_revision_)+"\t"+std::to_string(kind)+"\t"+
                    std::to_string(s.id)+"\t"+std::to_string(count)+"\t"+std::to_string(links)+"\t"+std::to_string(goals)+"\t"+std::to_string(targets);
            }
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map operation";
            const auto* a=value.as<json::Value::Array>();unsigned expectedKind=0,id=0;
            if(!a||a->size()!=7||!maps::uint((*a)[2],0,2,expectedKind)||!maps::uint((*a)[3],1,1000000,id))return "Invalid map operation";
            const auto* op=(*a)[0].as<std::string>();const auto* rev=(*a)[1].as<std::string>();
            if(!op||!rev||(*op!="duplicate"&&*op!="erase"))return "Invalid map operation";
            if(*rev!=std::to_string(terrain_revision_)||expectedKind!=kind||id!=s.id)return "Map selection changed; reopen action";
            Vec3 offset{};if(!maps::vec(*a,4,offset))return "Invalid map operation";
            if(*op=="erase"){
                if(norm(offset)!=0||!map_editor_.erase(s))return "Invalid map operation";
                map_changed();return "Map element deleted";
            }
            auto copied=map_editor_.duplicate(s,offset);
            if(!copied)return "Map copy rejected (geometry or budget)";
            map_changed();map_selected_=*copied;map_tool_="select";invalidate();return "Map element duplicated";
        }
        if(action=="map_transform_ui"||action=="map_transform_checked"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            if(!map_selected_||map_selected_->kind!=maps::Element::object)return "Select a map object first";
            const auto s=*map_selected_;
            const auto& d=map_editor_.design();
            const auto it=std::find_if(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==s.id;});
            if(it==d.objects.end())return "Invalid map selection";
            const bool linked=maps::object_linked(d,s.id);
            if(action=="map_transform_ui"){
                // Bits 1/2/4/8 correspond to move/rotate/scale/copy.
                return "MAP TRANSFORM1\t"+std::to_string(terrain_revision_)+"\t"+std::to_string(s.id)+"\t"+std::to_string(linked?8u:15u);
            }
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map transform";
            const auto* a=value.as<json::Value::Array>();unsigned id=0,mode=0;
            if(!a||a->size()!=3||!maps::uint((*a)[1],1000,1000000,id)||!maps::uint((*a)[2],0,3,mode))return "Invalid map transform";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_)||id!=s.id)return "Map selection changed; reopen action";
            if(linked&&mode!=3)return "Linked object: only copying is available";
            constexpr const char* tools[]={"move_object","rotate_object","scale_object","copy_object"};
            map_tool_=tools[mode];
            return start_map_move(s);
        }
        if(action=="map_selection_ui"){
            if(!map_editing_)return "Open map editor first";
            if(!map_selected_||map_stage_point_)return "Select a map element first";
            // Selection and the inspector's revision are captured together on the
            // GL owner thread; the client does not infer a target from old HUD text.
            const auto s=*map_selected_;
            const char* kind=s.kind==maps::Element::object?"object":s.kind==maps::Element::bridge?"bridge":"goal";
            const char* getter=s.kind==maps::Element::object?"map_objects_ui":s.kind==maps::Element::bridge?"map_bridges_ui":"map_goals_get";
            return "MAP SELECTED1\n"+std::string(kind)+"\t"+std::to_string(s.id)+"\n"+command(getter);
        }
        if(action=="map_goals_get"){
            if(!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();
            const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
            std::string out="MAP GOALS\n"+std::to_string(terrain_revision_)+"\t"+std::to_string(d.goals.size());
            for(const auto& g:d.goals)out+="\n"+std::to_string(g.body)+"\t"+number(g.center.x)+"\t"+
                number(g.center.y)+"\t"+number(g.center.z)+"\t"+number(g.radius)+"\t"+
                number(g.vertical)+"\t"+number(g.max_speed)+"\t"+number(g.dwell)+"\t"+
                std::to_string(static_cast<unsigned>(g.condition));
            // Include only dynamic cargo candidates; zero is the vehicle.
            out+="\n0";
            for(const auto& o:d.objects)if(!o.fixed&&!o.motion&&o.prop.kind!=PropKind::platform)out+="\t"+std::to_string(o.prop.id);
            return out;
        }
        if(action=="map_goal_set"){
            if(!map_editing_)return "Open map editor first";
            json::Value value;
            if(!json::Parser(payload).parse(value))return "Invalid goal settings";
            const auto* a=value.as<json::Value::Array>();
            if(!a||a->size()!=12)return "Invalid goal settings";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen goal settings";
            unsigned index=0,destination=0,condition=0;maps::Goal g;
            if(!maps::uint((*a)[1],1,64,index)||!maps::uint((*a)[2],1,64,destination)||
               !maps::uint((*a)[3],0,1000000,g.body)||!maps::vec(*a,4,g.center)||
               !maps::number((*a)[7],g.radius)||!maps::number((*a)[8],g.vertical)||
               !maps::number((*a)[9],g.max_speed)||!maps::number((*a)[10],g.dwell)||
               !maps::uint((*a)[11],0,2,condition))return "Invalid goal settings";
            g.condition=static_cast<maps::CargoCondition>(condition);
            if(!map_editor_.configure_goal(index-1,destination-1,g))return "Invalid goal settings";
            map_changed();return "Goal settings saved";
        }
        if(action=="map_objects_ui"){
            if(!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();
            const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
            std::string out="MAP OBJECTS1\n"+std::to_string(terrain_revision_);
            for(const auto& o:d.objects){
                const auto id=o.prop.id;
                unsigned flags=(o.fixed?1u:0u)|(o.motion?2u:0u)|(maps::object_target(d,id)?4u:0u)|
                    (maps::object_linked(d,id)?8u:0u)|(map_selected_&&*map_selected_==maps::Selection{maps::Element::object,id}?16u:0u);
                out+="\n"+std::to_string(id)+"\t"+std::to_string(static_cast<unsigned>(o.prop.kind))+"\t"+std::to_string(flags);
                for(double n:maps::object_values(d,o))out+="\t"+number(n);
            }
            return out;
        }
        if(action=="map_object_select"||action=="map_object_checked"){
            if(!map_editing_)return "Open map editor first";
            const bool select=action=="map_object_select";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map object settings";
            const auto* a=value.as<json::Value::Array>();unsigned id=0;
            if(!a||(select?a->size()!=2u:(a->size()!=15u&&a->size()!=18u))||!maps::uint((*a)[1],1000,1000000,id))return "Invalid map object settings";
            if(!select&&map_stage_point_)return "Confirm or cancel map placement first";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen object inspector";
            const auto& d=map_editor_.design();
            if(std::none_of(d.objects.begin(),d.objects.end(),[&](const auto& o){return o.prop.id==id;}))return "Invalid map object settings";
            if(!select){
                maps::ObjectValues v{};
                for(std::size_t i=0;i<v.size();++i)if(!maps::number((*a)[i+2],v[i]))return "Invalid map object settings";
                Vec3 degrees{};
                if(a->size()==18&&!maps::vec(*a,15,degrees))return "Invalid map object settings";
                auto changed=map_editor_.configure_object(id,v,degrees);
                if(!changed.has_value())return "Invalid map object settings";
                if(*changed)map_changed();
            }
            clear_map_stage();map_tool_="select";map_selected_=maps::Selection{maps::Element::object,id};bridge_start_.reset();invalidate();
            return select?"Selected map element #"+std::to_string(id):"Map object settings saved";
        }
        if(action=="map_bridges_ui"){
            if(!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();
            const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
            std::string out="MAP BRIDGES1\n"+std::to_string(terrain_revision_);
            for(const auto& b:d.bridges){
                const unsigned flags=(maps::bridge_referenced(d,b)?1u:0u)|
                    (map_selected_&&*map_selected_==maps::Selection{maps::Element::bridge,b.first_id}?2u:0u);
                out+="\n"+std::to_string(b.first_id)+"\t"+std::to_string(flags);
                for(double n:maps::bridge_values(b))out+="\t"+number(n);
            }
            return out;
        }
        if(action=="map_bridge_select"||action=="map_bridge_checked"){
            if(!map_editing_)return "Open map editor first";
            const bool select=action=="map_bridge_select";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid bridge settings";
            const auto* a=value.as<json::Value::Array>();unsigned id=0;
            if(!a||a->size()!=(select?2u:16u)||!maps::uint((*a)[1],1000,1000000,id))return "Invalid bridge settings";
            const auto* rev=(*a)[0].as<std::string>();
            if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen bridge inspector";
            const auto& d=map_editor_.design();
            if(std::none_of(d.bridges.begin(),d.bridges.end(),[&](const auto& b){return b.first_id==id;}))return "Invalid bridge settings";
            if(!select){
                maps::BridgeValues v{};
                for(std::size_t i=0;i<v.size();++i)if(!maps::number((*a)[i+2],v[i]))return "Invalid bridge settings";
                auto changed=map_editor_.configure_bridge(id,v);
                if(!changed.has_value())return "Invalid bridge settings";
                if(*changed)map_changed();
            }
            clear_map_stage();map_tool_="select";map_selected_=maps::Selection{maps::Element::bridge,id};bridge_start_.reset();invalidate();
            return select?"Selected map element #"+std::to_string(id):"Bridge settings saved";
        }
        if(map_editing_&&action=="map_view"){
            const auto& d=map_editor_.design();const auto& t=d.terrain;
            const double span=std::max((t.nx-1)*t.spacing,(t.nz-1)*t.spacing);
            if(payload=="fit"||payload=="top"){
                Vec3 p{t.x+(t.nx-1)*t.spacing*0.5,0,t.z+(t.nz-1)*t.spacing*0.5};
                p.y=map_ground_.sample(p).height;
                focus_map(p,std::max(8.0,span*1.1),payload=="top"?1.45:0.85);
            }else if(payload=="spawn")focus_map(d.spawn,16,0.85);
            else if(payload=="selection"){
                if(!map_selected_)return "Select a map element first";
                if(dirty_)rebuild();
                const auto& picks=map_preview_.get(map_editor_).picks;
                auto it=std::find_if(picks.begin(),picks.end(),[&](const auto& v){return v.first==*map_selected_;});
                if(it==picks.end())return "Select a map element first";
                if(map_selected_->kind==maps::Element::bridge){
                    auto b=std::find_if(d.bridges.begin(),d.bridges.end(),[&](const auto& row){return row.first_id==map_selected_->id;});
                    if(b==d.bridges.end())return "Select a map element first";
                    focus_map((b->start+b->end)*0.5,std::max(12.0,norm(b->end-b->start)*1.5),0.85);
                }else focus_map(it->second.center,12,0.85);
            }else if(payload=="grid"){
                map_grid_=!map_grid_;invalidate();return map_grid_?"Map grid enabled":"Map grid disabled";
            }else{
                Vec3 delta{};
                if(payload=="west")delta.x=-4;else if(payload=="east")delta.x=4;
                else if(payload=="north")delta.z=-4;else if(payload=="south")delta.z=4;
                else return "Unknown map view action";
                auto p=map_camera_.target+delta;
                p.x=std::clamp(p.x,-1000.0,1000.0);p.z=std::clamp(p.z,-1000.0,1000.0);
                p.y=map_ground_.sample(p).height;map_camera_.target=p;
            }
            return "Map camera updated";
        }
        if(action=="map_plants_get"||action=="map_plants_clear"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            if(action=="map_plants_get")return "MAP PLANTS1\n"+std::to_string(terrain_revision_)+"\t"+
                std::to_string(map_editor_.design().plants.size());
            if(payload!=std::to_string(terrain_revision_))return "Map changed; reopen vegetation settings";
            if(map_editor_.design().plants.empty())return "Vegetation cleared";
            if(!map_editor_.set_plants({}))return "Map edit rejected (geometry or budget)";
            map_changed();return "Vegetation cleared";
        }
        if(action=="map_water_get"||action=="map_water_checked"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            if(action=="map_water_get"){
                std::string out="MAP WATER1\n"+std::to_string(terrain_revision_);
                for(const auto& w:map_editor_.design().water){
                    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17);
                    s<<"\n"<<w.x_min<<"\t"<<w.z_min<<"\t"<<w.x_max<<"\t"<<w.z_max<<"\t"<<w.level;out+=s.str();
                }
                return out;
            }
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid water regions";
            const auto* rows=value.as<json::Value::Array>();
            if(!rows||rows->empty()||rows->size()>max_water_regions+1)return "Invalid water regions";
            const auto* revision=(*rows)[0].as<std::string>();
            if(!revision||*revision!=std::to_string(terrain_revision_))return "Map changed; reopen water settings";
            std::vector<WaterRegion> water;
            for(std::size_t i=1;i<rows->size();++i){
                const auto* a=(*rows)[i].as<json::Value::Array>();WaterRegion w;
                if(!a||a->size()!=5||!maps::number((*a)[0],w.x_min)||!maps::number((*a)[1],w.z_min)||
                    !maps::number((*a)[2],w.x_max)||!maps::number((*a)[3],w.z_max)||!maps::number((*a)[4],w.level))return "Invalid water regions";
                water.push_back(w);
            }
            if(water==map_editor_.design().water)return "Water regions saved";
            if(!map_editor_.set_water(std::move(water)))return "Invalid water regions";
            map_changed();return "Water regions saved";
        }
        if(action=="map_refine_get"||action=="map_refine_checked"){
            if(!map_editing_)return "Open map editor first";
            if(map_stage_point_)return "Confirm or cancel map placement first";
            const auto& t=map_editor_.design().terrain;
            if(action=="map_refine_checked"&&payload!=std::to_string(terrain_revision_))
                return "Map changed; reopen terrain refinement";
            if(!maps::can_refine_terrain(t))return "Terrain refinement limit reached";
            if(action=="map_refine_get")return "MAP REFINE1\n"+std::to_string(terrain_revision_)+"\t"+
                std::to_string(t.nx)+"\t"+std::to_string(t.nz)+"\t"+std::to_string(t.spacing);
            if(!map_editor_.refine_terrain())return "Terrain refinement failed";
            map_changed();return "Terrain grid refined";
        }
        if(action=="map_height_get"){
            if(!map_editing_)return "Open map editor first";
            const unsigned mode=map_tool_=="lower"?1u:map_tool_=="level"?2u:0u;
            return "MAP HEIGHT1\n"+std::to_string(mode)+"\t"+std::to_string(map_height_radius_)+"\t"+
                std::to_string(map_height_step_)+"\t"+std::to_string(map_level_height_);
        }
        if(action=="map_height_config"){
            if(!map_editing_)return "Open map editor first";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid height brush";
            const auto* a=value.as<json::Value::Array>();unsigned mode=0,radius=0;double step=0,level=0;
            if(!a||a->size()!=4||!maps::uint((*a)[0],0,2,mode)||!maps::uint((*a)[1],0,3,radius)||
                !maps::number((*a)[2],step)||!maps::range(step,0.1,2)||!maps::number((*a)[3],level)||!maps::range(level,-20,20))return "Invalid height brush";
            map_height_radius_=radius;map_height_step_=step;map_level_height_=level;
            map_tool_=mode==0?"raise":mode==1?"lower":"level";
            map_selected_.reset();clear_map_stage();invalidate();return "Height brush ready";
        }
        if(action=="map_brush_at"){
            if(!map_editing_)return "Open map editor first";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map placement coordinates";
            const auto* a=value.as<json::Value::Array>();Vec3 p{};
            if(!a||a->size()!=2||!maps::number((*a)[0],p.x)||!maps::number((*a)[1],p.z)||!maps::location(p))return "Invalid map placement coordinates";
            p.y=map_ground_.sample(p).height;
            return apply_map_brush(p);
        }
        if(action=="map_paint_get"){
            if(!map_editing_)return "Open map editor first";
            return "MAP BRUSH1\n"+std::to_string(static_cast<unsigned>(map_surface_))+"\t"+std::to_string(map_brush_);
        }
        if(action=="map_paint_config"){
            if(!map_editing_)return "Open map editor first";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid surface brush";
            const auto* a=value.as<json::Value::Array>();unsigned surface=0,radius=0;
            if(!a||a->size()!=2||!maps::uint((*a)[0],0,static_cast<int>(Surface::sand),surface)||!maps::uint((*a)[1],0,3,radius))return "Invalid surface brush";
            static_assert(static_cast<unsigned>(Surface::asphalt)==0&&static_cast<unsigned>(Surface::grass)==1&&
                static_cast<unsigned>(Surface::gravel)==2&&static_cast<unsigned>(Surface::mud)==3&&static_cast<unsigned>(Surface::ice)==4&&static_cast<unsigned>(Surface::sand)==5,
                "Android surface selector order must match native enum");
            map_surface_=static_cast<Surface>(surface);map_brush_=radius;map_tool_="paint";
            map_selected_.reset();clear_map_stage();invalidate();return "Surface brush ready";
        }
        if(action=="map_rules_get"||action=="map_rules_ui"){
            const bool checked=action=="map_rules_ui";
            if(checked&&!map_editing_)return "Open map editor first";
            const auto& d=map_editor_.design();const auto& r=d.rules;
            const auto number=[](double n){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<n;return s.str();};
            const std::string header=checked?"MAP RULES1\n"+std::to_string(terrain_revision_)+"\t"+std::to_string(d.goals.size())+"\t":"MAP RULES\n";
            return header+
                number(d.time_limit)+"\t"+std::to_string(r.max_components)+"\t"+
                number(r.max_mass)+"\t"+number(r.min_block_integrity)+"\t"+
                number(r.gold_seconds)+"\t"+number(r.silver_seconds);
        }
        if(action=="map_rules_set"||action=="map_rules_checked"){
            if(action=="map_rules_checked"&&!map_editing_)return "Open map editor first";
            json::Value val;if(!json::Parser(payload).parse(val))return "Invalid rules";
            const auto* a=val.as<json::Value::Array>();maps::Rules r;double limit=0;
            const bool checked=action=="map_rules_checked";const std::size_t offset=checked?1:0;
            if(!a||a->size()!=6+offset)return "Invalid rules";
            if(checked){
                const auto* rev=(*a)[0].as<std::string>();
                if(!rev||*rev!=std::to_string(terrain_revision_))return "Map changed; reopen contract rules";
            }
            if(!maps::number((*a)[offset],limit)||!maps::read_rules(*a,offset+1,r))
                return "Invalid rules (objectives required, check bounds and medal times)";
            const auto& d=map_editor_.design();const auto& old=d.rules;
            if(d.time_limit==limit&&old.max_components==r.max_components&&old.max_mass==r.max_mass&&
                old.min_block_integrity==r.min_block_integrity&&old.gold_seconds==r.gold_seconds&&old.silver_seconds==r.silver_seconds)
                return "Contract rules saved";
            if(!map_editor_.rules(r,limit))return "Invalid rules (objectives required, check bounds and medal times)";
            map_changed();return "Contract rules saved";
        }
        if(action=="map_export"){auto data=map_editor_.save();return data?"MAP JSON\n"+*data:"Map export failed";}
        if(action=="map_new"){
            maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
            d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::asphalt);
            if(!map_editor_.replace(std::move(d)))return "Map error";
            map_enabled_=true;map_changed();return "New flat map";
        }
        if(action=="blueprint_export"){auto data=editor_.save();return data?"BLUEPRINT JSON\n"+*data:"Blueprint export failed";}
        if(action=="blueprint_import"){return load(payload)?"Blueprint imported":"Invalid blueprint";}
        if(map_editing_&&action=="map_stage_at"){
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid map placement coordinates";
            const auto* a=value.as<json::Value::Array>();Vec3 p{};
            if(!a||a->size()!=2||!maps::number((*a)[0],p.x)||!maps::number((*a)[1],p.z)||
                !maps::location(p))return "Invalid map placement coordinates";
            p.y=map_ground_.sample(p).height;
            if(map_transform_tool())return stage_map_move(p);
            if(map_link_tool())return stage_map_link({0,p});
            return stage_map_point(p);
        }
        if(map_editing_&&action=="placement_cancel"){clear_map_stage();invalidate();return "Placement preview cleared";}
        if(map_editing_&&action=="placement_confirm"){
            if(!map_stage_candidate_)return "No valid map placement";
            map_editor_=std::move(*map_stage_candidate_);map_changed();return "Map updated";
        }
        if(action=="map_tool"&&map_editing_){
            if(payload!="select"&&payload!="crate"&&payload!="container"&&payload!="plank"&&payload!="barrel"&&payload!="boulder"&&payload!="fixed_boulder"&&payload!="platform"&&payload!="lift"&&payload!="shuttle"&&payload!="bridge"&&payload!="goal"&&payload!="tank_rival"&&payload!="tank_patrol"&&payload!="tank_cover"&&payload!="spawn"&&payload!="raise"&&payload!="lower"&&payload!="level"&&payload!="target"&&payload!="link_create"&&payload!="link_spring"&&payload!="link_damper"&&payload!="link_pick"&&payload!="move_object"&&payload!="rotate_object"&&payload!="scale_object"&&payload!="copy_object"&&payload!="plant_tree"&&payload!="plant_solid_tree"&&payload!="plant_bush"&&payload!="plant_grass"&&payload!="plant_erase"&&payload!="rock_outcrop"&&payload!="rock_ridge")return "Unknown map tool";
            map_tool_=std::string(payload);map_selected_.reset();clear_map_stage();invalidate();return "Map tool: "+map_tool_;
        }
        if(map_editing_&&(action=="undo"||action=="redo"||action=="erase")){
            if(map_stage_point_)return "Confirm or cancel map placement first";
            const bool ok=action=="undo"?map_editor_.undo():action=="redo"?map_editor_.redo():map_selected_&&map_editor_.erase(*map_selected_);
            if(ok)map_changed();
            return ok?"OK":"No map edit";
        }
    return std::nullopt;
}
}
