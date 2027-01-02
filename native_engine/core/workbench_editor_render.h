#pragma once
// Inline definitions included after Workbench is declared.
namespace cv::editor {
inline void Workbench::append_engineering_overlay(){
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

inline void Workbench::rebuild(){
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
            const auto& preview=map_stage_candidate_?map_stage_candidate_->design():map_editor_.design();
            if(preview.tanks||map_tool_=="tank_cover"||map_tool_=="tank_rival"||map_tool_=="tank_patrol"){
                const auto lift=[&](Vec3 p){p.y=map_ground_.sample(p).height+0.25;return p;};
                const auto flag=[&](Vec3 p,Vec3 tint){
                    const auto top=lift(p)+Vec3{0,2.4,0};
                    render::append_link(cache_,lift(p),top,0.07,tint);
                    render::append_link(cache_,top,top+Vec3{1.15,0,0},0.22,tint);
                };
                flag(preview.spawn,{0.1,1.8,1.3});
                if(preview.tanks){
                    for(auto p:preview.tanks->rivals)flag(p,{2.4,0.22,0.1});
                    unsigned order=0;
                    for(auto p:preview.tanks->cover)
                        render::append_cover_marker(cache_,map_ground_,p,maps::TankScenario::cover_radius,++order);
                    const auto& route=preview.tanks->patrol;
                    const Vec3 gold{2.1,1.4,0.1};
                    for(std::size_t i=0;i<route.size();++i){
                        const auto a=lift(route[i]),b=lift(route[(i+1)%route.size()]);
                        render::append_link(cache_,a,a+Vec3{0,i==0?1.6:0.9,0},0.12,gold);
                        if(norm(b-a)>0.01)render::append_link(cache_,a,b,0.055,gold);
                    }
                }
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

inline std::string Workbench::tap(double x,double y,double aspect){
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
} // namespace cv::editor
