#pragma once
// Included by workbench.h after the class declaration. Keep dispatch order in command().
namespace cv::editor {
inline std::optional<std::string> Workbench::command_construction(std::string_view action,std::string_view payload){
        if(action=="editor_inspect")return selection_inspector();
        if(action=="engineering_overlay"){
            if(!payload.empty())return "Invalid engineering overlay command";
            if(placement_pending_)return "Confirm or cancel placement first";
            engineering_overlay_=!engineering_overlay_;dirty_=true;
            if(!engineering_overlay_){engineering_overlay_design_.reset();engineering_overlay_stats_.reset();}
            return engineering_overlay_?"Engineering overlay ON":"Engineering overlay OFF";
        }
        if(action=="preset"){
            auto d=engineering::preset(payload);if(!d)return "Unknown or invalid preset";
            const auto f=editor_.set_design(std::move(*d));if(f==Fault::none)clear_selection();
            return fault_text(f);
        }
        if(action=="design_check")return design_admission(editor_.design());
        if(action=="design_stats")return "DESIGN STATS\n"+design_report(editor_.design());
        if(action=="design_compare"){
            if(shared_||map_editing_||placement_pending_)return "Open the private vehicle editor without pending previews";
            Design reference;
            if(payload.size()>256*1024||!frame::decode_json(payload,reference))return "Invalid blueprint";
            return compare_designs(reference,editor_.design());
        }
        if(action=="preset_inspect"){
            const auto candidate=engineering::preset(payload);
            if(!candidate)return "Unknown or invalid preset";
            return "TEMPLATE STATS\n"+std::string(payload)+"\n"+design_report(*candidate);
        }
        if(action=="logic_graph"){
            // Read-only editor snapshot: manual input slots and position
            // sensor bindings are not ordinary signal consumers.
            std::string out="LOGIC GRAPH1";
            for(const auto& part:editor_.design().blocks.parts){
                const auto cfg=editor_.logic_config(part.id);if(!cfg)continue;
                const auto* spec=domain::find_spec(part.kind);if(!spec)continue;
                const auto op=spec->logic;
                unsigned roles=op.empty()?0u:4u;
                if(op=="input")roles|=8;
                else if(op=="position")roles|=16;
                else if(op=="not"||op=="compare"||op=="timer"||op=="edge")roles|=1;
                else if(op=="and"||op=="or"||op=="xor"||op=="nand"||op=="nor"||op=="add"||op=="subtract"||
                        op=="multiply"||op=="min"||op=="max"||op=="latch")roles|=3;
                if(!spec->actuator.empty()||part.kind=="lamp"||part.kind=="switch"||part.kind=="gripper")roles|=1;
                if(part.kind=="cab"||part.kind=="winch")roles|=3;
                std::ostringstream threshold;threshold.imbue(std::locale::classic());threshold<<std::setprecision(17)<<std::get<double>(cfg->at("threshold"));
                out+="\n"+std::to_string(part.id)+"\t"+std::string(spec->name)+"\t"+std::to_string(roles)+"\t"+
                    std::to_string(part.settings.contains("logic"))+"\t"+std::to_string(static_cast<unsigned>(std::get<double>(cfg->at("a"))))+"\t"+
                    std::to_string(static_cast<unsigned>(std::get<double>(cfg->at("b"))))+"\t"+
                    std::to_string(static_cast<unsigned>(std::get<double>(cfg->at("out"))))+"\t"+threshold.str();
            }
            return out;
        }
        if(action=="logic_graph_edit"){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id)||
                !editor_.logic_config(static_cast<Id>(id)))return "Selection changed";
            const auto selected=command("element_select","[0,"+std::to_string(id)+"]");
            if(selected!="Selected #"+std::to_string(id))return "Selection changed";
            return command("logic_get");
        }
        if(action=="logic_get"||action=="logic_set"||action=="logic_set_checked"){
            if(!selected_||selected_->kind!=ObjectKind::part)return "Select a logic-capable part";
            const auto id=selected_->id;
            if(action=="logic_get"){
                const auto config=editor_.logic_config(id);
                if(!config)return "This part has no logic settings";
                std::string out="LOGIC CONFIG\n"+std::to_string(id);
                for(const auto* key:{"a","b","out","threshold"}){
                    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<std::get<double>(config->at(key));out+="\t"+s.str();
                }
                return out;
            }
            json::Value val;
            if(!json::Parser(payload).parse(val))return "Invalid logic settings";
            const auto* row=val.as<json::Value::Array>();
            int part=0,a=0,b=0,out=0;
            const bool checked=action=="logic_set_checked";const std::size_t offset=checked?5:1;
            if(!row||row->size()!=(checked?9u:5u)||!domain::integer(&(*row)[0],1,100000000,part)||static_cast<Id>(part)!=id||!group_.empty()||
               !domain::integer(&(*row)[offset],0,16,a)||!domain::integer(&(*row)[offset+1],0,16,b)||!domain::integer(&(*row)[offset+2],0,16,out))return "Invalid channels or selection changed";
            const auto* threshold=(*row)[offset+3].as<double>();if(!threshold||!std::isfinite(*threshold)||*threshold<0||*threshold>1)return "Invalid threshold";
            const auto config=editor_.logic_config(id);if(!config)return "This part has no logic settings";
            if(checked){
                std::size_t i=1;
                for(const auto* key:{"a","b","out","threshold"}){
                    const auto* n=(*row)[i++].as<double>();
                    if(!n||*n!=std::get<double>(config->at(key)))return "Selection changed";
                }
            }
            if(std::get<double>(config->at("a"))==a&&std::get<double>(config->at("b"))==b&&std::get<double>(config->at("out"))==out&&std::get<double>(config->at("threshold"))==*threshold)return "OK";
            return apply(editor_.set_logic(id,static_cast<unsigned>(a),static_cast<unsigned>(b),static_cast<unsigned>(out),*threshold));
        }
        if(action=="mirror"){mirror_=!mirror_;invalidate();return mirror_?"Mirror X ON":"Mirror X OFF";}
        if(action=="group"){multi_=!multi_;tool_=Tool::select;clear_selection();return multi_?"Group ON: tap parts and nodes":"Group OFF";}
        if(action=="element_list"){
            std::string out="ELEMENT LIST";
            for(const auto& p:editor_.design().blocks.parts)
                out+="\n0\t"+std::to_string(p.id)+"\t"+std::string(domain::find_spec(p.kind)->name)+"\t"+std::to_string(p.anchor.x)+"\t"+std::to_string(p.anchor.y)+"\t"+std::to_string(p.anchor.z);
            for(const auto& n:editor_.design().nodes)
                out+="\n1\t"+std::to_string(n.id)+"\t"+(n.port?"Face port":"Free node")+"\t"+std::to_string(n.quarter.x)+"\t"+std::to_string(n.quarter.y)+"\t"+std::to_string(n.quarter.z);
            for(const auto& b:editor_.design().beams)
                out+="\n2\t"+std::to_string(b.id)+"\tBeam\t"+std::to_string(b.a)+"\t"+std::to_string(b.b)+"\t0";
            for(const auto& f:editor_.design().flex)
                out+="\n3\t"+std::to_string(f.id)+"\t"+(f.kind==frame::FlexKind::spring?"Spring":f.kind==frame::FlexKind::rope?"Rope":"Damper")+"\t"+std::to_string(f.a)+"\t"+std::to_string(f.b)+"\t0";
            return out=="ELEMENT LIST"?"No elements to select":out;
        }
        if(action=="element_select"||action=="element_locate"){
            json::Value value;int kind=0,id=0;
            if(!json::Parser(payload).parse(value))return "Missing element";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=2||!domain::integer(&(*row)[0],0,3,kind)||!domain::integer(&(*row)[1],1,100000000,id))return "Missing element";
            const auto key=static_cast<Id>(id);
            if(kind==0&&!std::any_of(editor_.design().blocks.parts.begin(),editor_.design().blocks.parts.end(),[&](const auto& p){return p.id==key;}))return "Missing element";
            if(kind==1&&!std::any_of(editor_.design().nodes.begin(),editor_.design().nodes.end(),[&](const auto& n){return n.id==key;}))return "Missing element";
            if(kind==2&&!std::any_of(editor_.design().beams.begin(),editor_.design().beams.end(),[&](const auto& b){return b.id==key;}))return "Missing element";
            if(kind==3&&!std::any_of(editor_.design().flex.begin(),editor_.design().flex.end(),[&](const auto& f){return f.id==key;}))return "Missing element";
            const ObjectKind kinds[]={ObjectKind::part,ObjectKind::node,ObjectKind::beam,ObjectKind::flex};
            if(action=="element_locate"){
                // Only camera and selection change. The design and history do not.
                const auto& d=editor_.design();
                std::optional<Vec3> center;
                const auto node_position=[&](Id node)->std::optional<Vec3>{
                    const auto it=std::find_if(d.nodes.begin(),d.nodes.end(),[&](const auto& n){return n.id==node;});
                    return it==d.nodes.end()?std::nullopt:std::optional<Vec3>(frame::position(it->quarter));
                };
                const auto midpoint=[&](Id a,Id b)->std::optional<Vec3>{
                    const auto pa=node_position(a),pb=node_position(b);
                    if(!pa||!pb)return std::nullopt;
                    return (*pa+*pb)*0.5;
                };
                if(kind==0){
                    const auto scene=preview(d);
                    for(const auto& instance:scene.instances)
                        if(object_kind(instance.key.kind)==ObjectKind::part&&instance.key.id==key){center=instance.shape.center;break;}
                    if(!center)for(const auto& p:d.blocks.parts)if(p.id==key){
                        center=Vec3{double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)};break;
                    }
                }else if(kind==1)center=node_position(key);
                else if(kind==2){for(const auto& b:d.beams)if(b.id==key){center=midpoint(b.a,b.b);break;}}
                else{for(const auto& f:d.flex)if(f.id==key){center=midpoint(f.a,f.b);break;}}
                if(!center)return "Missing element";
                edit_camera_.target=*center+lift_;
                edit_camera_.distance=std::clamp(edit_camera_.distance,3.0,12.0);
            }
            clear_selection();multi_=false;tool_=Tool::select;selected_=Selection{kinds[kind],key};invalidate();return "Selected #"+std::to_string(key);
        }
        if(action=="element_position"||action=="element_move"){
            if(!selected_||!group_.empty())return "Select one part or free node";
            const auto id=selected_->id;
            int kind=-1,orientation=0;Cell at{};
            if(selected_->kind==ObjectKind::part){
                for(const auto& p:editor_.design().blocks.parts)if(p.id==id){kind=0;at=p.anchor;orientation=static_cast<int>(p.yaw);break;}
            }else if(selected_->kind==ObjectKind::node){
                for(const auto& n:editor_.design().nodes)if(n.id==id){
                    if(n.port)return "Move the part owning this port";
                    kind=1;at=n.quarter;break;
                }
            }
            if(kind<0)return "Select one part or free node";
            if(action=="element_position")return "ELEMENT POSITION\n"+std::to_string(kind)+"\t"+std::to_string(id)+"\t"+std::to_string(at.x)+"\t"+std::to_string(at.y)+"\t"+std::to_string(at.z)+"\t"+std::to_string(orientation);
            json::Value value;
            if(!json::Parser(payload).parse(value))return "Invalid element position";
            const auto* row=value.as<json::Value::Array>();int k=0,rawId=0,ox=0,oy=0,oz=0,oldYaw=0,x=0,y=0,z=0,yaw=0;
            if(!row||row->size()!=10||!domain::integer(&(*row)[0],0,1,k)||!domain::integer(&(*row)[1],1,100000000,rawId)||
               !domain::integer(&(*row)[2],-66,66,ox)||!domain::integer(&(*row)[3],-2,66,oy)||!domain::integer(&(*row)[4],-66,66,oz)||!domain::integer(&(*row)[5],0,23,oldYaw)||
               !domain::integer(&(*row)[6],-66,66,x)||!domain::integer(&(*row)[7],-2,66,y)||!domain::integer(&(*row)[8],-66,66,z)||!domain::integer(&(*row)[9],0,23,yaw))return "Invalid element position";
            if(k!=kind||static_cast<Id>(rawId)!=id||at!=Cell{ox,oy,oz}||oldYaw!=orientation)return "Selection changed; reopen position";
            if(kind==1&&yaw!=0)return "Invalid element position";
            return apply(kind==0?editor_.move_part(id,{x,y,z},static_cast<unsigned>(yaw)):editor_.move_node(id,{x,y,z}));
        }
        if(action=="paint_ui"||action=="paint_checked"){
            if(placement_pending_)return "Confirm or cancel placement first";
            auto selection=group_;if(selection.empty()&&selected_)selection.insert(*selected_);
            std::set<Id> ids;for(const auto& item:selection)if(item.kind==ObjectKind::part)ids.insert(item.id);
            if(ids.empty())return "Select parts to paint";
            std::string token;int common=-2;std::size_t matched=0;
            for(const auto& part:editor_.design().blocks.parts)if(ids.contains(part.id)){
                ++matched;const auto color=domain::paint_index(part.settings);
                if(!token.empty())token+=",";
                token+=std::to_string(part.id)+":"+std::to_string(color);
                if(common==-2)common=static_cast<int>(color);else if(common!=static_cast<int>(color))common=-1;
            }
            if(matched!=ids.size())return "Selection changed";
            if(action=="paint_ui")return "PAINT UI1\t"+std::to_string(common)+"\t"+token;
            if(payload.size()>262144)return "Invalid paint selection";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid paint selection";
            const auto* row=value.as<json::Value::Array>();int color=0;
            if(!row||row->size()!=2||!domain::integer(&(*row)[0],0,8,color))return "Invalid paint selection";
            const auto* old=(*row)[1].as<std::string>();
            if(!old||*old!=token)return "Selection changed";
            return apply(editor_.paint_parts(ids,static_cast<unsigned>(color)));
        }
        if(action=="group_scope_ui"||action=="group_expand"){
            if(placement_pending_)return "Confirm or cancel placement first";
            auto current=group_;if(current.empty()&&selected_)current.insert(*selected_);
            const auto scope=editor_.group_scope(current);if(!scope)return "Select an element first";
            if(action=="group_expand"){
                auto expanded=editor_.connected_group(current);if(!expanded)return "Selection changed";
                clear_selection();multi_=true;tool_=Tool::select;group_=std::move(*expanded);invalidate();
                return "Selected group: "+std::to_string(group_.size());
            }
            return "GROUP SCOPE1\t"+std::to_string(current.size())+"\t"+std::to_string(scope->parts.size())+"\t"+
                std::to_string(scope->nodes.size())+"\t"+std::to_string(scope->beams.size())+"\t"+std::to_string(scope->flex.size())+"\t"+
                std::to_string(scope->boundary_beams.size())+"\t"+std::to_string(scope->boundary_flex.size())+"\t"+std::to_string(scope->cab);
        }
        if(action=="group_list"){
            if(placement_pending_)return "Confirm or cancel placement first";
            const auto list=command("element_list");
            if(!list.starts_with("ELEMENT LIST\n"))return list;
            auto current=group_;if(current.empty()&&selected_)current.insert(*selected_);
            std::string out="ELEMENT GROUP1\n";bool first=true;
            for(const auto& item:current){
                unsigned kind=item.kind==ObjectKind::part?0u:item.kind==ObjectKind::node?1u:item.kind==ObjectKind::beam?2u:3u;
                if(!first)out+=",";
                out+=std::to_string(kind)+":"+std::to_string(item.id);first=false;
            }
            return out+"\n"+list.substr(13);
        }
        if(action=="group_set"){
            if(placement_pending_)return "Confirm or cancel placement first";
            if(payload.size()>262144)return "Invalid group selection";
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid group selection";
            const auto* rows=value.as<json::Value::Array>();
            if(!rows||rows->size()>10000)return "Invalid group selection";
            const auto& d=editor_.design();
            const ObjectKind kinds[]={ObjectKind::part,ObjectKind::node,ObjectKind::beam,ObjectKind::flex};
            std::set<Selection> available,next;
            for(const auto& p:d.blocks.parts)available.insert({ObjectKind::part,p.id});
            for(const auto& n:d.nodes)available.insert({ObjectKind::node,n.id});
            for(const auto& b:d.beams)available.insert({ObjectKind::beam,b.id});
            for(const auto& f:d.flex)available.insert({ObjectKind::flex,f.id});
            for(const auto& row:*rows){
                const auto* pair=row.as<json::Value::Array>();int kind=0,id=0;
                if(!pair||pair->size()!=2||!domain::integer(&(*pair)[0],0,3,kind)||!domain::integer(&(*pair)[1],1,100000000,id))return "Invalid group selection";
                const Selection s{kinds[kind],static_cast<Id>(id)};
                if(!available.contains(s))return "Selection changed; refresh elements";
                if(!next.insert(s).second)return "Invalid group selection";
            }
            // Validate every member first; a bad row cannot partially change selection.
            clear_selection();multi_=true;tool_=Tool::select;group_=std::move(next);invalidate();
            return "Selected group: "+std::to_string(group_.size());
        }
        if(action=="group_select_all"){
            clear_selection();multi_=true;tool_=Tool::select;
            for(const auto& p:editor_.design().blocks.parts)group_.insert({ObjectKind::part,p.id});
            for(const auto& n:editor_.design().nodes)group_.insert({ObjectKind::node,n.id});
            invalidate();return "Selected group: "+std::to_string(group_.size());
        }
        if(action=="group_clear"){clear_selection();return "No selection";}
        if(action=="group_rotate"||action=="group_rotate_preview"){
            const bool preview_only=action=="group_rotate_preview";
            if(preview_only)invalidate();
            // Explicit axis, quarter turns, integer-cell pivot. No floating
            // point rounding or implicit translation of existing attachments.
            json::Value value;int axis=0,turns=0,x=0,y=0,z=0;
            if(!json::Parser(payload).parse(value))return "Invalid group rotation";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=5||!domain::integer(&(*row)[0],0,2,axis)||!domain::integer(&(*row)[1],1,3,turns)||!domain::integer(&(*row)[2],-16,16,x)||!domain::integer(&(*row)[3],0,16,y)||!domain::integer(&(*row)[4],-16,16,z))return "Invalid group rotation";
            const auto step=[&](Cell p){return axis==0?Cell{p.x,-p.z,p.y}:axis==1?Cell{p.z,p.y,-p.x}:Cell{-p.y,p.x,p.z};};
            domain::Rotation r=domain::bases[0];for(int i=0;i<turns;++i)r={step(r.x),step(r.y),step(r.z)};
            const auto it=std::find(domain::bases.begin(),domain::bases.end(),r);
            if(it==domain::bases.end())return "Invalid group rotation";
            auto set=group_;if(set.empty()&&selected_)set.insert(*selected_);
            const auto rotation=static_cast<unsigned>(it-domain::bases.begin());
            if(preview_only)return stage_group(set,{},false,rotation,{x,y,z});
            const auto result=editor_.transform_group(set,{},false,rotation,{x,y,z});
            if(result==Fault::none)invalidate();
            return fault_text(result);
        }
        if(action=="group_move"||action=="group_copy"||action=="group_move_preview"||action=="group_copy_preview"){
            const bool preview_only=action.ends_with("_preview");
            if(preview_only)invalidate();
            json::Value value;if(!json::Parser(payload).parse(value))return "Invalid offset";
            const auto* row=value.as<json::Value::Array>();int x=0,y=0,z=0;
            if(!row||row->size()!=3||!domain::integer(&(*row)[0],-32,32,x)||!domain::integer(&(*row)[1],-16,16,y)||!domain::integer(&(*row)[2],-32,32,z))return "Invalid offset";
            auto set=group_;if(set.empty()&&selected_)set.insert(*selected_);
            const bool copy=action=="group_copy"||action=="group_copy_preview";
            if(preview_only)return stage_group(set,{x,y,z},copy);
            const auto result=editor_.transform_group(set,{x,y,z},copy);
            if(result==Fault::none)clear_selection();
            return fault_text(result);
        }
        if(action=="tune_get"||action=="tune_set"||action=="tune_set_checked"){
            if(!selected_||selected_->kind!=ObjectKind::part)return "Select wheel, cab or actuator";
            const auto id=selected_->id;
            std::string kind;std::optional<domain::Config> config;
            for(const char* k:{"wheel_config","transmission","actuator_config","weapon_config","suspension_joint"})if(auto c=editor_.tuning(id,k)){kind=k;config=std::move(c);break;}
            if(!config)return "No tuning for selected part";
            if(action=="tune_get"){
                std::string out="TUNING\n"+std::to_string(id)+"\t"+kind;
                if(kind=="wheel_config")if(auto partner=editor_.axle_partner(id))out+="\t"+std::to_string(*partner);
                for(const auto& [key,value]:*config){
                    out+="\n"+key+"\t";
                    if(const auto* n=std::get_if<double>(&value))out+=std::to_string(*n);
                    else if(const auto* b=std::get_if<bool>(&value))out+=*b?"true":"false";
                    else out+=std::get<std::string>(value);
                }
                return out;
            }
            json::Value val;if(!json::Parser(payload).parse(val))return "Invalid tuning";
            const auto* row=val.as<json::Value::Array>();int target=0;
            const bool checked=action=="tune_set_checked";
            const bool pair=checked&&row&&row->size()==5;
            if(!row||row->size()!=(pair?5u:checked?4u:2u)||!domain::integer(&(*row)[0],1,100000000,target)||static_cast<Id>(target)!=id||!group_.empty())return "Selection changed";
            int partner=0;
            if(pair&&(kind!="wheel_config"||!domain::integer(&(*row)[4],1,100000000,partner)||editor_.axle_partner(id)!=static_cast<Id>(partner)))return "Selection changed";
            if(checked){
                const auto* type=(*row)[1].as<std::string>();const auto* old=(*row)[2].as<json::Value::Object>();
                if(!type||*type!=kind||!old||old->size()!=config->size())return "Selection changed";
                for(const auto& [key,prior]:*config){
                    auto it=old->find(key);if(it==old->end())return "Selection changed";
                    if(const auto* n=std::get_if<double>(&prior)){auto v=it->second.as<double>();if(!v||*v!=*n)return "Selection changed";}
                    else if(const auto* b=std::get_if<bool>(&prior)){auto v=it->second.as<bool>();if(!v||*v!=*b)return "Selection changed";}
                    else {auto v=it->second.as<std::string>();if(!v||*v!=std::get<std::string>(prior))return "Selection changed";}
                }
            }
            const auto* obj=(*row)[checked?3:1].as<json::Value::Object>();if(!obj||obj->size()!=config->size())return "Invalid fields";
            domain::Config cfg;
            for(const auto& [key,prior]:*config){
                auto it=obj->find(key);if(it==obj->end())return "Missing tuning field";
                if(std::holds_alternative<double>(prior)){const auto* n=it->second.as<double>();if(!n)return "Expected number";cfg[key]=*n;}
                else if(std::holds_alternative<bool>(prior)){const auto* b=it->second.as<bool>();if(!b)return "Expected boolean";cfg[key]=*b;}
                else{const auto* s=it->second.as<std::string>();if(!s)return "Expected text";cfg[key]=*s;}
            }
            if(pair)return apply(editor_.set_axle_tuning(id,static_cast<Id>(partner),std::move(cfg)));
            if(cfg==*config)return "OK";
            return apply(editor_.set_tuning(id,kind,std::move(cfg)));
        }
        if(action=="select"){multi_=false;tool_=Tool::select;clear_selection();return "Select an element";}
        if(action=="part"){
            if(!domain::find_spec(payload))return "Unknown part";
            part_=std::string(payload);tool_=Tool::part;clear_selection();return "Place "+part_;
        }
        if(action=="node"){tool_=Tool::node;clear_selection();return "Tap a face or empty grid to add a node";}
        if(action=="flex_profile_checked"){
            // Compare exact original parameters as well as identity/endpoints.
            json::Value value;int id=0,kind=0,a=0,b=0;
            if(!json::Parser(payload).parse(value))return "Invalid link parameters";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=14||!domain::integer(&(*row)[0],1,100000000,id)||
                !domain::integer(&(*row)[1],0,2,kind)||!domain::integer(&(*row)[2],1,100000000,a)||
                !domain::integer(&(*row)[3],1,100000000,b))return "Invalid link parameters";
            if(!group_.empty()||!selected_||selected_->kind!=ObjectKind::flex||selected_->id!=static_cast<Id>(id))return "Selection changed";
            const auto& links=editor_.design().flex;
            const auto it=std::find_if(links.begin(),links.end(),[&](const auto& f){return f.id==static_cast<Id>(id);});
            if(it==links.end()||static_cast<int>(it->kind)!=kind||it->a!=static_cast<Id>(a)||it->b!=static_cast<Id>(b))return "Selection changed";
            auto next=*it;
            const std::array<double,5> old{it->rest,it->stiffness,it->damping,it->max_force,it->break_force};
            std::array<double*,5> fields{&next.rest,&next.stiffness,&next.damping,&next.max_force,&next.break_force};
            for(std::size_t i=0;i<5;++i){
                const auto* before=(*row)[4+i].as<double>();const auto* after=(*row)[9+i].as<double>();
                if(!before||!after)return "Invalid link parameters";
                if(*before!=old[i])return "Selection changed";
                *fields[i]=*after;
            }
            if(!frame::valid_flex(next))return "Invalid link limits or parameters";
            if(next==*it)return "OK";
            return apply(editor_.set_flex(next.id,next));
        }
        if(action=="beam_profile_checked"){
            json::Value value;int id=0,m=0,s=0;
            if(!json::Parser(payload).parse(value))return "Invalid beam profile";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=3||!domain::integer(&(*row)[0],1,100000000,id)||
                !domain::integer(&(*row)[1],0,2,m)||!domain::integer(&(*row)[2],0,2,s))return "Invalid beam profile";
            if(!group_.empty()||!selected_||selected_->kind!=ObjectKind::beam||selected_->id!=static_cast<Id>(id))return "Selection changed";
            return apply(editor_.set_beam(selected_->id,static_cast<frame::Material>(m),static_cast<frame::Section>(s)));
        }
        if(action=="beam"||action=="beam_profile"){
            if(!payload.empty()){
                json::Value value;if(!json::Parser(payload).parse(value))return "Invalid beam profile";
                const auto* row=value.as<json::Value::Array>();int m=0,s=0;
                if(!row||row->size()!=2||!domain::integer(&(*row)[0],0,2,m)||!domain::integer(&(*row)[1],0,2,s))return "Invalid beam profile";
                beam_material_=static_cast<frame::Material>(m);beam_section_=static_cast<frame::Section>(s);
            }
            if(action=="beam_profile"){
                if(!selected_||selected_->kind!=ObjectKind::beam)return "Select a beam first";
                return apply(editor_.set_beam(selected_->id,beam_material_,beam_section_));
            }
            tool_=Tool::beam;clear_selection();return "Tap two nodes";
        }
        if(action=="grid"){grid_=!grid_;invalidate();return grid_?"Grid ON":"Grid OFF";}
        if(action=="spring"||action=="rope"||action=="damper"){
            frame::Flex f;
            if(action=="rope"){f.kind=frame::FlexKind::rope;f.stiffness=f.damping=0;}
            if(action=="damper"){f.kind=frame::FlexKind::damper;f.stiffness=0;}
            if(!payload.empty()){
                json::Value v;if(!json::Parser(payload).parse(v))return "Invalid link parameters";
                const auto* values=v.as<json::Value::Array>();
                if(!values||values->size()!=5)return "Expected length, stiffness, damping, force, break force";
                std::array<double*,5> fields{&f.rest,&f.stiffness,&f.damping,&f.max_force,&f.break_force};
                for(std::size_t i=0;i<fields.size();++i){
                    const auto* n=(*values)[i].as<double>();if(!n)return "Invalid link parameters";
                    *fields[i]=*n;
                }
            }
            if(!frame::valid_flex(f))return "Invalid link limits or parameters";
            pending_flex_=f;tool_=Tool::flex;clear_selection();return "Tap two nodes for "+std::string(action);
        }
        if(action=="placement_preview"){
            precise_placement_=!precise_placement_;invalidate();
            return precise_placement_?"Precision placement ON":"Precision placement OFF";
        }
        if(action=="placement_cancel"){invalidate();return "Placement preview cleared";}
        if(action=="placement_confirm"){
            if(group_candidate_){
                if(!group_base_||*group_base_!=editor_.design()){invalidate();return "Construction changed; reopen group transform";}
                const bool erase=group_preview_erase_;
                editor_=std::move(*group_candidate_);clear_selection();return erase?"Selection deleted":"Group transform applied";
            }
            return confirm_placement();
        }
        if(action=="placement_at"){
            // A new placement request supersedes the old one even when invalid.
            invalidate();
            if(tool_!=Tool::part)return "Choose a part first";
            json::Value value;int x=0,y=0,z=0;
            if(!json::Parser(payload).parse(value))return "Invalid placement coordinates";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=3||!domain::integer(&(*row)[0],-16,16,x)||!domain::integer(&(*row)[1],0,16,y)||!domain::integer(&(*row)[2],-16,16,z))return "Invalid placement coordinates";
            return stage_placement({x,y,z});
        }
        // Structured local UI transaction. Legacy single commands are retained
        // for keyboard bindings and existing engine callers.
        if(action=="placement_ui"){
            const bool pending=tool_==Tool::part&&placement_pending_.has_value();
            const auto at=pending?*placement_pending_:Cell{0,layer_,0};
            return "PLACEMENT_UI1\n"+std::to_string(orientation_)+"\t"+std::to_string(layer_)+"\t"+
                std::to_string(grid_)+"\t"+std::to_string(mirror_)+"\t"+std::to_string(precise_placement_)+"\t"+
                std::to_string(tool_==Tool::part)+"\t"+std::to_string(pending)+"\t"+
                std::to_string(at.x)+"\t"+std::to_string(at.y)+"\t"+std::to_string(at.z);
        }
        if(action=="placement_apply"){
            json::Value value;int orientation=0,layer=0,grid=0,mirror=0,precise=0,stage=0,x=0,y=0,z=0;
            if(!json::Parser(payload).parse(value))return "Invalid placement settings";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=9||!domain::integer(&(*row)[0],0,23,orientation)||!domain::integer(&(*row)[1],0,16,layer)||
               !domain::integer(&(*row)[2],0,1,grid)||!domain::integer(&(*row)[3],0,1,mirror)||!domain::integer(&(*row)[4],0,1,precise)||
               !domain::integer(&(*row)[5],0,1,stage)||!domain::integer(&(*row)[6],-16,16,x)||
               !domain::integer(&(*row)[7],0,16,y)||!domain::integer(&(*row)[8],-16,16,z))return "Invalid placement settings";
            if(stage&&tool_!=Tool::part)return "Choose a part first";
            const bool changed=orientation_!=static_cast<unsigned>(orientation)||layer_!=layer||grid_!=(grid!=0)||
                mirror_!=(mirror!=0)||precise_placement_!=(precise!=0);
            orientation_=static_cast<unsigned>(orientation);layer_=layer;grid_=grid!=0;mirror_=mirror!=0;precise_placement_=precise!=0;
            if(changed||stage)invalidate();
            return stage?stage_placement({x,y,z}):"OK";
        }
        if(action=="placement_get")return "PLACEMENT\n"+std::to_string(orientation_)+"\t"+std::to_string(layer_);
        if(action=="placement_set"){
            json::Value value;int orientation=0,layer=0;
            if(!json::Parser(payload).parse(value))return "Invalid placement settings";
            const auto* row=value.as<json::Value::Array>();
            if(!row||row->size()!=2||!domain::integer(&(*row)[0],0,23,orientation)||!domain::integer(&(*row)[1],0,16,layer))return "Invalid placement settings";
            orientation_=static_cast<unsigned>(orientation);layer_=layer;invalidate();return "OK";
        }
        if(action=="rotate"||action=="rotate_back"){orientation_=(orientation_+(action=="rotate"?1:23))%24;invalidate();return "Placement orientation "+std::to_string(orientation_);}
        if(action=="layer_up"||action=="layer_down"){
            layer_=std::clamp(layer_+(action=="layer_up"?1:-1),0,16);
            invalidate();return "Placement layer "+std::to_string(layer_);
        }
        if(action=="undo"||action=="redo"){
            const bool ok=action=="undo"?editor_.undo():editor_.redo();
            if(ok)clear_selection();
            return ok?"OK":"History empty";
        }
        if(action=="erase_preview")return stage_erase();
        if(action=="erase"){
            if(!group_.empty()){const auto f=editor_.erase_group(group_);if(f==Fault::none)clear_selection();return fault_text(f);}
            if(!selected_)return "Select an element first";
            const auto f=editor_.erase(*selected_);
            if(f==Fault::none)clear_selection();
            return fault_text(f);
        }
        if(action=="clear"){
            const auto f=editor_.set_design(Design{});
            if(f==Fault::none)clear_selection();
            return fault_text(f);
        }
    return std::nullopt;
}
}
