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
namespace cv::editor {
enum class Tool {select,part,node,beam,flex};
struct Ray {Vec3 origin,direction;};
// Same perspective and basis as the renderer, with Android's top-left
// normalized screen coordinates. No GPU readback or inverse matrix needed.
inline std::optional<Ray> screen_ray(const render::OrbitCamera& camera,double x,double y,double aspect){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(aspect)||x<0||x>1||y<0||y>1||aspect<=0||!camera.matrix(aspect))return std::nullopt;
    const auto eye=camera.eye();auto f=camera.target-eye;f=f/norm(f);
    auto right=cross(f,{0,1,0});right=right/norm(right);
    const auto up=cross(right,f);
    const auto scale=std::tan(camera.fov*0.5);
    auto dir=f+right*((2*x-1)*scale*aspect)+up*((1-2*y)*scale);
    return Ray{eye,dir/norm(dir)};
}
inline std::optional<Vec3> plane_hit(const Ray& r,double y){
    if(std::abs(r.direction.y)<1e-8)return std::nullopt;
    const auto t=(y-r.origin.y)/r.direction.y;
    if(t<0||t>200)return std::nullopt;
    return r.origin+r.direction*t;
}
inline Cell snap(Vec3 v,double scale=1){
    return {int(std::lround(v.x*scale)),int(std::lround(v.y*scale)),int(std::lround(v.z*scale))};
}
// Snap the nearest occupied cell of a rotated multi-cell part to the
// clicked face, rather than snapping its anchor into adjacent geometry.
inline Cell face_anchor(const domain::Spec& spec,Cell face,Cell normal,unsigned orientation){
    int nearest=0;
    for(const auto& offset:domain::footprint(spec,{},orientation))
        nearest=std::min(nearest,vehicle::dot(offset,normal));
    const int distance=1-nearest;
    return vehicle::add(face,{normal.x*distance,normal.y*distance,normal.z*distance});
}
inline const char* fault_text(Fault fault){
    switch(fault){
        case Fault::none:return "OK";
        case Fault::blocks:return "Invalid or occupied block";
        case Fault::limit:return "Construction limit reached";
        case Fault::id:return "Invalid identifier";
        case Fault::bounds:return "Outside construction area";
        case Fault::duplicate:return "Duplicate element";
        case Fault::port:return "Invalid attachment";
        case Fault::reference:return "Missing element";
        case Fault::length:return "Invalid beam length";
        case Fault::profile:return "Invalid beam profile";
        case Fault::overlap:return "Overlapping elements";
        case Fault::disconnected:return "Disconnected construction";
        case Fault::articulation:return "Unsupported joint or flexible link within one rigid group";
        case Fault::drive:return "Cab, power and wheels required";
    }
    return "Invalid construction";
}
// Use the same compiler selected by Vehicle::create_hybrid. These are
// construction admission diagnostics, not a guarantee of road performance.
inline const char* design_admission(const Design& d){
    if(!d.flex.empty()){frame::MultiAssembly p;return fault_text(frame::compile_multi(d,p));}
    if(!d.nodes.empty()||!d.beams.empty()){frame::Assembly p;return fault_text(frame::compile(d,p));}
    domain::Plan p;
    switch(domain::plan(d.blocks,p)){
        case domain::Fault::none:return "OK";
        case domain::Fault::cab:return "Exactly one cab required";
        case domain::Fault::wheel_attachment:return "Wheel must connect to exactly one physical group";
        case domain::Fault::root_drive:return "Cab group requires drive power and wheels";
        case domain::Fault::trailer_drive:return "Trailer drive configuration invalid";
        case domain::Fault::trailer_wheels:return "Trailer requires wheels";
        case domain::Fault::mechanism_wheels:return "Mechanism group wheel configuration invalid";
        case domain::Fault::bypass:return "Joint bypassed by rigid connection";
        case domain::Fault::link_limit:return "Too many articulated groups";
        case domain::Fault::link_tree:return "Disconnected construction or joint cycle";
        case domain::Fault::actuator_direction:return "Actuator faces the wrong group";
        default:return "Invalid or occupied block";
    }
}
inline std::string design_report(const Design& design){
            auto s=engineering::inspect(design);if(!s)return "Invalid design";
            const auto vec=[](Vec3 v){return std::to_string(v.x)+", "+std::to_string(v.y)+", "+std::to_string(v.z);};
            std::string report="Admission: "+std::string(design_admission(design))+"\nParts: "+std::to_string(s->parts)+"\nBeams/nodes/flex: "+std::to_string(s->beams)+"/"+std::to_string(s->nodes)+"/"+std::to_string(s->links)+
                "\nMass: "+std::to_string(s->mass)+" kg\nCenter of mass: "+vec(s->center)+"\nBounds (m): "+vec(s->high-s->low)+
                "\nWheels / driven / steer: "+std::to_string(s->wheels)+"/"+std::to_string(s->driven)+"/"+std::to_string(s->steering)+
                "\nNominal drive force: "+std::to_string(s->motor_power)+" N\nStorage: "+std::to_string(s->storage)+"\nGeneration: "+std::to_string(s->generation)+
                "\nNominal track / wheelbase: "+std::to_string(s->track)+" / "+std::to_string(s->wheelbase)+" m\nStatic support margin: "+(s->support_valid?std::to_string(s->support_margin)+" m":"N/A")+"\nBeam cost: "+std::to_string(s->beam_cost)+"\nDriveable: "+(s->playable?"yes":"no")+"\nPhysical groups: "+std::to_string(s->groups)+"\nEquipment: "+std::to_string(s->mechanisms)+
                "\nNominal drive force per mass (N/kg): "+(s->mass>0?std::to_string(s->motor_power/s->mass):"N/A")+
                "\nSupport warning: "+(s->support_valid?(s->support_margin<0?"Center outside support polygon":"Center within support polygon"):"Support polygon unavailable")+
                "\nNote: Static estimates, not measured road performance";
            report+="\nStatic axle estimate: "+std::string(s->axle_estimate?"Level plane, linear springs, all wheels loaded":"Unavailable for this geometry");
            if(s->axle_estimate)for(const auto& row:*s->axle_estimate)
                report+="\nAxle Z (m) / load (kg equivalent): "+std::to_string(row.z)+" / "+std::to_string(row.kg);
            if(s->clearance){
                const auto& c=*s->clearance;
                report+="\nNominal clearance (m): "+std::to_string(c.rest)+
                    "\nConservative compression clearance (m): "+std::to_string(c.compressed)+
                    "\nCommon extension clearance (m): "+std::to_string(c.extended)+
                    "\nNominal approach / departure (deg): "+std::to_string(c.approach)+" / "+std::to_string(c.departure)+
                    "\nNominal symmetric crest (deg): "+std::to_string(c.breakover);
            }else report+="\nNominal clearance (m): N/A";
            report+="\nClearance note: Geometry only; excludes sag and tire deformation";
            report+="\nBlocked wheel strokes: ";
            if(!s->blocked_wheel_strokes)report+="N/A";
            else{
                report+=std::to_string(s->blocked_wheel_strokes->size());
                for(auto id:*s->blocked_wheel_strokes)report+=" #"+std::to_string(id);
            }
            report+="\nBlocked steering strokes: ";
            if(!s->blocked_steering_strokes)report+="N/A";
            else{
                report+=std::to_string(s->blocked_steering_strokes->size());
                for(auto id:*s->blocked_steering_strokes)report+=" #"+std::to_string(id);
            }
            report+="\nUncertified steering strokes: ";
            if(!s->uncertified_steering_strokes)report+="N/A";
            else{
                report+=std::to_string(s->uncertified_steering_strokes->size());
                for(auto id:*s->uncertified_steering_strokes)report+=" #"+std::to_string(id);
            }
            report+="\nStroke note: Clear envelope or nine samples; uncertain is not clear";
            report+="\nSuspension guidance: "+std::string(s->suspension.empty()?"Unavailable for this geometry":"Linear estimate; recompute after tuning");
            for(const auto& w:s->suspension){
                report+="\nWheel / load (kg) / sag (cm): #"+std::to_string(w.id)+" / "+std::to_string(w.kg)+" / "+std::to_string(w.sag*100);
                report+="\nSpring / damping suggestion (%): "+std::to_string(static_cast<int>(w.spring_percent))+" / "+std::to_string(static_cast<int>(w.damping_percent));
                report+="\nEstimated tuned sag / travel (cm): "+std::to_string(w.target_sag*100)+" / "+std::to_string(w.travel*100);
                if(w.limited)report+="\nSuspension warning: Suggested setting reaches allowed limits";
                if(w.bottomed)report+="\nSuspension warning: Linear estimate exceeds compression travel";
                if(w.force_limited)report+="\nSuspension warning: Estimated load reaches force limit";
            }
            if(!s->flex_geometry_rows.empty()){
                report+="\nFlexible link note: Design geometry; not live force";
                if(s->narrow_flex_groups){
                    report+="\nWheel groups with collinear link anchors: "+std::to_string(*s->narrow_flex_groups);
                    if(*s->narrow_flex_groups>0)report+="\nFlexible link warning: Check pitch and roll leverage";
                }
                for(const auto& f:s->flex_geometry_rows){
                    report+="\nLink / length / rest (m): #"+std::to_string(f.id)+" / "+std::to_string(f.length)+" / "+std::to_string(f.rest);
                    if(f.kind==frame::FlexKind::spring)
                        report+="\nNominal spring force (N): "+std::to_string(f.spring_force);
                    if(f.rope_taut)report+="\nFlexible link warning: Rope at or beyond rest length";
                    if(f.force_limited)report+="\nFlexible link warning: Nominal spring force reaches cap";
                    if(f.rupture_risk)report+="\nFlexible link warning: Nominal spring force reaches break threshold";
                }
            }
            if(s->playable){
                report+="\nHeat-generating modules: "+std::to_string(s->heat_modules)+
                    "\nPowered radiators: "+std::to_string(s->radiators)+
                    "\nNominal radiator energy draw: "+std::to_string(s->radiator_draw)+
                    "\nHeat modules without same-body radiator: "+std::to_string(s->heat_without_radiator)+
                    "\nCooling note: Presence does not guarantee power or cooling capacity";
            }else report+="\nCooling note: Requires an admitted vehicle";
            return report;
        }

// Compare canonical snapshots, never load the reference into the editor.
inline std::string compare_designs(const Design& saved,const Design& current){
    const auto a=engineering::inspect(saved),b=engineering::inspect(current);
    if(!a||!b)return "Invalid blueprint";
    std::string report="DESIGN COMPARE1\nSaved to current (delta = current minus saved)";
    const auto number=[](double v){std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(2)<<v;return s.str();};
    const auto row=[&](const char* label,double old,double now){
        const auto delta=now-old;
        report+="\n"+std::string(label)+": "+number(old)+" -> "+number(now)+" ("+(delta>0?"+":"")+number(delta)+")";
    };
    report+="\nAdmission: "+std::string(design_admission(saved))+" -> "+std::string(design_admission(current));
    // Counts are bounded by blueprint limits and exactly representable as
    // doubles. Explicit conversions keep MSVC /W4 /WX builds warning-free.
    row("Parts",static_cast<double>(a->parts),static_cast<double>(b->parts));row("Mass (kg)",a->mass,b->mass);
    row("Nominal drive force (N)",a->motor_power,b->motor_power);
    if(a->mass>0&&b->mass>0)row("Nominal drive force per mass (N/kg)",a->motor_power/a->mass,b->motor_power/b->mass);
    else report+="\nNominal drive force per mass (N/kg): N/A";
    row("Wheels",static_cast<double>(a->wheels),static_cast<double>(b->wheels));row("Driven wheels",static_cast<double>(a->driven),static_cast<double>(b->driven));
    row("Storage",a->storage,b->storage);row("Generation",a->generation,b->generation);
    row("Beam cost",a->beam_cost,b->beam_cost);
    if(a->support_valid&&b->support_valid)row("Static support margin (m)",a->support_margin,b->support_margin);
    else report+="\nStatic support margin (m): N/A";
    if(a->clearance&&b->clearance){
        row("Nominal clearance (m)",a->clearance->rest,b->clearance->rest);
        row("Conservative compression clearance (m)",a->clearance->compressed,b->clearance->compressed);
        row("Common extension clearance (m)",a->clearance->extended,b->clearance->extended);
        row("Nominal approach (deg)",a->clearance->approach,b->clearance->approach);
        row("Nominal departure (deg)",a->clearance->departure,b->clearance->departure);
        row("Nominal symmetric crest (deg)",a->clearance->breakover,b->clearance->breakover);
    }else report+="\nNominal clearance (m): N/A";
    if(a->blocked_wheel_strokes&&b->blocked_wheel_strokes)
        row("Blocked wheel strokes",static_cast<double>(a->blocked_wheel_strokes->size()),static_cast<double>(b->blocked_wheel_strokes->size()));
    else report+="\nBlocked wheel strokes: N/A";
    if(a->blocked_steering_strokes&&b->blocked_steering_strokes)
        row("Blocked steering strokes",static_cast<double>(a->blocked_steering_strokes->size()),static_cast<double>(b->blocked_steering_strokes->size()));
    else report+="\nBlocked steering strokes: N/A";
    if(a->uncertified_steering_strokes&&b->uncertified_steering_strokes)
        row("Uncertified steering strokes",static_cast<double>(a->uncertified_steering_strokes->size()),static_cast<double>(b->uncertified_steering_strokes->size()));
    else report+="\nUncertified steering strokes: N/A";
    if(a->playable&&b->playable){
        row("Powered radiators",static_cast<double>(a->radiators),static_cast<double>(b->radiators));
        row("Heat modules without same-body radiator",static_cast<double>(a->heat_without_radiator),static_cast<double>(b->heat_without_radiator));
    }
    report+="\nNote: Static estimates, not measured road performance";
    return report;
}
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
    std::string command(std::string_view action,std::string_view payload={}){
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
        if(!editing_&&match_)return match_->command(action,payload);
        if(!editing_&&action.starts_with("weapon_"))return session_.weapon_command(action,payload);
        if(!editing_&&(action=="shift_up"||action=="shift_down"))return session_.shift(action=="shift_up"?1:-1);
        if(!editing_&&(action=="logic_list"||action=="logic_manual"||action=="logic_drive"))return session_.logic_command(action,payload);
        if(!editing_&&action.starts_with("winch_")&&payload.empty())return session_.winch_command(action);
        if(!editing_&&(action=="equipment_list"||action.starts_with("winch_")||action.starts_with("grip_")||action.starts_with("mechanism_")))return session_.equipment_command(action,payload);
        if(!editing_)return "Open EDIT first";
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
        if(action=="match_highland_capture"||action=="match_highland_duel"||action=="match_highland_teams"||action=="match_duel"||action=="match_teams"||action=="match_service_duel"||action=="match_patrol"||action=="match_freight"||action=="match_free"||action=="match_capture"||action=="match_resource"||action=="match_race_sprint"||action=="match_race_slalom"||action=="match_race_mixed"||action=="match_race_circuit"){
            if(map_editing_)return "Return to vehicle editor first";
            unsigned seconds=180;
            if(action=="match_free"&&!payload.empty()){
                json::Value value;int duration=0;
                if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,600,duration))return "Invalid match duration";
                seconds=static_cast<unsigned>(duration);
            }
            auto m=play::MatchSession::create(editor_.design(),(action=="match_duel"||action=="match_highland_duel")?play::MatchMode::duel:(action=="match_teams"||action=="match_highland_teams")?play::MatchMode::teams:action=="match_patrol"?play::MatchMode::patrol:action=="match_freight"?play::MatchMode::freight:action=="match_free"?play::MatchMode::free_for_all:(action=="match_capture"||action=="match_highland_capture")?play::MatchMode::capture:action=="match_resource"?play::MatchMode::resource_duel:action=="match_race_sprint"?play::MatchMode::race_sprint:action=="match_race_slalom"?play::MatchMode::race_slalom:action=="match_race_mixed"?play::MatchMode::race_mixed:action=="match_race_circuit"?play::MatchMode::race_circuit:play::MatchMode::service_duel,seconds,action=="match_highland_duel"||action=="match_highland_teams"||action=="match_highland_capture");
            if(!m)return "Match spawn invalid; check design and body budget";
            match_=std::move(*m);editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
        }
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
            if(payload!="select"&&payload!="crate"&&payload!="container"&&payload!="plank"&&payload!="barrel"&&payload!="boulder"&&payload!="fixed_boulder"&&payload!="platform"&&payload!="lift"&&payload!="shuttle"&&payload!="bridge"&&payload!="goal"&&payload!="spawn"&&payload!="raise"&&payload!="lower"&&payload!="level"&&payload!="target"&&payload!="link_create"&&payload!="link_spring"&&payload!="link_damper"&&payload!="link_pick"&&payload!="move_object"&&payload!="rotate_object"&&payload!="scale_object"&&payload!="copy_object"&&payload!="plant_tree"&&payload!="plant_solid_tree"&&payload!="plant_bush"&&payload!="plant_grass"&&payload!="plant_erase"&&payload!="rock_outcrop"&&payload!="rock_ridge")return "Unknown map tool";
            map_tool_=std::string(payload);map_selected_.reset();clear_map_stage();invalidate();return "Map tool: "+map_tool_;
        }
        if(map_editing_&&(action=="undo"||action=="redo"||action=="erase")){
            if(map_stage_point_)return "Confirm or cancel map placement first";
            const bool ok=action=="undo"?map_editor_.undo():action=="redo"?map_editor_.redo():map_selected_&&map_editor_.erase(*map_selected_);
            if(ok)map_changed();
            return ok?"OK":"No map edit";
        }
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
            if(!editor_.design().flex.empty()){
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
            for(const char* k:{"wheel_config","transmission","actuator_config","weapon_config"})if(auto c=editor_.tuning(id,k)){kind=k;config=std::move(c);break;}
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
