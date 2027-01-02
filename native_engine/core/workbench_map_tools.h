#pragma once
// Inline definitions included after Workbench is declared.
namespace cv::editor {
inline std::string Workbench::apply_map_brush(Vec3 p){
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

inline void Workbench::focus_map(Vec3 point,double distance,double pitch){
        map_camera_.target=point;map_camera_.distance=std::clamp(distance,2.0,80.0);
        map_camera_.pitch=pitch;map_camera_.yaw=0;
    }

inline void Workbench::clear_map_stage(){map_stage_point_.reset();map_stage_candidate_.reset();map_stage_preview_.clear();bridge_start_.reset();bridge_waiting_second_=false;
        link_start_.reset();map_link_selected_.reset();link_waiting_second_=false;
        move_start_.reset();move_waiting_destination_=false;}

inline bool Workbench::map_link_tool()const{return map_tool_=="link_create"||map_tool_=="link_spring"||map_tool_=="link_damper";}

inline std::string Workbench::stage_map_link(maps::LinkEndpoint endpoint){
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

inline bool Workbench::map_transform_tool()const{return map_tool_=="move_object"||map_tool_=="rotate_object"||map_tool_=="scale_object"||map_tool_=="copy_object";}

inline const char* Workbench::map_transform_source_hint()const{
        if(map_tool_=="rotate_object")return "Tap a map object to rotate";
        if(map_tool_=="scale_object")return "Tap a map object to scale";
        if(map_tool_=="copy_object")return "Tap a map object to copy";
        return "Tap a map object to move";
    }

inline const char* Workbench::map_transform_locked_hint()const{
        if(map_tool_=="rotate_object")return "Linked object cannot be rotated";
        if(map_tool_=="scale_object")return "Linked object cannot be scaled";
        return "Linked object cannot be moved";
    }

inline const char* Workbench::map_transform_destination_hint()const{
        if(map_tool_=="rotate_object")return "Choose map rotation direction";
        if(map_tool_=="scale_object")return "Choose map scale radius";
        if(map_tool_=="copy_object")return "Choose copy destination (no external links)";
        return "Choose map move destination";
    }

inline std::string Workbench::start_map_move(std::optional<maps::Selection> hit){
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

inline std::string Workbench::stage_map_move(Vec3 p){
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

inline bool Workbench::map_place_tool()const{
        return map_tool_=="crate"||map_tool_=="container"||map_tool_=="plank"||map_tool_=="barrel"||map_tool_=="boulder"||map_tool_=="fixed_boulder"||
            map_tool_=="platform"||map_tool_=="lift"||map_tool_=="shuttle"||map_tool_=="target"||
            map_tool_=="goal"||map_tool_=="spawn"||map_tool_=="bridge"||
            map_tool_=="tank_rival"||map_tool_=="tank_patrol"||map_tool_=="tank_cover";
    }

inline std::string Workbench::stage_map_point(Vec3 p){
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
        else if(map_tool_=="tank_rival"||map_tool_=="tank_patrol"||map_tool_=="tank_cover"){
            auto d=candidate.design();
            if(!d.tanks)d.tanks.emplace();
            const bool rival=map_tool_=="tank_rival";
            const bool cover=map_tool_=="tank_cover";
            auto& points=rival?d.tanks->rivals:cover?d.tanks->cover:d.tanks->patrol;
            if(points.size()>=(rival?3u:cover?maps::TankScenario::cover_limit:8u))return "Scenario point limit reached";
            if(cover){
                const auto previous=points.empty()?d.spawn:points.back();
                if(std::hypot(previous.x-p.x,previous.z-p.z)<2*maps::TankScenario::cover_radius)
                    return "Keep consecutive cover positions at least 6 m apart";
            }
            if(rival){
                const auto too_close=[&](Vec3 start){return std::hypot(start.x-p.x,start.z-p.z)<6;};
                if(too_close(d.spawn)||std::any_of(points.begin(),points.end(),too_close))return "Keep tank starts at least 6 m apart";
            }
            points.push_back({p.x,0,p.z});
            ok=candidate.replace(std::move(d));
        }
        else if(map_tool_=="bridge")ok=candidate.bridge(*bridge_start_,p);
        if(ok)map_stage_candidate_=std::move(candidate);
        return ok?"Map placement ready; confirm to apply":"Map edit rejected (geometry or budget)";
    }

inline void Workbench::map_changed(){
        map_identity_cache_.reset();
        auto g=maps::ground(map_editor_.design());if(g)map_ground_=std::move(*g);
        map_selected_.reset();clear_map_stage();invalidate();++terrain_revision_;
    }
} // namespace cv::editor
