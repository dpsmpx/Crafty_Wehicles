#pragma once
#include "render_instances.h"
namespace cv::render {
// Continuous structural geometry over the full rectangular footprint.
// The snapshot stores one proxy per occupied cell in canonical footprint
// order. Emit the complete visual only for piece zero, retaining all
// original proxies for picking, replay and the lightweight mode.
template<class Emit>
inline bool structural_geometry(Emit& emit,const Instance& i,const domain::Spec& spec){
    const auto id=spec.id;
    const bool standard=id=="block",light=id=="light_block",reinforced=id=="reinforced_block";
    const bool armor=id=="armor"||id=="armor_long";
    const bool rail=id=="beam_2"||id=="beam_3"||id=="beam_5"||id=="crossbeam_3"||id=="pillar";
    const bool platform=id=="platform",paired=id=="paired_axle";
    if(!standard&&!light&&!reinforced&&!armor&&!rail&&!platform&&!paired)return false;
    if(i.key.kind!=Kind::part)return false;
    if(i.key.piece!=0)return true;
    const auto& a=i.visual_axes;
    const Vec3 half{spec.size.x*0.5,spec.size.y*0.5,spec.size.z*0.5};
    const Vec3 center=i.shape.center+a[0]*(half.x-0.5)+a[1]*(half.y-0.5)+a[2]*(half.z-0.5);
    const Vec3 metal{0.46,0.49,0.52},dark{0.18,0.20,0.22};
    const auto box=[&](Vec3 p,Vec3 h,Vec3 color,Material material=Material::painted){
        emit(Box{center+a[0]*p.x+a[1]*p.y+a[2]*p.z,h,a},color,material);
    };
    if(paired){
        box({},{1.35,0.22,0.24},i.color,Material::metal);
        box({},{0.35,0.40,0.40},dark,Material::metal);
        for(double sign:{-1.0,1.0}){
            box({sign*1.40,0,0},{0.10,0.40,0.40},metal,Material::metal);
            box({sign*0.85,0.27,0},{0.23,0.05,0.28},i.color);
        }
    }else if(standard){
        box({},{0.44,0.44,0.44},i.color);
        for(double sign:{-1.0,1.0}){
            box({sign*0.47,0,0},{0.03,0.35,0.35},i.color*0.80,Material::metal);
            box({0,sign*0.47,0},{0.35,0.03,0.35},i.color*0.80,Material::metal);
            box({0,0,sign*0.47},{0.35,0.35,0.03},i.color*0.80,Material::metal);
        }
    }else if(light){
        // Hollow square tube: four longitudinal rails and flange rings.
        for(double sign:{-1.0,1.0}){
            box({sign*0.36,0,0},{0.065,0.36,0.49},i.color);
            // Overlap the longitudinal rails at their corners, but
            // stagger the end planes under the flange rings.
            box({0,sign*0.36,0},{0.31,0.065,0.45},i.color);
            for(double end:{-1.0,1.0}){
                box({sign*0.43,0,end*0.46},{0.07,0.43,0.04},metal,Material::metal);
                box({0,sign*0.43,end*0.46},{0.36,0.07,0.04},metal,Material::metal);
            }
        }
    }else if(reinforced){
        box({},{0.46,0.46,0.46},i.color);
        for(double x:{-1.0,1.0})for(double y:{-1.0,1.0})
            box({x*0.40,y*0.40,0},{0.10,0.10,0.50},metal,Material::metal);
        for(double sign:{-1.0,1.0})
            // Recess the center plate below the corner reinforcements.
            // Its inner face overlaps the core; its outer face no longer
            // competes with the corner bars at z=+/-0.50.
            box({0,0,sign*0.473},{0.39,0.39,0.018},dark,Material::metal);
    }else if(armor){
        // Solid thick armor with raised plates, exposed retaining strips.
        box({},{half.x-0.025,half.y-0.055,half.z-0.025},i.color,Material::metal);
        for(double sign:{-1.0,1.0}){
            box({0,sign*0.465,0},{half.x-0.045,0.035,half.z-0.045},i.color);
            box({sign*0.465,0,0},{0.035,0.32,half.z-0.08},i.color*0.78,Material::metal);
            box({0,0,sign*(half.z-0.025)},{0.37,0.29,0.025},metal,Material::metal);
        }
    }else if(platform){
        // Inset the deck from the perimeter rails. Their exterior
        // faces must not be coplanar with the overlapping deck sides.
        box({0,0.22,0},{half.x-0.02,0.15,half.z-0.02},i.color,Material::grille);
        for(double sign:{-1.0,1.0}){
            box({sign*(half.x-0.09),0.05,0},{0.09,0.28,half.z},metal,Material::metal);
            box({0,0.05,sign*(half.z-0.09)},{half.x-0.18,0.28,0.09},metal,Material::metal);
        }
        // Underside ribs overlap the deck and end rails instead of
        // stopping short of the deck's lower surface.
        for(double x:{-1.0,0.0,1.0})box({x,-0.13,0},{0.10,0.23,half.z-0.17},i.color);
    }else{
        // Beam axis is local X, Y or Z depending on the catalog footprint.
        // Full-length I-section web and flanges with end attachment plates.
        const unsigned axis=spec.size.x>1?0:spec.size.y>1?1:2;
        const unsigned u=(axis+1)%3,v=(axis+2)%3;
        const std::array<double,3> h{half.x,half.y,half.z};
        const auto local=[&](double along,double across,double height){
            std::array<double,3> q{};q[axis]=along;q[u]=across;q[v]=height;
            return Vec3{q[0],q[1],q[2]};
        };
        box({},local(h[axis]-0.07,0.09,0.34),i.color);
        for(double sign:{-1.0,1.0}){
            box(local(0,0,sign*0.40),local(h[axis]-0.07,0.44,0.06),i.color);
            box(local(sign*(h[axis]-0.04),0,0),local(0.04,0.49,0.49),metal,Material::metal);
        }
    }
    return true;
}
// Freeform frame beams use their existing oriented bounds rather than
// catalog cell counts. Geometry is normalized to the actual cross-section.
inline bool detailed_frame_beam(Batches& out,const Instance& i){
    if(i.key.kind!=Kind::beam||i.shape.kind!=ShapeKind::box)return false;
    const auto& b=i.shape;
    const std::array<double,3> h{b.half.x,b.half.y,b.half.z};
    const unsigned axis=static_cast<unsigned>(std::max_element(h.begin(),h.end())-h.begin());
    const unsigned u=(axis+1)%3,v=(axis+2)%3;
    const auto local=[&](double along,double across,double height){
        std::array<double,3> q{};q[axis]=along;q[u]=across;q[v]=height;
        return Vec3{q[0],q[1],q[2]};
    };
    const auto box=[&](Vec3 p,Vec3 half,Vec3 c,Material material){
        const auto center=b.center+b.axes[0]*p.x+b.axes[1]*p.y+b.axes[2]*p.z;
        out.boxes.push_back(pack(Instance{{},i.owner,{center,half,b.axes},c},material));
    };
    const double end=std::min(h[axis]*0.10,std::max(h[u],h[v])*0.30);
    // Different longitudinal end planes prevent the overlapping web
    // and flange cross-sections from sharing a same-facing cap.
    // Both extend just inside the full-size end plates.
    box({},local(h[axis]-end*0.92,h[u]*0.25,h[v]*0.72),i.color,Material::metal);
    for(double sign:{-1.0,1.0}){
        // Leave the end plates proud of both flange surfaces.
        box(local(0,0,sign*h[v]*0.80),local(h[axis]-end*0.90,h[u]*0.94,h[v]*0.14),i.color,Material::painted);
        box(local(sign*(h[axis]-end*0.5),0,0),local(end*0.5,h[u],h[v]),i.color*0.75,Material::metal);
    }
    return true;
}
// First original low-poly model pack. All pieces share the existing two
// instanced meshes; no per-part GPU allocation. Coordinates are in the
// canonical one-cell frame (+Z forward, +Y up, +X wheel axle).
template<class Emit>
inline bool detailed_geometry(Emit& emit,const Instance& i,const domain::Spec* spec){
    const auto id=i.visual_id;
    if(!spec)return false;
    if(structural_geometry(emit,i,*spec))return true;
    if(spec->size!=vehicle::Cell{1,1,1})return false;
    auto a=i.visual_axes;
    const auto turn_about_y=[&](double angle){
        const auto x=a[0],z=a[2];
        a[0]=x*std::cos(angle)-z*std::sin(angle);
        a[2]=x*std::sin(angle)+z*std::cos(angle);
    };
    const auto place=[&](Vec3 p){return i.shape.center+a[0]*p.x+a[1]*p.y+a[2]*p.z;};
    const auto box=[&](Vec3 p,Vec3 h,Vec3 c,Material material=Material::painted){
        emit(Box{place(p),h,a},c,material);
    };
    const auto axle=[&](Vec3 p,double r,double half,Vec3 c,Material material=Material::metal){
        emit(Box{place(p),{r,half,r},{a[2],a[0],a[1]},ShapeKind::prism24},c,material);
    };
    const auto top=[&](Vec3 p,double r,double half,Vec3 c,Material material=Material::metal){
        emit(Box{place(p),{r,half,r},a,ShapeKind::prism24},c,material);
    };
    const auto front=[&](Vec3 p,double r,double half,Vec3 c,Material material=Material::metal){
        emit(Box{place(p),{r,half,r},{a[1],a[2],a[0]},ShapeKind::prism24},c,material);
    };
    const Vec3 metal{0.46,0.49,0.52},dark{0.10,0.12,0.15},glass{0.14,0.30,0.40},rubber{0.09,0.10,0.12};
    if(id=="suspension_arm"){
        for(double x:{-0.27,0.27})box({x,0,0},{0.11,0.12,0.49},i.color,Material::metal);
        for(double z:{-0.36,0.36}){
            axle({0,0,z},0.12,0.38,metal);
            box({0,0,z},{0.21,0.09,0.11},dark,Material::metal);
        }
        box({0,0.16,0},{0.18,0.06,0.18},metal);
        return true;
    }
    if(id=="steering_pivot"){
        box({0,0,-0.23},{0.40,0.35,0.26},i.color);
        box({0,0,0.25},{0.28,0.15,0.24},metal,Material::metal);
        top({0,0,0.32},0.16,0.43,dark);
        for(double y:{-0.39,0.39})top({0,y,0.32},0.17,0.055,metal);
        return true;
    }
    if(id=="steering_knuckle"){
        box({0,0,0.25},{0.22,0.30,0.24},i.color,Material::metal);
        top({0,0,0.32},0.16,0.39,metal);
        box({0,0,-0.12},{0.30,0.26,0.26},i.color,Material::metal);
        for(double x:{-0.37,0.37})axle({x,0,0},0.21,0.12,metal);
        return true;
    }
    if(id=="suspension_hub"){
        box({},{0.30,0.27,0.29},i.color,Material::metal);
        for(double x:{-0.37,0.37}){
            axle({x,0,0},0.22,0.12,metal);
            axle({x*1.25,0,0},0.12,0.035,dark);
        }
        box({0,0.30,0},{0.16,0.19,0.18},i.color);
        return true;
    }
    if(spec->has(domain::Flag::wheel_mount)){
        box({},{0.40,0.45,0.45},i.color,Material::metal);
        for(double sign:{-1.0,1.0}){
            box({sign*0.45,0,0},{0.05,0.38,0.38},metal);
            axle({sign*0.49,0,0},0.24,0.01,dark);
        }
        if(spec->id=="suspension_mount")top({0,0.43,0},0.20,0.07,{0.72,0.48,0.16});
        else box({0,0.465,0},{0.32,0.035,0.25},dark);
        return true;
    }
    if(spec->has(domain::Flag::wheel)){
        const double r=i.key.kind==Kind::wheel?i.shape.half.x:0.49;
        const double width=i.key.kind==Kind::wheel?i.shape.half.y:tire_half_width;
        const bool off=spec->has(domain::Flag::offroad);
        // Tire shoulder, central tread and inset hub; all lie inside the
        // physical radius/width. Role marker survives factory/paint changes.
        axle({},r*(off?0.94:0.97),width*0.88,rubber,Material::rubber);
        axle({},r*(off?0.96:1.0),width*(off?0.73:0.57),rubber*1.22,Material::rubber);
        const Vec3 role=spec->has(domain::Flag::drive)?Vec3{0.85,0.48,0.15}:
            spec->has(domain::Flag::steer)?Vec3{0.20,0.66,0.82}:metal;
        for(double sign:{-1.0,1.0}){
            axle({sign*width*0.91,0,0},r*(off?0.56:0.63),width*0.06,metal*0.65+i.color*0.35);
            if(spec->has(domain::Flag::steer))
                box({sign*width*0.985,0,0},{width*0.015,r*0.11,r*0.33},role,Material::metal);
            else axle({sign*width*0.985,0,0},r*(spec->has(domain::Flag::drive)?0.32:0.18),width*0.015,role);
        }
        // Low-cost tread blocks on off-road tires (eight aligned lugs).
        if(off)for(int k=0;k<8;++k){
            const double t=k*std::acos(-1.0)/4;
            const auto radial=a[1]*std::cos(t)+a[2]*std::sin(t);
            const auto tangent=a[2]*std::cos(t)-a[1]*std::sin(t);
            // Keep the lug corners inside the physical regular 24-gon,
            // not merely inside its circumscribed circle. Narrower lugs
            // also leave a visible gap between tread and shoulder.
            emit(Box{i.shape.center+radial*(r*0.95),
                {width*0.80,r*0.035,r*0.085},{a[0],radial,tangent}},dark,Material::rubber);
        }
        return true;
    }
    if(id=="cab"){
        box({0,-0.23,0},{0.49,0.26,0.49},i.color);
        box({0,0.15,-0.03},{0.40,0.25,0.39},i.color);
        box({0,0.43,-0.03},{0.45,0.045,0.43},i.color);
        box({0,0.18,0.374},{0.32,0.17,0.018},glass,Material::glass);
        box({0,0.18,-0.425},{0.27,0.14,0.015},glass,Material::glass);
        for(double sign:{-1.0,1.0}){
            box({sign*0.405,0.18,-0.02},{0.012,0.16,0.26},glass,Material::glass);
            box({sign*0.31,-0.15,0.485},{0.09,0.055,0.01},{0.94,0.86,0.59},Material::glass);
        }
        return true;
    }
    if(id=="motor"||id=="motor_light"||id=="motor_heavy"){
        const double h=id=="motor_light"?0.26:id=="motor_heavy"?0.39:0.32;
        box({0,-0.34,0},{0.47,0.14,0.46},metal);
        box({0,-0.04,0},{0.32,h,0.37},i.color);
        // Visible rib counts and a stepped output shaft distinguish the
        // three engine ratings even when the player paints them alike.
        const int ribs=id=="motor_light"?2:id=="motor_heavy"?4:3;
        for(int k=0;k<ribs;++k){
            const double z=-0.26+0.52*k/(ribs-1);
            box({0,0.04,z},{0.41,h*0.77,0.045},metal,Material::metal);
        }
        box({0,h-0.01,-0.12},{0.29,0.09,0.17},dark,Material::plastic);
        for(double sign:{-1.0,1.0}){
            axle({sign*0.375,0.04,0.16},0.15,0.065,metal);
            axle({sign*0.447,0.04,0.16},0.085,0.043,dark,Material::metal);
        }
        return true;
    }
    if(id=="electric_motor"||id=="electric_motor_light"||id=="electric_motor_heavy"){
        const double r=id=="electric_motor_light"?0.25:id=="electric_motor_heavy"?0.40:0.33;
        box({0,-0.40,0},{0.48,0.09,0.45},metal);
        axle({0,0,0},r,0.37,i.color,Material::painted);
        for(double sign:{-1.0,1.0}){
            axle({sign*0.375,0,0},r*0.76,0.045,metal);
            axle({sign*0.444,0,0},r*0.32,0.044,metal);
        }
        for(double x:{-0.26,0.0,0.26})axle({x,0,0},r*1.12,0.045,dark);
        box({0,r+0.025,0},{0.17,0.035,0.15},metal);
        // Colored terminal block on the outside of the housing.
        box({0,r+0.072,0},{0.12,0.013,0.10},{0.83,0.47,0.16},Material::plastic);
        return true;
    }
    if(id=="battery"||id=="battery_light"||id=="battery_large"){
        const double h=id=="battery_light"?0.23:id=="battery_large"?0.37:0.30;
        box({0,-0.47+h,0},{0.45,h,0.43},i.color);
        box({0,-0.45+2*h,0},{0.47,0.035,0.45},dark,Material::plastic);
        // Seat the terminals into the top lid rather than leaving a gap.
        const double y=-0.36+2*h;
        top({-0.29,y,-0.24},0.09,0.06,{0.85,0.22,0.16});
        top({0.29,y,-0.24},0.09,0.06,metal);
        const auto level=i.electrical_level;
        if(level>=0&&std::isfinite(level)){
            const auto charge=std::clamp(level,0.0,1.0);
            box({0,-0.46+h,0.435},{0.27,h*0.42,0.012},dark,Material::plastic);
            // Three bounded rectangular charge bars within the original label.
            for(int k=0;k<3;++k){
                const auto fill=std::clamp(charge*3-k,0.0,1.0);
                const Vec3 off{0.22,0.24,0.23},on{0.18,0.78,0.36};
                box({-0.17+0.17*k,-0.46+h,0.451},{0.065,h*0.29,0.008},off*(1-fill)+on*fill,Material::plastic);
            }
        }else box({0,-0.46+h,0.435},{0.27,h*0.42,0.012},{0.83,0.84,0.72},Material::plastic);
        return true;
    }
    if(id=="generator"||id=="generator_heavy"){
        const bool heavy=id=="generator_heavy";
        // Distinct two-module silhouette: engine, alternator and base skid.
        box({0,-0.41,0},{0.48,0.075,0.48},metal,Material::metal);
        // Engine saddle joins both ratings to the skid, including the
        // smaller engine whose lower face is otherwise above the base.
        box({0,-0.305,-0.22},{0.28,0.045,0.20},dark,Material::metal);
        box({0,-0.04,-0.22},{0.35,heavy?0.33:0.25,0.23},i.color);
        for(double z:{-0.32,-0.14})box({0,0.02,z},{0.43,0.20,0.04},metal,Material::metal);
        front({0,-0.07,0.17},heavy?0.34:0.28,0.22,metal,Material::painted);
        front({0,-0.07,0.405},heavy?0.24:0.19,0.045,dark,Material::grille);
        // Fuel tank touches the engine; its filler is above the lid.
        box({0,0.295,-0.20},{0.27,0.105,0.20},dark,Material::plastic);
        top({0,0.425,-0.25},0.075,0.035,metal);
        // Terminal enclosure overlaps the alternator case and terminals
        // are seated into the lid, not floating above it.
        box({0.30,0.16,0.15},{0.14,0.12,0.17},i.color);
        top({0.36,0.305,0.09},0.055,0.035,{0.85,0.22,0.16});
        top({0.36,0.305,0.22},0.055,0.035,metal);
        if(heavy)box({-0.39,0.13,0.13},{0.055,0.19,0.25},metal,Material::metal);
        return true;
    }
    if(id=="cargo"){
        // Timber freight crate in a metal frame: grain, corner posts,
        // side ribs, door seam and locking bars.
        box({},{0.42,0.42,0.45},i.color,Material::wood);
        for(double x:{-1.0,1.0})for(double z:{-1.0,1.0})
            box({x*0.455,0,z*0.455},{0.045,0.49,0.045},metal,Material::metal);
        for(double y:{-1.0,1.0})box({0,y*0.46,0},{0.45,0.04,0.45},i.color*0.8);
        for(double x:{-1.0,1.0})for(double z:{-0.24,0.0,0.24})
            box({x*0.445,0,z},{0.025,0.39,0.04},i.color*0.82);
        box({0,0,0.461},{0.014,0.40,0.012},dark,Material::metal);
        for(double x:{-0.22,0.22})box({x,0,0.47},{0.025,0.35,0.02},metal,Material::metal);
        return true;
    }
    if(id=="coupler"||id=="trailer_hitch"){
        box({0,0,-0.40},{0.45,0.32,0.10},i.color);
        if(id=="coupler"){
            // Clevis with a transverse pin.
            for(double x:{-0.28,0.28})box({x,0,0.04},{0.10,0.26,0.35},metal,Material::metal);
            axle({0,0,0.27},0.12,0.41,metal);
            // End caps extend beyond the clevis arms; unlike a ring at
            // the center, the retaining heads remain visible from outside.
            for(double sign:{-1.0,1.0})
                axle({sign*0.425,0,0.27},0.165,0.025,dark);
        }else{
            // Drawbar with a raised ball-like coupling head.
            box({0,-0.10,0.02},{0.17,0.14,0.36},metal,Material::metal);
            top({0,0.07,0.30},0.10,0.13,metal);
            top({0,0.23,0.30},0.19,0.07,metal);
            top({0,0.32,0.30},0.14,0.025,metal);
        }
        return true;
    }
    if(id=="servo"||id=="servo_heavy"){
        const bool heavy=id=="servo_heavy";
        const double radius=heavy?0.39:0.31;
        box({0,0,-0.36},{0.47,0.47,0.13},i.color);
        front({0,0,-0.03},radius,0.22,i.color,Material::painted);
        front({0,0,0.24},radius*0.90,0.06,metal);
        front({0,0,0.36},radius*0.47,0.11,metal);
        for(double x:{-1.0,1.0}){
            box({x*0.43,0,-0.10},{0.05,0.30,0.15},metal,Material::metal);
            if(heavy)box({x*0.29,0.40,-0.06},{0.07,0.055,0.22},dark,Material::metal);
        }
        // Top dial shows actual hinge travel, not command target. The
        // physical actuator head already follows the joint's body pose.
        // The small servo's housing ends below the dial. Add a seated
        // pedestal for both sizes so the moving indicator is supported.
        top({0,0.315,0.12},0.12,0.045,metal);
        top({0,0.38,0.12},0.16,0.035,dark,Material::metal);
        // Rotate the indicator around the actual local Y axis while
        // retaining the dial centre at local (0,0.38,0.12).
        const auto dial_center=place({0,0.43,0.12});
        turn_about_y(model_angle(i.motion_level));
        emit(Box{dial_center+a[2]*0.065,{0.025,0.015,0.09},a},{0.90,0.64,0.18},Material::painted);
        return true;
    }
    if(id=="piston"||id=="piston_long"){
        const bool longer=id=="piston_long";
        const double radius=longer?0.30:0.24;
        box({0,0,-0.40},{0.44,0.44,0.09},i.color);
        front({0,0,-0.08},radius,0.28,i.color,Material::painted);
        front({0,0,-0.31},radius*1.16,0.045,metal);
        front({0,0,0.20},radius*1.16,0.055,metal);
        front({0,0,0.36},radius*0.42,0.14,metal);
        box({radius+0.06,0,-0.20},{0.06,0.11,0.12},metal,Material::metal);
        if(longer)box({0,-0.36,-0.03},{0.22,0.06,0.25},dark,Material::metal);
        return true;
    }
    if(id=="suspension_hinge"||id=="suspension_carrier"){
        const bool base=id=="suspension_hinge";
        box({0,0,-0.27},{0.40,0.35,0.22},i.color,Material::painted);
        if(base){
            for(double sign:{-1.0,1.0})box({sign*0.32,0,0.18},{0.09,0.26,0.30},metal);
            axle({0,0,0.37},0.12,0.42,dark);
        }else{
            box({0,0,0.20},{0.20,0.23,0.28},metal);
            axle({0,0,0.32},0.18,0.22,metal);
        }
        return true;
    }
    if(id=="actuator_head"){
        front({0,0,0.33},0.19,0.16,metal);
        front({0,0,0.13},0.33,0.07,metal);
        box({0,0,-0.17},{0.43,0.43,0.23},i.color);
        box({0,0,-0.43},{0.34,0.34,0.06},metal,Material::metal);
        return true;
    }
    if(id=="gripper"){
        box({0,0,-0.32},{0.45,0.30,0.17},i.color);
        // The game's fixed grip is binary, not a simulated jaw motor.
        // Reflect its actual attachment state without inventing travel.
        const double x=i.grip_closed?0.24:0.37;
        for(double sign:{-1.0,1.0}){
            top({sign*x,0,-0.10},0.10,0.25,metal);
            box({sign*x,0,0.13},{0.09,0.18,0.27},i.color);
            box({sign*(x-0.06),0,0.41},{0.15,0.18,0.07},metal,Material::metal);
            box({sign*(x-0.13),0,0.36},{0.06,0.13,0.04},rubber,Material::rubber);
        }
        return true;
    }
    if(id=="winch"){
        box({0,-0.35,0},{0.48,0.14,0.48},i.color);
        axle({0,0,0},0.26,0.30,dark,Material::metal);
        for(double x:{-0.34,0.34}){
            axle({x,0,0},0.35,0.045,metal);
            box({x*1.25,-0.04,0},{0.05,0.29,0.38},i.color);
        }
        for(double x:{-0.20,-0.10,0.0,0.10,0.20})axle({x,0,0},0.28,0.045,{0.40,0.31,0.20},Material::cable);
        // Visible axle ends on the outside of the bearing supports.
        for(double sign:{-1.0,1.0})
            axle({sign*0.435,0,0},0.10,0.055,metal);
        box({0,0.03,0.445},{0.32,0.10,0.035},metal,Material::metal);
        front({0,0.03,0.482},0.065,0.017,dark);
        return true;
    }
    if(spec->has(domain::Flag::weapon)){
        // Fictional pulse modules, distinct silhouettes and emitter heads.
        box({0,-0.36,-0.04},{0.46,0.12,0.43},i.color);
        const Vec3 glow{0.56,0.81,0.96};
        if(id=="pulse"){
            box({0,-0.06,-0.15},{0.29,0.23,0.30},i.color);
            front({0,0.02,0.16},0.15,0.30,metal);
            front({0,0.02,0.47},0.21,0.025,dark);
            front({0,0.02,0.495},0.10,0.005,glow,Material::glass);
        }else if(id=="rapid"){
            box({0,-0.08,-0.19},{0.36,0.20,0.27},i.color);
            for(double x:{-0.18,0.18}){
                front({x,0.05,0.13},0.09,0.32,metal);
                front({x,0.05,0.46},0.13,0.025,dark);
                front({x,0.05,0.49},0.065,0.008,glow,Material::glass);
            }
        }else if(id=="heavy_pulse"){
            box({0,0,-0.18},{0.43,0.32,0.27},i.color);
            front({0,0,0.16},0.25,0.28,metal);
            front({0,0,0.44},0.33,0.05,dark);
            front({0,0,0.495},0.20,0.005,glow,Material::glass);
            for(double x:{-0.41,0.41})box({x,0,0.02},{0.06,0.20,0.28},i.color);
        }else if(id=="turret"){
            top({0,-0.20,0},0.40,0.08,metal);
            top({0,-0.06,0},0.34,0.10,dark);
            // Base stays fixed, rotating upper assembly follows runtime yaw.
            // Radial extent stays within the one-cell footprint at any yaw.
            turn_about_y(model_angle(i.motion_level));
            box({0,0.14,-0.06},{0.26,0.17,0.24},i.color);
            const auto pivot=place({0,0.16,0});
            const auto pitch=rotation_delta(a[0],-i.barrel_elevation);
            a[1]=rotate(pitch,a[1]);a[2]=rotate(pitch,a[2]);
            const auto barrel=[&](double z,double r,double half,Vec3 tint,Material material=Material::metal){
                emit(Box{pivot+a[2]*z,{r,half,r},{a[1],a[2],a[0]},ShapeKind::prism24},tint,material);
            };
            barrel(0.23,0.10,0.22,metal);
            barrel(0.46,0.14,0.018,dark);
            barrel(0.479,0.07,0.004,glow,Material::glass);
        }else return false;
        return true;
    }
    if(id=="wire"){
        // Insulated bus and exposed metal terminals on mounting blocks.
        for(double z:{-0.39,0.39}){
            box({0,-0.12,z},{0.25,0.21,0.10},dark,Material::plastic);
            front({0,0.03,z},0.12,0.10,metal);
        }
        front({0,0.03,0},0.095,0.34,{0.68,0.31,0.16},Material::rubber);
        return true;
    }
    if(id=="switch"){
        box({0,-0.27,0},{0.43,0.21,0.43},i.color,Material::plastic);
        box({0,-0.03,0},{0.25,0.06,0.31},dark,Material::plastic);
        axle({0,0.04,0},0.13,0.20,metal);
        const bool closed=i.electrical_level>=0.5;
        const double z=closed?-0.12:0.12;
        box({0,0.16,z},{0.12,0.18,0.06},metal,Material::metal);
        box({0,0.36,z},{0.16,0.09,0.095},closed?Vec3{0.25,0.78,0.35}:Vec3{0.82,0.26,0.16},Material::plastic);
        return true;
    }
    if(id=="lamp"){
        box({0,0,-0.35},{0.35,0.35,0.13},i.color);
        front({0,0,-0.05},0.40,0.22,metal);
        front({0,0,0.20},0.34,0.035,dark);
        const double level=i.electrical_level<0||!std::isfinite(i.electrical_level)?1:std::clamp(i.electrical_level,0.0,1.0);
        const Vec3 unlit{0.20,0.22,0.24},lit{0.95,0.86,0.57};
        front({0,0,0.26},0.30,0.045,unlit*(1-level)+lit*level,Material::glass);
        return true;
    }
    if(id=="sensor_distance"||id=="sensor_speed"||id=="sensor_tilt"||
       id=="sensor_position"||id=="sensor_charge"){
        box({0,-0.20,0},{0.37,0.25,0.39},i.color,Material::plastic);
        if(id=="sensor_distance"){
            // Twin optical apertures.
            for(double x:{-0.19,0.19}){
                front({x,0.08,0.27},0.14,0.17,metal);
                front({x,0.08,0.455},0.095,0.02,glass,Material::glass);
            }
        }else if(id=="sensor_speed"){
            top({0,0.08,0},0.32,0.06,metal);
            top({0,0.15,0},0.28,0.018,dark,Material::plastic);
            box({0.09,0.18,0.08},{0.035,0.015,0.17},{0.94,0.61,0.20},Material::plastic);
        }else if(id=="sensor_tilt"){
            box({0,0.115,0},{0.28,0.075,0.16},metal,Material::metal);
            axle({0,0.23,0},0.12,0.27,{0.35,0.71,0.40},Material::glass);
            // End retainers seat the vial in its cradle.
            for(double sign:{-1.0,1.0})
                axle({sign*0.245,0.23,0},0.135,0.028,metal);
            top({0,0.355,0},0.05,0.014,{0.86,0.92,0.70},Material::glass);
        }else if(id=="sensor_position"){
            box({0,0.115,0},{0.32,0.075,0.30},metal,Material::metal);
            for(double x:{-0.23,0.23})box({x,0.22,0},{0.04,0.040,0.27},dark,Material::plastic);
            box({0,0.24,0.08},{0.25,0.075,0.065},{0.84,0.66,0.22},Material::metal);
        }else{
            box({0,0.115,0},{0.32,0.075,0.27},dark,Material::plastic);
            for(int k=0;k<4;++k)box({-0.21+k*0.14,0.20,0},{0.045,0.025,0.09+k*0.045},{0.33,0.76,0.44},Material::glass);
            box({0.335,0.115,0},{0.045,0.04,0.08},metal,Material::metal);
        }
        return true;
    }
    if(id.starts_with("logic_")){
        // Raised, original symbolic marks on a common electronics package.
        // Coordinates in the top plane; strokes use instanced thin boxes.
        // No font, texture atlas or extra draw calls required.
        const Vec3 ink{0.86,0.89,0.78};
        const auto stroke=[&](double x0,double z0,double x1,double z1){
            const auto delta=a[0]*(x1-x0)+a[2]*(z1-z0);
            const double length=norm(delta);
            const auto dir=delta/length;
            const auto side=cross(a[1],dir);
            emit(Box{place({(x0+x1)*0.5,0.33,(z0+z1)*0.5}),
                {0.032,0.025,length*0.5},{side,a[1],dir}},ink,Material::plastic);
        };
        box({0,-0.10,0},{0.37,0.35,0.38},i.color,Material::plastic);
        box({0,0.27,0},{0.33,0.045,0.33},dark,Material::plastic);
        for(double x:{-0.43,0.43})box({x,-0.12,0},{0.06,0.08,0.29},metal,Material::metal);
        // Asymmetric front-corner orientation witness on every chip.
        // Without it an AND wedge turned 180 degrees looks like OR.
        // It is outside the symbol field and within the mounting envelope.
        box({-0.285,0.335,0.285},{0.027,0.025,0.027},{0.89,0.60,0.19},Material::plastic);
        const auto wedge=[&](bool up){
            const double s=up?1.0:-1.0;
            stroke(-0.23,-0.18*s,0,0.18*s);stroke(0,0.18*s,0.23,-0.18*s);
        };
        const auto bubble=[&](){top({0,0.33,-0.24},0.07,0.025,ink,Material::plastic);};
        if(id=="logic_and")wedge(true);
        else if(id=="logic_or")wedge(false);
        else if(id=="logic_not"){stroke(-0.22,0.14,0.16,0.14);stroke(0.16,0.14,0.16,-0.14);}
        else if(id=="logic_nand"){wedge(true);bubble();}
        else if(id=="logic_nor"){wedge(false);top({0,0.33,0.24},0.07,0.025,ink,Material::plastic);}
        else if(id=="logic_xor"){wedge(false);stroke(-0.18,-0.24,0.18,-0.24);}
        else if(id=="logic_add"){stroke(-0.22,0,0.22,0);stroke(0,-0.22,0,0.22);}
        else if(id=="logic_subtract"){stroke(-0.23,0,0.23,0);}
        else if(id=="logic_multiply"){stroke(-0.19,-0.19,0.19,0.19);stroke(-0.19,0.19,0.19,-0.19);}
        else if(id=="logic_compare"){stroke(-0.22,-0.09,0.22,-0.09);stroke(-0.22,0.09,0.22,0.09);}
        else if(id=="logic_min"){
            // Down arrow toward a lower limit bar.
            stroke(0,0.23,0,-0.12);stroke(-0.14,0.02,0,-0.12);stroke(0,-0.12,0.14,0.02);
            stroke(-0.21,-0.23,0.21,-0.23);
        }else if(id=="logic_max"){
            // Up arrow toward an upper limit bar; two short lower ticks
            // distinguish the symbol even before locating the pin marker.
            stroke(0,-0.23,0,0.12);stroke(-0.14,-0.02,0,0.12);stroke(0,0.12,0.14,-0.02);
            stroke(-0.21,0.23,0.21,0.23);
            stroke(-0.19,-0.23,-0.19,-0.16);stroke(0.19,-0.23,0.19,-0.16);
        }else if(id=="logic_timer"){
            // Octagonal clock face with two hands, rather than a diamond.
            for(unsigned k=0;k<8;++k){
                const double start_angle=k*std::acos(-1.0)/4,end_angle=(k+1)*std::acos(-1.0)/4;
                stroke(0.24*std::cos(start_angle),0.24*std::sin(start_angle),0.24*std::cos(end_angle),0.24*std::sin(end_angle));
            }
            stroke(0,0,0,0.16);stroke(0,0,0.12,-0.06);
        }else if(id=="logic_input"){
            stroke(-0.24,0,0.22,0);stroke(0.22,0,0.06,0.16);stroke(0.22,0,0.06,-0.16);
        }else if(id=="logic_latch"){
            stroke(-0.21,-0.21,0.21,-0.21);stroke(0.21,-0.21,0.21,0.21);stroke(0.21,0.21,-0.21,0.21);stroke(-0.21,0.21,-0.21,-0.21);
            stroke(-0.09,0.12,-0.09,-0.12);stroke(-0.09,-0.12,0.09,-0.12);
        }else if(id=="logic_edge"){
            stroke(-0.24,-0.16,0,-0.16);stroke(0,-0.16,0,0.16);stroke(0,0.16,0.24,0.16);
        }else if(id=="logic_constant"){
            stroke(0,-0.22,0,0.22);stroke(0,0.22,-0.10,0.10);stroke(-0.13,-0.22,0.13,-0.22);
        }else return false;
        return true;
    }
    if(id=="radiator"){
        // Thin framed heat exchanger, visible fin field, fan and hose ports.
        box({0,0,0},{0.48,0.45,0.19},i.color);
        box({0,0,0.205},{0.39,0.38,0.025},dark,Material::grille);
        for(int k=-3;k<=3;++k)box({0,k*0.10,0.24},{0.38,0.015,0.018},metal,Material::metal);
        // Side rails overlap the fin ends without coincident outer faces.
        for(double sign:{-1.0,1.0})box({sign*0.405,0,0.215},{0.04,0.40,0.055},i.color,Material::metal);
        front({0,0,-0.225},0.31,0.045,dark,Material::plastic);
        front({0,0,-0.28},0.10,0.025,metal);
        // Expose the hose necks above and below the shorter tank.
        top({-0.27,0.47,0},0.09,0.025,metal);
        top({0.27,-0.47,0},0.09,0.025,metal);
        return true;
    }
    return false;
}
inline void emit_component(Batches& out,BodyId owner,const Box& shape,Vec3 color,Material material){
    (shape.kind==ShapeKind::box?out.boxes:out.cylinders).push_back(pack(Instance{{},owner,shape,color},material));
}
// Build one shared authored mesh from the same standard block recipe.
// Positions use the one-cell proxy's half extents; UVs and grain phase
// are baked in the original individual component's local coordinates.
// The panels' inner faces touch the solid core and cannot be seen.
inline Mesh standard_block_mesh(){
    Mesh m;
    const auto unit=indexed_primitive(ShapeKind::box);
    Instance i{{Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{1,1,1},"block"};
    auto emit=[&](const Box& shape,Vec3 color,Material material){
        const auto offset=static_cast<std::uint32_t>(m.vertices.size());
        for(auto v:unit.vertices){
            const Vec3 local{v.position.x*shape.half.x,v.position.y*shape.half.y,v.position.z*shape.half.z};
            v.position=(shape.center+local)*2;
            // Reconstruct the original component's inverse-scale normal
            // when the compound instance supplies the cell's inverse scale.
            v.normal={v.normal.x/(2*shape.half.x),v.normal.y/(2*shape.half.y),v.normal.z/(2*shape.half.z)};
            v.color=color;
            const auto chart=static_cast<unsigned>(v.chart);
            const std::array<double,3> half{shape.half.x,shape.half.y,shape.half.z};
            const unsigned axis=chart-1;
            v.uv={(v.uv[0]-0.5)*4*half[(axis+1)%3]+0.5,(v.uv[1]-0.5)*4*half[(axis+2)%3]+0.5};
            m.vertices.push_back(v);
            m.baked.push_back({float(local.x),float(local.y),float(local.z),static_cast<float>(material)});
        }
        for(std::size_t k=0;k<unit.indices.size();k+=3){
            const auto& normal=unit.vertices[unit.indices[k]].normal;
            if(material==Material::metal&&dot(normal,shape.center)<-0.4)continue;
            for(unsigned n=0;n<3;++n)m.indices.push_back(offset+unit.indices[k+n]);
        }
    };
    structural_geometry(emit,i,*domain::find_spec("block"));
    return m;
}
inline bool detailed_part(Batches& out,const Instance& i){
    auto emit=[&](const Box& shape,Vec3 color,Material material){emit_component(out,i.owner,shape,color,material);};
    return detailed_geometry(emit,i,domain::find_spec(i.visual_id));
}
// Immutable catalog recipes, bounded by the fixed catalog rather than
// by object identity, paint, player, session, frame or network input.
// Stateful and variable-size models deliberately keep the direct path.
// Static multicolumn parts retain their existing piece-zero emission.
inline bool cacheable_model(const domain::Spec& spec){
    return spec.size==vehicle::Cell{1,1,1}&&!spec.has(domain::Flag::wheel)&&
        !rotating_model(spec.id)&&spec.capacity==0&&spec.id!="switch"&&spec.id!="lamp"&&spec.id!="gripper";
}
struct LocalComponent {
    Box shape;
    Vec3 base{},gain{};
    Material material{};
};
struct LocalModel {
    std::vector<LocalComponent> pieces;
    bool valid{};
};
inline const auto& local_model_catalog(){
    static const auto models=[]{
        std::array<LocalModel,domain::specs.size()> result{};
        for(std::size_t k=0;k<domain::specs.size();++k){
            const auto& spec=domain::specs[k];
            if(!cacheable_model(spec))continue;
            Instance i{{Kind::part,1,0},0,{{0,0,0},{0.5,0.5,0.5}},{0,0,0},spec.id};
            auto& recipe=result[k];
            auto black=[&](const Box& shape,Vec3 c,Material m){recipe.pieces.push_back({shape,c,{},m});};
            if(!detailed_geometry(black,i,&spec)||recipe.pieces.empty()||recipe.pieces.size()>16){recipe.pieces.clear();continue;}
            i.color={1,1,1};std::size_t n=0;bool valid=true;
            auto white=[&](const Box& shape,Vec3 c,Material m){
                if(n>=recipe.pieces.size()){valid=false;return;}
                auto& p=recipe.pieces[n++];
                if(p.material!=m||p.shape.kind!=shape.kind||norm(p.shape.center-shape.center)>1e-12||norm(p.shape.half-shape.half)>1e-12)valid=false;
                for(unsigned axis=0;axis<3;++axis)if(norm(p.shape.axes[axis]-shape.axes[axis])>1e-12)valid=false;
                p.gain=c-p.base;
            };
            valid=detailed_geometry(white,i,&spec)&&valid&&n==recipe.pieces.size();
            if(valid)recipe.valid=true;else recipe.pieces.clear();
        }
        return result;
    }();
    return models;
}
inline bool cached_detailed_part(Batches& out,const Instance& i){
    const auto* spec=domain::find_spec(i.visual_id);
    if(!spec)return false;
    const auto& recipe=local_model_catalog()[static_cast<std::size_t>(spec-domain::specs.data())];
    if(!recipe.valid||i.key.kind!=Kind::part||i.key.piece!=0){
        auto emit=[&](const Box& shape,Vec3 color,Material material){emit_component(out,i.owner,shape,color,material);};
        return detailed_geometry(emit,i,spec);
    }
    const auto& a=i.visual_axes;
    const auto transform=[&](Vec3 v){
        // Most pieces are axis-aligned in model space. Avoid multiplying
        // full rotation matrices for these common unit basis vectors.
        if(v.x==0&&v.y==0)return a[2]*v.z;
        if(v.x==0&&v.z==0)return a[1]*v.y;
        if(v.y==0&&v.z==0)return a[0]*v.x;
        return a[0]*v.x+a[1]*v.y+a[2]*v.z;
    };
    for(const auto& p:recipe.pieces){
        auto shape=p.shape;
        shape.center=i.shape.center+transform(shape.center);
        for(auto& axis:shape.axes)axis=transform(axis);
        const Vec3 color{p.base.x+p.gain.x*i.color.x,p.base.y+p.gain.y*i.color.y,p.base.z+p.gain.z*i.color.z};
        emit_component(out,i.owner,shape,color,p.material);
    }
    return true;
}
// Damage is a snapshot property, not inferred from paint. Affect every
// visible component, not just the painted shell; no extra GPU attributes
// or draw calls. Preserve pristine and legacy colors exactly.
inline void shade_damaged(PackedInstance& p,double health){
    if(!std::isfinite(health)||health>=1)return;
    const auto wear=1-std::clamp(health,0.0,1.0);
    const double gray=0.299*p.color[0]+0.587*p.color[1]+0.114*p.color[2];
    for(auto& c:p.color)c=static_cast<float>((c*(1-0.35*wear)+gray*0.35*wear)*(1-0.45*wear));
}
inline void batches_into(Batches& result,const Scene& scene,std::size_t extra_boxes=0,bool detailed=false,std::size_t extra_cylinders=0,std::optional<Key> hidden={}){
    result.boxes.clear();result.cylinders.clear();result.box_lod.clear();
    const auto boxes=static_cast<std::size_t>(std::count_if(scene.instances.begin(),scene.instances.end(),
        [](const Instance& i){return i.shape.kind==ShapeKind::box;}));
    result.boxes.reserve(boxes+extra_boxes);
    result.cylinders.reserve(scene.instances.size()-boxes+extra_cylinders);
    for(const auto& i:scene.instances){
        if(hidden&&i.key==*hidden)continue;
        if(i.visual_id==rock_visual&&i.shape.kind==ShapeKind::prism24){
            // Exact collision silhouette, faceted prism and mineral texture
            // in both graphics modes. No extra geometry batch.
            result.cylinders.push_back(pack(i,Material::gravel));continue;
        }
        if(detailed){
            const auto box_begin=result.boxes.size(),cylinder_begin=result.cylinders.size();
            if(detailed_frame_beam(result,i)||cached_detailed_part(result,i)){
                for(auto k=box_begin;k<result.boxes.size();++k)shade_damaged(result.boxes[k],i.visual_health);
                for(auto k=cylinder_begin;k<result.cylinders.size();++k)shade_damaged(result.cylinders[k],i.visual_health);
                // Closed, one-cell construction solids only. Hollow blocks,
                // frames and functional/dynamic modules retain full detail.
                if(i.key.kind==Kind::part&&i.key.piece==0&&
                   (i.visual_id=="block"||i.visual_id=="reinforced_block"||i.visual_id=="armor")&&
                   result.cylinders.size()==cylinder_begin&&result.boxes.size()-box_begin>1){
                    auto coarse=i;coarse.shape={i.shape.center,{0.5,0.5,0.5},i.visual_axes};
                    auto proxy=pack(coarse,i.visual_id=="armor"?Material::metal:Material::painted);
                    shade_damaged(proxy,i.visual_health);
                    result.box_lod.push_back({box_begin,result.boxes.size()-box_begin,proxy,i.visual_id=="block"});
                }
                continue;
            }
        }
        (i.shape.kind==ShapeKind::box?result.boxes:result.cylinders).push_back(pack(i));
    }
}
inline Batches batches(const Scene& scene,std::size_t extra_boxes=0,bool detailed=false){
    Batches result;batches_into(result,scene,extra_boxes,detailed);return result;
}
// Isolated catalog inspection fixture, with no simulation or editor state.
// Anchor and piece order match capture_vehicle; center the entire footprint.
inline std::optional<Scene> gallery_scene(std::size_t index,unsigned orientation=0,double health=1,double state=-1){
    if(index>=domain::specs.size()||orientation>=domain::bases.size()||
       !std::isfinite(health)||health<0||health>1||!std::isfinite(state)||state<-1||state>1)return std::nullopt;
    const auto& spec=domain::specs[index];
    Scene scene;
    const auto a=part_visual_axes(orientation);
    if(spec.has(domain::Flag::wheel)){
        scene.instances.push_back({{Kind::wheel,1,0},1,{{0,0,0},{0.49,tire_half_width,0.49},{a[2],a[0],a[1]},ShapeKind::prism24},spec.color,spec.id,a});
    }else{
        const auto cells=domain::footprint(spec,{},orientation);
        if(cells.empty())return std::nullopt;
        Vec3 center{};
        for(auto c:cells)center=center+Vec3{double(c.x),double(c.y),double(c.z)};
        center=center/double(cells.size());
        for(auto c:cells)scene.instances.push_back({{Kind::part,1,static_cast<std::uint32_t>(scene.instances.size())},1,
            {Vec3{double(c.x),double(c.y),double(c.z)}-center,{0.5,0.5,0.5},a},spec.color,spec.id,a});
    }
    for(auto& i:scene.instances){
        i.visual_health=health;
        i.color=health_color(spec.color,health);
        i.grip_closed=state>=0.5;
        i.electrical_level=state;
        i.motion_level=state;
    }
    return scene;
}
} // namespace cv::render
