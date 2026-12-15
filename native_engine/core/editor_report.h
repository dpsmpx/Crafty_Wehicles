#pragma once
#include "editor.h"
#include "engineering_diagnostics.h"
#include <sstream>
#include <iomanip>
#include <locale>
namespace cv::editor {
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
    if(frame::uses_multi(d)){frame::MultiAssembly p;return fault_text(frame::compile_multi(d,p));}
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
            if(s->articulation_travel){
                const auto& travel=*s->articulation_travel;
                report+="\nAuthored joint poses checked: "+std::to_string(travel.poses)+" / "+std::to_string(travel.planned_poses);
                report+="\nArticulated wheel stroke conflicts: "+std::to_string(travel.blocked_wheels.size());
                for(auto id:travel.blocked_wheels)report+=" #"+std::to_string(id);
                report+="\nArticulated group overlaps: "+std::to_string(travel.blocked_groups.size());
                for(auto [a,b]:travel.blocked_groups)report+=" "+std::to_string(a+1)+"/"+std::to_string(b+1);
                if(travel.single_axis_only)report+="\nArticulation warning: Single-joint extremes only";
                if(travel.budget_limited)report+="\nArticulation warning: Diagnostic work budget reached";
                report+="\nArticulation note: Sampled hinge poses and wheel strokes; no continuous clearance guarantee";
                report+="\nArticulation scope: Excludes mating parts, tire pairs and legacy proxy steering angles";
            }
            if(s->articulation_clearance){
                const auto& proof=*s->articulation_clearance;
                report+="\nContinuous clear pairs: "+std::to_string(proof.clear_pairs);
                report+="\nContinuous blocked pairs: "+std::to_string(proof.blocked_pairs);
                report+="\nContinuous unresolved pairs: "+std::to_string(proof.unresolved_pairs);
                report+="\nInterval evaluations: "+std::to_string(proof.evaluations);
                report+="\nBlocked part pairs: "+std::to_string(proof.blocked_parts.size());
                for(auto [a,b]:proof.blocked_parts)report+=" #"+std::to_string(a)+"/#"+std::to_string(b);
                report+="\nContinuous blocked wheels: "+std::to_string(proof.blocked_wheels.size());
                for(auto id:proof.blocked_wheels)report+=" #"+std::to_string(id);
                report+="\nBlocked wheel / part pairs: "+std::to_string(proof.blocked_wheel_parts.size());
                for(auto [wheel,part]:proof.blocked_wheel_parts)report+=" #"+std::to_string(wheel)+"/#"+std::to_string(part);
                report+="\nContinuous unresolved wheels: "+std::to_string(proof.unresolved_wheels.size());
                for(auto id:proof.unresolved_wheels)report+=" #"+std::to_string(id);
                if(proof.budget_limited||proof.depth_limited)report+="\nArticulation warning: Interval refinement limit reached";
                report+="\nUnresolved part pairs: "+std::to_string(proof.unresolved_parts.size());
                for(auto [a,b]:proof.unresolved_parts)report+=" #"+std::to_string(a)+"/#"+std::to_string(b);
                report+="\nUnresolved wheel / part pairs: "+std::to_string(proof.unresolved_wheel_parts.size());
                for(auto [a,b]:proof.unresolved_wheel_parts)report+=" #"+std::to_string(a)+"/#"+std::to_string(b);
                report+="\nContinuous clearance note: Conservative pair proof; unresolved is not clear";
            }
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
    if(a->articulation_travel&&b->articulation_travel){
        const auto& x=*a->articulation_travel;const auto& y=*b->articulation_travel;
        if(!x.budget_limited&&!y.budget_limited&&!x.single_axis_only&&!y.single_axis_only){
            row("Articulated wheel stroke conflicts",static_cast<double>(x.blocked_wheels.size()),static_cast<double>(y.blocked_wheels.size()));
            row("Articulated group overlaps",static_cast<double>(x.blocked_groups.size()),static_cast<double>(y.blocked_groups.size()));
        }else report+="\nArticulation warning: Diagnostic coverage incomplete";
        report+="\nArticulation note: Sampled hinge poses and wheel strokes; no continuous clearance guarantee";
    }
    if(a->articulation_clearance&&b->articulation_clearance){
        const auto& x=*a->articulation_clearance;const auto& y=*b->articulation_clearance;
        row("Continuous clear pairs",static_cast<double>(x.clear_pairs),static_cast<double>(y.clear_pairs));
        row("Continuous blocked pairs",static_cast<double>(x.blocked_pairs),static_cast<double>(y.blocked_pairs));
        row("Continuous unresolved pairs",static_cast<double>(x.unresolved_pairs),static_cast<double>(y.unresolved_pairs));
        report+="\nContinuous clearance note: Conservative pair proof; unresolved is not clear";
    }
    if(a->playable&&b->playable){
        row("Powered radiators",static_cast<double>(a->radiators),static_cast<double>(b->radiators));
        row("Heat modules without same-body radiator",static_cast<double>(a->heat_without_radiator),static_cast<double>(b->heat_without_radiator));
    }
    report+="\nNote: Static estimates, not measured road performance";
    return report;
}
}
