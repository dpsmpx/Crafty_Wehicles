#pragma once
#include "render_mesh.h"
namespace cv::render {
enum class SpringStyle {simple,coil};
// Lightweight representation: two end segments plus a central box.
// Coil: a bounded 3D polyline made of instanced thin boxes; no per-frame
// mesh tessellation, but extra instances. Both share the same endpoints.
inline std::optional<Box> link_box(Vec3 a,Vec3 b,double radius){
    const auto d=b-a;const auto length=norm(d);
    if(!finite(a)||!finite(b)||!std::isfinite(radius)||radius<=0||length<1e-7)return std::nullopt;
    const auto z=d/length;
    auto x=cross(std::abs(z.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},z);x=x/norm(x);
    return Box{(a+b)*0.5,{radius,radius,length*0.5},{x,cross(z,x),z}};
}
inline void append_link(Batches& batch,Vec3 a,Vec3 b,double radius,Vec3 color,Material material=Material::legacy){
    if(auto box=link_box(a,b,radius))batch.boxes.push_back(pack(Instance{{},0,*box,color},material));
}
// Lightweight visual-only arcade effects. Reuse existing instanced boxes;
// no particles, persistent state, extra meshes or simulation queries.
// Budget applies to extra effects, never to the original trace/orb marker.
struct PulseEffectBudget {
    static constexpr unsigned maximum=96;
    unsigned remaining=maximum;
    bool take(unsigned count){if(count>remaining)return false;remaining-=count;return true;}
};
inline void append_pulse_trace(Batches& out,const physics::PulseTrace& trace,PulseEffectBudget& budget,bool hide_beam=false){
    if(!finite(trace.start)||!finite(trace.end)||!std::isfinite(trace.life)||trace.life<=0)return;
    const double fade=std::clamp(trace.life/0.12,0.0,1.0);
    const Vec3 tint=trace.blocked?Vec3{1,0.65,0.2}:Vec3{0.6,0.35,1};
    if(!hide_beam)append_link(out,trace.start,trace.end,0.025*(0.5+0.5*fade),tint*(0.6+0.4*fade));
    if(!trace.blocked||!budget.take(3))return;
    // A compact three-axis burst at the actual resolved contact, including
    // terrain and static obstacles. Expands and dims as the trace expires.
    const double radius=0.09+0.19*(1-fade);
    const double thickness=0.012+0.012*fade;
    const auto color=Vec3{1,0.78,0.3}*(0.5+0.5*fade);
    for(const Vec3 axis:std::array<Vec3,3>{{{1,0,0},{0,1,0},{0,0,1}}})
        append_link(out,trace.end-axis*radius,trace.end+axis*radius,thickness,color);
}
inline void append_pulse_orb(Batches& out,const physics::PulseOrb& orb,double alpha,PulseEffectBudget& budget){
    if(!finite(orb.previous)||!finite(orb.position)||!finite(orb.direction)||!std::isfinite(alpha)||!std::isfinite(orb.remaining)||orb.remaining<=0)return;
    const double length=norm(orb.direction);
    if(std::abs(length-1)>1e-6)return;
    const auto center=orb.previous+(orb.position-orb.previous)*std::clamp(alpha,0.0,1.0);
    append_link(out,center-orb.direction*0.18,center+orb.direction*0.18,0.12,{0.6,0.35,1});
    if(!budget.take(2))return;
    // Bright core and a short fading tail, not a trajectory forecast.
    append_link(out,center-orb.direction*0.10,center+orb.direction*0.21,0.07,{0.86,0.75,1});
    append_link(out,center-orb.direction*0.48,center-orb.direction*0.18,0.045,{0.38,0.24,0.75});
}
inline void append_pulse_effects(Batches& out,const Vehicle& vehicle,double alpha,PulseEffectBudget& budget,bool hide_beam=false){
    // Latest resolved events first within each vehicle. Stable iteration
    // order makes budget exhaustion deterministic for a captured frame.
    for(auto it=vehicle.pulse_traces().rbegin();it!=vehicle.pulse_traces().rend();++it)append_pulse_trace(out,*it,budget,hide_beam);
    for(const auto& orb:vehicle.pulse_orbs())append_pulse_orb(out,orb,alpha,budget);
}
// Use the shared cylinder for round mechanical links; preserve exact
// endpoint positions, with the length along the primitive's local Y.
inline void append_round_link(Batches& batch,Vec3 a,Vec3 b,double radius,Vec3 color,Material material){
    if(auto box=link_box(a,b,radius)){
        const auto axes=box->axes;
        box->axes={axes[1],axes[2],axes[0]};
        box->half={radius,box->half.z,radius};
        box->kind=ShapeKind::prism24;
        batch.cylinders.push_back(pack(Instance{{},0,*box,color},material));
    }
}
// Editor-only connection symbols use the original picking box and tint.
// No physics, archive or LAN metadata is added for these markers.
inline void append_editor_node(Batches& out,Vec3 center,std::optional<Vec3> normal,Vec3 color){
    if(normal){
        // Two concentric, stepped cylinders facing away from the part.
        append_round_link(out,center-*normal*0.025,center+*normal*0.025,0.095,color,Material::metal);
        append_round_link(out,center+*normal*0.025,center+*normal*0.095,0.055,color,Material::painted);
    }else{
        // Three intersecting round pins identify the free 3-axis node.
        for(const Vec3 axis:std::array<Vec3,3>{{{1,0,0},{0,1,0},{0,0,1}}})
            append_round_link(out,center-axis*0.09,center+axis*0.09,0.045,color,Material::metal);
    }
}
inline void append_editor_flex(Batches& out,const Instance& i,frame::FlexKind kind){
    const auto& shape=i.shape;
    const auto delta=shape.axes[2]*shape.half.z;
    const auto a=shape.center-delta,b=shape.center+delta,d=b-a;
    const auto at=[&](double t){return a+d*t;};
    // Respect both cross-section axes, even for narrow custom links.
    const auto r=std::min({shape.half.x,shape.half.y,shape.half.z*0.35});
    if(!std::isfinite(r)||r<=0||!finite(a)||!finite(b))return;
    if(kind==frame::FlexKind::rope){
        append_round_link(out,a,b,r,i.color,Material::cable);
    }else if(kind==frame::FlexKind::damper){
        // Rod and end cap extend into the housing, rather than sharing
        // exactly coincident cap planes at the two joins.
        append_round_link(out,a,at(0.20),r*0.45,i.color,Material::metal);
        append_round_link(out,at(0.18),at(0.64),r,i.color,Material::painted);
        append_round_link(out,at(0.62),b,r*0.40,i.color,Material::metal);
    }else{
        append_round_link(out,a,at(0.12),r*0.38,i.color,Material::metal);
        append_round_link(out,at(0.88),b,r*0.38,i.color,Material::metal);
        // Three turns, four segments each. The editor symbol is bounded
        // to fourteen instances independent of link length.
        const std::array<Vec3,4> ring{shape.axes[0],shape.axes[1],shape.axes[0]*(-1),shape.axes[1]*(-1)};
        auto previous=at(0.12);
        for(unsigned k=1;k<=12;++k){
            const double t=double(k)/12;
            const auto point=at(0.12+0.76*t)+ring[k%4]*(r*0.65*std::min({1.0,t*4,(1-t)*4}));
            append_link(out,previous,point,r*0.19,i.color,Material::metal);
            previous=point;
        }
    }
}
// Extra gallery entries in the same order as the JNI catalog extension.
struct GalleryEntry {std::string_view id,name,dimensions;};
inline constexpr std::array<GalleryEntry,6> gallery_hybrid{{
    {"gallery_beam","Beam","0.36 x 0.36 x 2"},
    {"gallery_free_node","Free node","0.2 x 0.2 x 0.2"},
    {"gallery_port_node","Port node","0.2 x 0.2 x 0.2"},
    {"gallery_rope","Rope","0.16 x 0.16 x 2"},
    {"gallery_spring","Spring","0.24 x 0.24 x 2"},
    {"gallery_damper","Damper","0.24 x 0.24 x 2"}
}};
inline constexpr std::size_t gallery_count=domain::specs.size()+gallery_hybrid.size();
inline std::optional<Batches> gallery_models(std::size_t index,unsigned orientation,double health,double state,bool detailed){
    if(index>=gallery_count||orientation>=domain::bases.size()||!std::isfinite(health)||health<0||health>1||
       !std::isfinite(state)||state<-1||state>1)return std::nullopt;
    if(index<domain::specs.size()){
        auto scene=gallery_scene(index,orientation,health,state);
        if(!scene)return std::nullopt;
        auto out=batches(*scene,0,detailed);
        out.box_lod.clear();
        return out;
    }
    const auto kind=index-domain::specs.size();
    const auto a=part_visual_axes(orientation);
    const Vec3 tint=health_color({0.65,0.70,0.74},health);
    const Vec3 node_color=health_color({0.12,0.82,0.92},health);
    Batches out;
    if(kind==1||kind==2){
        if(detailed)append_editor_node(out,{},kind==2?std::optional<Vec3>{a[2]}:std::nullopt,node_color);
        else out.boxes.push_back(pack(Instance{{Kind::prop,1,0},0,{{0,0,0},{0.10,0.10,0.10}},node_color}));
    }else{
        const double radius=kind==0?0.18:kind==3?0.08:0.12;
        Instance i{{kind==0?Kind::beam:Kind::flex,1,0},0,{{0,0,0},{radius,radius,1},a},tint};
        i.visual_health=health;
        if(!detailed)out.boxes.push_back(pack(i));
        else if(kind==0)detailed_frame_beam(out,i);
        else append_editor_flex(out,i,kind==3?frame::FlexKind::rope:kind==4?frame::FlexKind::spring:frame::FlexKind::damper);
    }
    if(detailed)for(auto* group:{&out.boxes,&out.cylinders})for(auto& p:*group)shade_damaged(p,health);
    return out;
}
// Readback conversion for the gallery's paired evidence image.
inline constexpr int gallery_capture_limit=512;
inline int gallery_capture_side(int width,int height){
    return width>0&&height>0?std::min({width,height,gallery_capture_limit}):0;
}
inline bool gallery_argb(const std::vector<std::uint8_t>& rgba,int side,std::vector<std::uint32_t>& out){
    if(side<=0||side>gallery_capture_limit||rgba.size()!=std::size_t(side)*side*4)return false;
    out.resize(std::size_t(side)*side);
    for(int y=0;y<side;++y)for(int x=0;x<side;++x){
        const auto src=std::size_t((side-1-y)*side+x)*4;
        out[std::size_t(y)*side+x]=0xff000000u|(std::uint32_t(rgba[src])<<16)|
            (std::uint32_t(rgba[src+1])<<8)|std::uint32_t(rgba[src+2]);
    }
    return true;
}
inline double gallery_extent(std::size_t index){
    if(index>=gallery_count)return 0;
    if(index>=domain::specs.size())return 2.1;
    const auto& s=domain::specs[index].size;
    return std::sqrt(double(s.x*s.x+s.y*s.y+s.z*s.z));
}
// The coil samples depend only on tessellation, not the spring pose.
inline constexpr unsigned coil_turns=6,coil_steps=coil_turns*8;
struct CoilSample {double t,cosine,sine,taper;};
inline const std::array<CoilSample,coil_steps+1>& coil_samples(){
    static const auto samples=[]{
        std::array<CoilSample,coil_steps+1> result{};
        for(unsigned i=0;i<=coil_steps;++i){
            const double t=double(i)/coil_steps,angle=2*std::acos(-1.0)*coil_turns*t;
            result[i]={t,std::cos(angle),std::sin(angle),std::min({1.0,t*8,(1-t)*8})};
        }
        return result;
    }();
    return samples;
}
// Compatibility mount for existing blueprints, not an authored suspension.
// Route the strut outside the tire slab; the only axial pin ends at the hub face.
// Use the actual steered wheel axis (unchanged by spin), not world X.
struct WheelMountPath {Vec3 attachment,tower,knuckle,face;};
inline std::optional<WheelMountPath> wheel_mount_path(const WheelMountVisual& wheel,const Box& tire){
    if(!finite(wheel.attachment)||!finite(wheel.hub)||!finite(tire.axes[1])||
       !finite(tire.half)||tire.half.x<=0||tire.half.y<=0||tire.half.z<=0)return std::nullopt;
    const auto length=norm(tire.axes[1]);
    if(std::abs(length-1)>1e-4)return std::nullopt;
    const auto axle=tire.axes[1]/length;
    const auto offset=wheel.attachment-wheel.hub;
    const double axial=dot(offset,axle);
    const auto radial=offset-axle*axial;
    const double radius=std::max(tire.half.x,tire.half.z);
    const double width=tire.half.y;
    // A mounting face inside the inflated tire envelope cannot be connected
    // honestly by this compatibility route. Do not draw a pipe through it.
    if(std::abs(axial)<width+0.065&&norm(radial)<radius+0.065)return std::nullopt;
    const auto side=axle*(axial<0?-1.0:1.0);
    const auto knuckle=wheel.hub+side*(width+0.14);
    return WheelMountPath{wheel.attachment,knuckle+radial,knuckle,wheel.hub+side*width};
}
inline void append_wheel_mount(Batches& out,const WheelMountVisual& wheel,const Box& tire,bool detailed){
    const auto path=wheel_mount_path(wheel,tire);
    if(!path)return;
    const auto link=[&](Vec3 a,Vec3 b,double radius,Vec3 color){
        if(detailed)append_round_link(out,a,b,radius,color,Material::metal);
        else append_link(out,a,b,radius,color);
    };
    // Short, nearly rigid hub installations only need an axial pin, not
    // a duplicate telescopic strut. This uses geometry already in WMS1.
    const auto axial=std::abs(dot(wheel.attachment-wheel.hub,tire.axes[1]));
    if(norm(wheel.mount-wheel.hub)<=0.13&&axial>=tire.half.y+0.065){
        link(path->attachment,path->face,0.075,{0.48,0.51,0.55});
        return;
    }
    link(path->attachment,path->tower,0.06,{0.38,0.42,0.46});
    link(path->tower,path->knuckle,0.045,{0.65,0.68,0.71});
    link(path->tower,path->tower+(path->knuckle-path->tower)*0.58,0.09,{0.32,0.36,0.40});
    link(path->knuckle,path->face,0.075,{0.48,0.51,0.55});
}
inline void scene_batches_into(Batches& out,const Scene& scene,SpringStyle style=SpringStyle::simple,bool detailed=false,std::optional<Key> hidden={}){
    // Mechanical ends and ropes are cylinders in Detailed mode, while
    // only coil segments remain boxes. Reserve the actual primitive types.
    const auto springs=scene.springs.size();
    const auto ropes=scene.ropes.size();
    const bool coil=style==SpringStyle::coil;
    const auto wheel_links=scene.wheel_mounts.size()*4;
    const auto extra_boxes=detailed?(coil?springs*coil_steps:0):ropes+springs*(coil?coil_steps+2:3)+wheel_links;
    const auto extra_cylinders=detailed?ropes+scene.actuator_rods.size()+springs*(coil?2:3)+wheel_links:0;
    batches_into(out,scene,extra_boxes+scene.track_links.size(),detailed,extra_cylinders,hidden);
    for(const auto& link:scene.track_links)
        out.boxes.push_back(pack(Instance{{},0,link,{0.11,0.12,0.13}},Material::metal));
    const auto key_less=[](const Instance& a,const Instance& b){return a.key<b.key;};
    const bool sorted=std::is_sorted(scene.instances.begin(),scene.instances.end(),key_less);
    for(const auto& wheel:scene.wheel_mounts){
        const auto found=sorted?std::lower_bound(scene.instances.begin(),scene.instances.end(),wheel.key,
            [](const Instance& i,const Key& key){return i.key<key;}):
            std::find_if(scene.instances.begin(),scene.instances.end(),[&](const Instance& i){return i.key==wheel.key;});
        if(found!=scene.instances.end()&&found->key==wheel.key&&found->key.kind==Kind::wheel)
            append_wheel_mount(out,wheel,found->shape,detailed);
    }
    for(const auto& r:scene.ropes){
        if(detailed)append_round_link(out,r.a,r.b,0.025,{0.35,0.28,0.16},Material::cable);
        else append_link(out,r.a,r.b,0.025,{0.35,0.28,0.16});
    }
    if(detailed)for(const auto& rod:scene.actuator_rods)
        append_round_link(out,rod.a,rod.b,0.085,{0.70,0.73,0.75},Material::metal);
    for(const auto& s:scene.springs){
        const auto d=s.b-s.a;const auto length=norm(d);
        if(length<1e-7)continue;
        const auto axis=d/length;
        auto x=cross(std::abs(axis.y)<0.95?Vec3{0,1,0}:Vec3{1,0,0},axis);x=x/norm(x);
        const auto y=cross(axis,x);
        const auto start=s.a+d*0.1,end=s.a+d*0.9;
        const auto mechanical_link=[&](Vec3 a,Vec3 b,double radius,Vec3 color){
            if(detailed)append_round_link(out,a,b,radius,color,Material::metal);
            else append_link(out,a,b,radius,color);
        };
        mechanical_link(s.a,start,0.025,{0.55,0.57,0.6});
        mechanical_link(end,s.b,0.025,{0.55,0.57,0.6});
        if(style==SpringStyle::simple){
            mechanical_link(start,end,0.075,{0.65,0.66,0.7});
            continue;
        }
        const double radius=std::min(0.13,length*0.15);
        const auto span=end-start;
        const auto& samples=coil_samples();
        const auto point=[&](const CoilSample& s){
            return start+span*s.t+(x*s.cosine+y*s.sine)*(radius*s.taper);
        };
        auto previous=point(samples.front());
        for(unsigned i=1;i<=coil_steps;++i){
            const auto next=point(samples[i]);
            // Keep the 48 low-cost box segments rather than expanding
            // each coil segment into a 96-triangle cylinder.
            append_link(out,previous,next,0.018,{0.65,0.66,0.7},detailed?Material::metal:Material::legacy);
            previous=next;
        }
    }
}
inline Batches scene_batches(const Scene& scene,SpringStyle style=SpringStyle::simple,bool detailed=false){
    Batches out;scene_batches_into(out,scene,style,detailed);return out;
}
} // namespace cv::render
