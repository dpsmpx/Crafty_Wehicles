#pragma once
#include "collision.h"
#include "actuator_joint.h"
#include <chrono>
namespace cv::physics {
using BodyId=std::uint32_t;
struct Pin {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double max_impulse=1e6;
    bool broken=false;
    Vec3 accumulated{};
};
struct Rope {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double length{},max_impulse{},tension_impulse{};
    bool broken=false;
    double max_force{},break_force{}; // zero denotes legacy impulse limit
};
struct Spring {
    BodyId a{},b{};
    Vec3 local_a{},local_b{};
    double rest{},stiffness{},damping{},max_force{},break_force{};
    double impulse{},force{};
    bool broken=false;
};
struct JointBinding {
    bool actuator{};
    std::size_t index{};
    BodyId a{},b{};
    bool broken{};
};
struct WorldMerge {std::map<BodyId,BodyId> ids;std::size_t pin{},actuator{},rope{},spring{};};
struct FlexBinding {bool rope{};std::size_t index{};BodyId a{},b{};};
struct Impact {BodyId a{},b{};Vec3 point{};double speed{},impulse{};double severity()const{return std::max(0.0,speed-4)*impulse;}};
struct PlatformMotion {Vec3 travel{};double period{};};
inline bool valid_motion(const PlatformMotion& m){
    return finite(m.travel)&&std::isfinite(m.period)&&m.period>=2&&m.period<=120&&norm(m.travel)>=0.1&&norm(m.travel)<=30&&norm(m.travel)*std::acos(-1.0)/m.period<=2;
}
struct WorldReport {std::size_t broad_pairs{},box_tests{},contacts{},broken_pins{},broken_actuators{},broken_ropes{},broken_springs{};double max_depth{},normal_impulse{};std::map<BodyId,StepReport> ground_reports;std::vector<Impact> impacts;std::size_t sleeping{},skipped_integrations{},sweep_tests{},ccd_contacts{},sweep_broad_checks{},static_sleeping{},solver_passes{},sleeping_groups{},group_sleeping{},group_wakes{},angular_ccd{},angular_probes{},angular_exhausted{},shape_aabb_checks{},swept_shape_checks{},static_cache_hits{},static_cache_misses{},index_rebuilds{},index_refits{},swept_index_builds{};double integrate_ms{},ccd_ms{},contacts_ms{},solve_ms{},total_ms{};};
// Tick-local collision proxy: an already predicted wheel side hit against
// a static, prescribed-motion or unlinked dynamic obstacle.
// The wheel is rigidly carried for this CCD pass,
// not inserted into the chassis mass or ordinary collision geometry.
struct WheelSideSweep {BodyId owner{},obstacle{};Box initial;};
// Reference world with stable numeric IDs, sweep-and-prune on body AABBs,
// compound-cell SAT, bounded per-pair contacts and a bilateral point joint.
class World {
    std::map<BodyId,Body> bodies_;
    std::map<BodyId,Box> obstacles_;
    std::set<BodyId> tree_obstacles_;
    std::set<BodyId> rock_objects_;
    std::map<BodyId,Aabb> static_bounds_;
    struct CachedIndex {BoxIndex index;unsigned age{};};
    std::map<BodyId,CachedIndex> shape_indices_;
    std::map<BodyId,Vec3> kinematic_velocity_;
    struct Path {Vec3 start;PlatformMotion motion;double phase{};};
    std::map<BodyId,Path> paths_;
    std::vector<Pin> pins_;
    std::vector<Actuator> actuators_;
    std::vector<Rope> ropes_;
    std::vector<Spring> springs_;
    std::vector<ContactConstraint> contacts_;
    CollisionMaterial material_{};
    bool sleep_enabled_=true,ccd_enabled_=true,angular_ccd_enabled_=true,shape_index_enabled_=true,static_cache_enabled_=true;
    using Stack=std::map<BodyId,BodyId>; // child -> support; 0 = ground/static
    std::vector<Stack> sleeping_stacks_;
    std::map<Stack,double> stack_quiet_;
    // Restrict group sleep to fully supported, almost upright single boxes.
    bool stack_support(BodyId upper,BodyId lower)const{
        const auto* u=body(upper);const auto* l=body(lower);
        if(!u||!l||u->local_cells().size()!=1||l->local_cells().size()!=1||
           u->shape_kind()!=ShapeKind::box||l->shape_kind()!=ShapeKind::box)return false;
        const auto a=collider(*u).boxes.front(),b=collider(*l).boxes.front();
        if(a.center.y<=b.center.y||a.axes[1].y<0.9999||b.axes[1].y<0.9999)return false;
        const auto bottom=a.center-a.axes[1]*a.half.y,top=b.center+b.axes[1]*b.half.y;
        for(double x:{-1.0,1.0})for(double z:{-1.0,1.0}){
            const auto p=bottom+a.axes[0]*(x*a.half.x)+a.axes[2]*(z*a.half.z)-top;
            if(std::abs(dot(p,b.axes[1]))>0.025||std::abs(dot(p,b.axes[0]))>b.half.x-0.01||
               std::abs(dot(p,b.axes[2]))>b.half.z-0.01)return false;
        }
        return true;
    }
    bool valid_stack(const Stack& group,const Ground& ground,const std::set<BodyId>& linked)const{
        unsigned roots=0;
        for(const auto& [id,parent]:group){
            const auto* b=body(id);
            if(!b||linked.contains(id)||!b->quiet())return false;
            if(parent){
                if(!group.contains(parent)||!stack_support(id,parent))return false;
            }else{
                ++roots;if(!b->flat_support(ground)&&!static_support(*b))return false;
            }
        }
        return roots==1&&group.size()>=2;
    }
    // Only fully supported, nearly upright, single boxes can sleep on a
    // stationary box. Never treat a stopped kinematic platform as static.
    bool static_support(const Body& body)const{
        if(body.local_cells().size()!=1||body.shape_kind()!=ShapeKind::box||obstacles_.empty())return false;
        const auto shape=collider(body).boxes.front();
        if(std::abs(shape.axes[1].y-1)>1e-5)return false;
        for(const auto& [id,base]:obstacles_){
            if(kinematic_velocity_.contains(id)||base.kind!=ShapeKind::box||std::abs(base.axes[1].y-1)>1e-5)continue;
            const auto bottom=shape.center-shape.axes[1]*shape.half.y;
            const auto top=base.center+base.axes[1]*base.half.y;
            bool inside=true;
            for(double x:{-1.0,1.0})for(double z:{-1.0,1.0}){
                const auto p=bottom+shape.axes[0]*(x*shape.half.x)+shape.axes[2]*(z*shape.half.z)-top;
                if(p.y< -0.008||p.y>0.004||std::abs(dot(p,base.axes[0]))>base.half.x-0.005||
                   std::abs(dot(p,base.axes[2]))>base.half.z-0.005)inside=false;
            }
            if(inside)return true;
        }
        return false;
    }
    bool excluded(BodyId a,BodyId b)const{
        for(const auto& p:pins_)if(!p.broken&&((p.a==a&&p.b==b)||(p.a==b&&p.b==a)))return true;
        for(const auto& j:actuators_)if(!j.broken&&((j.a==a&&j.b==b)||(j.a==b&&j.b==a)))return true;
        return false;
    }
    // Implicit compliant distance constraint. The impulse accumulator is
    // reset per tick, not per solver iteration. Both compression and tension
    // are supported; damping works on relative anchor velocity.
    static void solve_spring(Spring& s,Body& a,Body* b,double dt){
        if(s.broken)return;
        const auto pa=a.point_from_local(s.local_a),pb=b?b->point_from_local(s.local_b):s.local_b;
        const auto delta=pb-pa;const double distance=norm(delta);
        if(distance<1e-8)return;
        const auto n=delta/distance;
        const double inv=a.point_inverse_mass(pa,n)+(b?b->point_inverse_mass(pb,n):0);
        const double velocity=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),n);
        const double scale=s.damping+dt*s.stiffness;
        if(scale<=0||inv<=1e-12)return;
        const double gamma=1/(dt*scale);
        const double bias=(distance-s.rest)*s.stiffness/scale;
        const double desired=s.impulse+(velocity+bias-gamma*s.impulse)/(inv+gamma);
        if(std::abs(desired)/dt>s.break_force){s.broken=true;s.force=0;return;}
        const double next=std::clamp(desired,-s.max_force*dt,s.max_force*dt);
        const auto j=n*(next-s.impulse);
        s.impulse=next;s.force=next/dt;
        a.add_impulse(j,pa);if(b)b->add_impulse(j*(-1),pb);
    }
    static void solve_rope(Rope& rope,Body& a,Body* b,double dt){
        if(rope.broken)return;
        const auto pa=a.point_from_local(rope.local_a),pb=b?b->point_from_local(rope.local_b):rope.local_b;
        const auto delta=pb-pa;
        const double distance=norm(delta);
        if(distance<1e-8)return;
        const auto axis=delta/distance;
        const double k=a.point_inverse_mass(pa,axis)+(b?b->point_inverse_mass(pb,axis):0);
        if(k<=1e-12)return;
        const double separation=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),axis);
        // No compression. Allow the remaining slack to be used during dt;
        // correct excess length gradually without a hard position teleport.
        const double gap=distance-rope.length;
        const double allowed=gap>0?-std::min(3.0,0.2*gap/dt):-gap/dt;
        const double desired=std::max(0.0,rope.tension_impulse+(separation-allowed)/k);
        const double threshold=rope.break_force>0?rope.break_force*dt:rope.max_impulse;
        if(desired>threshold){rope.broken=true;return;}
        const double next=rope.max_force>0?std::min(desired,rope.max_force*dt):desired;
        const auto impulse=axis*(next-rope.tension_impulse);
        rope.tension_impulse=next;
        a.add_impulse(impulse,pa);
        if(b)b->add_impulse(impulse*(-1),pb);
    }
    static void solve_pin(Pin& pin,Body& a,Body* b,double dt){
        if(pin.broken)return;
        const auto pa=a.point_from_local(pin.local_a),pb=b?b->point_from_local(pin.local_b):pin.local_b;
        const auto error=pb-pa;
        for(auto axis:std::array<Vec3,3>{{{1,0,0},{0,1,0},{0,0,1}}}){
            const double k=a.point_inverse_mass(pa,axis)+(b?b->point_inverse_mass(pb,axis):0);
            if(k<=1e-12)continue;
            const double relative=dot((b?b->point_velocity(pb):Vec3{})-a.point_velocity(pa),axis);
            const double bias=std::clamp(dot(error,axis)*0.15/dt,-3.0,3.0);
            const auto j=axis*(-(relative+bias)/k);
            const auto next=pin.accumulated+j;
            if(norm(next)>pin.max_impulse){pin.broken=true;return;}
            pin.accumulated=next;
            a.add_impulse(j*(-1),pa);if(b)b->add_impulse(j,pb);
        }
    }
public:
    // Append a fresh vehicle while retaining every constraint index.
    std::optional<WorldMerge> absorb(World&& source){
        if(this==&source||source.bodies_.empty()||!source.obstacles_.empty()||
           bodies_.size()+source.bodies_.size()>64||pins_.size()+source.pins_.size()>128||
           actuators_.size()+source.actuators_.size()>128||ropes_.size()+source.ropes_.size()>256||
           springs_.size()+source.springs_.size()>256)return std::nullopt;
        WorldMerge m;m.pin=pins_.size();m.actuator=actuators_.size();m.rope=ropes_.size();m.spring=springs_.size();
        BodyId next=1;
        for(const auto& [id,b]:source.bodies_){
            (void)b;while(next<1000&&!id_available(next))++next;
            if(next>=1000)return std::nullopt;
            m.ids.emplace(id,next++);
        }
        // Reject intersecting spawns before mutating the shared world.
        for(const auto& [id,b]:source.bodies_){
            (void)id;const auto incoming=collider(b);
            for(const auto& [other,p]:bodies_){
                (void)other;const auto existing=collider(p);
                if(!overlaps(incoming.bounds,existing.bounds))continue;
                for(const auto& a:incoming.boxes)for(const auto& z:existing.boxes)
                    if(auto hit=intersect(a,z);hit&&hit->depth>0.02)return std::nullopt;
            }
            for(const auto& [other,p]:obstacles_){
                (void)other;if(!overlaps(incoming.bounds,bounds(p)))continue;
                for(const auto& a:incoming.boxes)if(auto hit=intersect(a,p);hit&&hit->depth>0.02)return std::nullopt;
            }
        }
        const auto append=[&](auto& target,auto& joints){
            for(auto& j:joints){j.a=m.ids.at(j.a);if(j.b)j.b=m.ids.at(j.b);target.push_back(std::move(j));}
        };
        pins_.reserve(pins_.size()+source.pins_.size());actuators_.reserve(actuators_.size()+source.actuators_.size());
        ropes_.reserve(ropes_.size()+source.ropes_.size());springs_.reserve(springs_.size()+source.springs_.size());
        contacts_.clear();source.contacts_.clear();
        while(!source.bodies_.empty()){
            auto n=source.bodies_.extract(source.bodies_.begin());
            const auto old=n.key();n.key()=m.ids.at(old);
            if(source.rock_objects_.erase(old))rock_objects_.insert(n.key());
            bodies_.insert(std::move(n));
        }
        append(pins_,source.pins_);append(actuators_,source.actuators_);append(ropes_,source.ropes_);append(springs_,source.springs_);
        return m;
    }
    bool remove_bodies(const std::set<BodyId>& ids){
        if(ids.empty())return false;
        for(auto id:ids)if(!bodies_.contains(id))return false;
        const auto release=[&](auto& joints){for(auto& j:joints)if(ids.contains(j.a)||ids.contains(j.b))j.broken=true;};
        release(pins_);release(actuators_);release(ropes_);release(springs_);
        contacts_.clear();
        // Keep sleeping islands until step() can revalidate and wake all
        // surviving members of a removed support. Unaffected islands stay asleep.
        for(auto it=stack_quiet_.begin();it!=stack_quiet_.end();){
            const bool affected=std::any_of(it->first.begin(),it->first.end(),[&](const auto& member){
                return ids.contains(member.first)||ids.contains(member.second);
            });
            if(affected)it=stack_quiet_.erase(it);else ++it;
        }
        for(auto id:ids){bodies_.erase(id);shape_indices_.erase(id);rock_objects_.erase(id);}
        return true;
    }
    bool add_body(BodyId id,Body body){
        if(!id||bodies_.size()>=64||obstacles_.contains(id)||body.local_cells().empty()||body.inverse_mass()<=0)return false;
        return bodies_.emplace(id,std::move(body)).second;
    }
    bool add_obstacle(BodyId id,Vec3 center,Vec3 half,Quat orientation={}){
        if(!id||obstacles_.size()>=256||bodies_.contains(id))return false;
        auto box=make_box(center,half,orientation);
        if(!box||!obstacles_.emplace(id,*box).second)return false;
        static_bounds_.erase(id);
        for(auto& [key,b]:bodies_){(void)key;b.wake();}return true;
    }
    bool add_static_cylinder(BodyId id,Vec3 center,double radius,double half_height,Quat orientation={}){
        if(!id||obstacles_.size()>=256||bodies_.contains(id))return false;
        auto shape=make_cylinder(center,radius,half_height,orientation);
        if(!shape||!obstacles_.emplace(id,*shape).second)return false;
        static_bounds_.erase(id);
        for(auto& [key,b]:bodies_){(void)key;b.wake();}return true;
    }
    bool add_tree_obstacle(BodyId id,Vec3 center,double radius,double half_height){
        if(!add_static_cylinder(id,center,radius,half_height))return false;
        tree_obstacles_.insert(id);return true;
    }
    bool tree_obstacle(BodyId id)const{return tree_obstacles_.contains(id);}
    bool mark_rock(BodyId id){
        auto b=bodies_.find(id);auto o=obstacles_.find(id);
        if((b==bodies_.end()||b->second.shape_kind()!=ShapeKind::prism24||
            b->second.local_cells().size()!=1)&&(o==obstacles_.end()||o->second.kind!=ShapeKind::prism24||tree_obstacle(id)))return false;
        rock_objects_.insert(id);return true;
    }
    bool rock_object(BodyId id)const{return rock_objects_.contains(id);}
    bool add_static_rock(BodyId id,Vec3 center,double radius,double half_height,Quat orientation={}){
        if(!add_static_cylinder(id,center,radius,half_height,orientation))return false;
        return mark_rock(id);
    }
    // Prescribed, bounded translation; no dynamic reaction or rotation.
    bool add_kinematic_box(BodyId id,Vec3 center,Vec3 half,Vec3 velocity,Quat orientation={}){
        if(!finite(velocity)||norm(velocity)>3||!add_obstacle(id,center,half,orientation))return false;
        kinematic_velocity_.emplace(id,velocity);return true;
    }
    bool add_platform(BodyId id,Vec3 center,Vec3 half,Quat orientation,PlatformMotion motion){
        if(paths_.size()>=16||!valid_motion(motion)||!add_kinematic_box(id,center,half,{},orientation))return false;
        paths_.emplace(id,Path{center,motion,0});return true;
    }
    bool moving_platform(BodyId id)const{return kinematic_velocity_.contains(id);}
    // Full prescribed translation envelope, independent of the current phase.
    std::optional<Aabb> platform_path_bounds(BodyId id)const{
        const auto it=paths_.find(id);
        if(it==paths_.end())return std::nullopt;
        auto box=obstacles_.at(id);box.center=it->second.start;
        const auto initial=bounds(box);
        box.center=box.center+it->second.motion.travel;
        return unite(initial,bounds(box));
    }
    bool set_kinematic_velocity(BodyId id,Vec3 velocity){
        auto it=kinematic_velocity_.find(id);
        if(it==kinematic_velocity_.end()||paths_.contains(id)||!finite(velocity)||norm(velocity)>3)return false;
        it->second=velocity;return true;
    }
    std::optional<Vec3> kinematic_velocity(BodyId id)const{
        auto it=kinematic_velocity_.find(id);
        if(it==kinematic_velocity_.end())return std::nullopt;
        return it->second;
    }
    bool remove_obstacle(BodyId id){
        if(!obstacles_.erase(id))return false;
        tree_obstacles_.erase(id);rock_objects_.erase(id);
        static_bounds_.erase(id);kinematic_velocity_.erase(id);paths_.erase(id);contacts_.clear();
        for(auto& [key,b]:bodies_){(void)key;b.wake();}
        return true;
    }
    Body* body(BodyId id){auto it=bodies_.find(id);return it==bodies_.end()?nullptr:&it->second;}
    const Body* body(BodyId id)const{auto it=bodies_.find(id);return it==bodies_.end()?nullptr:&it->second;}
    // Replacement retains the old ID for exactly one fragment. Joint indices
    // are stable. Explicit endpoint bindings refer to the original part ports.
    // Unidentified external links are released rather than guessed.
    bool replace_body(BodyId old,std::vector<std::pair<BodyId,Body>> pieces,const std::vector<JointBinding>& bindings,const std::vector<FlexBinding>& flexible={}){
        auto* source=body(old);
        if(!source||pieces.empty()||bodies_.size()-1+pieces.size()>64)return false;
        std::set<BodyId> ids;
        for(const auto& [id,p]:pieces)
            if(!id||!ids.insert(id).second||(id!=old&&!id_available(id))||p.local_cells().empty()||p.inverse_mass()<=0)return false;
        if(!ids.contains(old))return false;
        std::map<std::pair<bool,std::size_t>,JointBinding> mapping;
        for(const auto& j:bindings){
            if(j.index>=(j.actuator?actuators_.size():pins_.size())||!mapping.emplace(std::pair{j.actuator,j.index},j).second)return false;
            BodyId a=j.actuator?actuators_[j.index].a:pins_[j.index].a,b=j.actuator?actuators_[j.index].b:pins_[j.index].b;
            if(a!=old&&b!=old)return false;
            if((a==old?!ids.contains(j.a):a!=j.a)||(b==old?!ids.contains(j.b):b!=j.b))return false;
        }
        std::map<std::pair<bool,std::size_t>,FlexBinding> flex_mapping;
        for(const auto& j:flexible){
            if(j.index>=(j.rope?ropes_.size():springs_.size())||!flex_mapping.emplace(std::pair{j.rope,j.index},j).second)return false;
            const BodyId a=j.rope?ropes_[j.index].a:springs_[j.index].a,b=j.rope?ropes_[j.index].b:springs_[j.index].b;
            if(a!=old&&b!=old)return false;
            if((a==old?!ids.contains(j.a):a!=j.a)||(b==old?!ids.contains(j.b):b!=j.b))return false;
        }
        // Copy only persistent topology; contact constraints contain raw pointers.
        auto next_pins=pins_;
        auto next_actuators=actuators_;
        auto next_ropes=ropes_;
        auto next_springs=springs_;
        const auto target=[&](BodyId id)->const Body&{for(const auto& [key,p]:pieces)if(key==id)return p;return bodies_.at(id);};
        const auto remap=[&](auto& joint,bool actuator,std::size_t index){
            if(joint.broken||(joint.a!=old&&joint.b!=old))return;
            auto it=mapping.find({actuator,index});
            if(it==mapping.end()||it->second.broken){joint.broken=true;return;}
            if(joint.a==old){joint.local_a=target(it->second.a).local_point(source->point_from_local(joint.local_a));joint.a=it->second.a;}
            if(joint.b==old){joint.local_b=target(it->second.b).local_point(source->point_from_local(joint.local_b));joint.b=it->second.b;}
            if(joint.a==joint.b)joint.broken=true;
        };
        for(std::size_t i=0;i<next_pins.size();++i)remap(next_pins[i],false,i);
        for(std::size_t i=0;i<next_actuators.size();++i)remap(next_actuators[i],true,i);
        const auto remap_flex=[&](auto& joint,bool rope,std::size_t index){
            if(joint.broken||(joint.a!=old&&joint.b!=old))return;
            auto it=flex_mapping.find({rope,index});
            if(it==flex_mapping.end()){joint.broken=true;return;}
            if(joint.a==old){joint.local_a=target(it->second.a).local_point(source->point_from_local(joint.local_a));joint.a=it->second.a;}
            if(joint.b==old){joint.local_b=target(it->second.b).local_point(source->point_from_local(joint.local_b));joint.b=it->second.b;}
            if(joint.a==joint.b)joint.broken=true;
        };
        for(std::size_t i=0;i<next_ropes.size();++i)remap_flex(next_ropes[i],true,i);
        for(std::size_t i=0;i<next_springs.size();++i)remap_flex(next_springs[i],false,i);
        contacts_.clear();
        for(auto& [id,p]:pieces)bodies_.insert_or_assign(id,std::move(p));
        pins_=std::move(next_pins);actuators_=std::move(next_actuators);ropes_=std::move(next_ropes);springs_=std::move(next_springs);
        return true;
    }
    void enable_shape_index(bool enabled){shape_index_enabled_=enabled;shape_indices_.clear();}
    void enable_static_cache(bool enabled){static_cache_enabled_=enabled;static_bounds_.clear();}
    void enable_angular_ccd(bool enabled){angular_ccd_enabled_=enabled;}
    void enable_sleep(bool enabled){sleep_enabled_=enabled;if(!enabled)for(auto& [id,b]:bodies_){(void)id;b.wake();}}
    void enable_ccd(bool enabled){ccd_enabled_=enabled;}
    bool set_material(CollisionMaterial m){if(!valid(m))return false;material_=m;return true;}
    bool pin(BodyId a,BodyId b,Vec3 world_anchor,double max_impulse=1e6){
        if(a==b||!body(a)||!body(b)||!finite(world_anchor)||!std::isfinite(max_impulse)||max_impulse<=0||pins_.size()>=128||excluded(a,b))return false;
        pins_.push_back({a,b,body(a)->local_point(world_anchor),body(b)->local_point(world_anchor),max_impulse,false,{}});
        return true;
    }
    bool anchor(BodyId a,Vec3 world_anchor,double max_impulse=1e6){
        if(!body(a)||!finite(world_anchor)||!std::isfinite(max_impulse)||max_impulse<=0||pins_.size()>=128)return false;
        pins_.push_back({a,0,body(a)->local_point(world_anchor),world_anchor,max_impulse,false,{}});
        return true;
    }
    bool id_available(BodyId id)const{return id!=0&&!bodies_.contains(id)&&!obstacles_.contains(id);}
    const std::vector<Pin>& pins()const{return pins_;}
    // b == 0 denotes an immovable world anchor, not a physical body.
    std::optional<std::size_t> rope(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double length,double max_impulse=1e6){
        if(!a||a==b||!body(a)||(b&&!body(b))||!finite(pa)||!finite(pb)||!std::isfinite(length)||length<0.05||length>100||!std::isfinite(max_impulse)||max_impulse<=0||ropes_.size()>=256)return std::nullopt;
        ropes_.push_back({a,b,body(a)->local_point(pa),b?body(b)->local_point(pb):pb,length,max_impulse,0,false});
        return ropes_.size()-1;
    }
    std::optional<std::size_t> force_rope(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double length,double max_force,double break_force){
        if(!std::isfinite(max_force)||!std::isfinite(break_force)||max_force<0.01||max_force>1e8||break_force<max_force||break_force>1e9)return std::nullopt;
        auto id=rope(a,b,pa,pb,length);
        if(id){ropes_[*id].max_force=max_force;ropes_[*id].break_force=break_force;}
        return id;
    }
    bool release_rope(std::size_t i){
        if(i>=ropes_.size()||ropes_[i].broken)return false;
        ropes_[i].broken=true;ropes_[i].tension_impulse=0;return true;
    }
    // A caller may reuse only its own released slot. Other references keep
    // stable indices; map/blueprint constraints are never compacted.
    bool rearm_force_rope(std::size_t i,BodyId a,BodyId b,Vec3 pa,Vec3 pb,double length,double max_force,double break_force){
        if(i>=ropes_.size()||!ropes_[i].broken||!a||a==b||!body(a)||(b&&!body(b))||!finite(pa)||!finite(pb)||
           !std::isfinite(length)||length<0.05||length>100||!std::isfinite(max_force)||!std::isfinite(break_force)||max_force<0.01||max_force>1e8||break_force<max_force||break_force>1e9)return false;
        ropes_[i]={a,b,body(a)->local_point(pa),b?body(b)->local_point(pb):pb,length,1e6,0,false,max_force,break_force};
        return true;
    }
    bool set_rope_length(std::size_t i,double length){
        if(i>=ropes_.size()||ropes_[i].broken||!std::isfinite(length)||length<0.05||length>100)return false;
        ropes_[i].length=length;return true;
    }
    const std::vector<Rope>& ropes()const{return ropes_;}
    std::optional<std::size_t> spring(BodyId a,BodyId b,Vec3 pa,Vec3 pb,double rest,double stiffness,double damping,double max_force,double break_force){
        const auto valid=[](double v,double low,double high){return std::isfinite(v)&&v>=low&&v<=high;};
        if(!a||a==b||!body(a)||(b&&!body(b))||!finite(pa)||!finite(pb)||!valid(rest,0.05,100)||!valid(stiffness,0,1e7)||!valid(damping,0,1e6)||stiffness+damping<=0||!valid(max_force,0.01,1e8)||!valid(break_force,0.01,1e9)||springs_.size()>=256)return std::nullopt;
        springs_.push_back({a,b,body(a)->local_point(pa),b?body(b)->local_point(pb):pb,rest,stiffness,damping,max_force,break_force,0,0,false});
        return springs_.size()-1;
    }
    const std::vector<Spring>& springs()const{return springs_;}
    std::optional<std::size_t> actuator(BodyId a,BodyId b,JointKind kind,Vec3 anchor,Vec3 axis,double low,double high,double speed,double force,double break_impulse=1e6){
        if((kind!=JointKind::hinge&&kind!=JointKind::slider)||a==b||!body(a)||!body(b)||excluded(a,b)||actuators_.size()>=128||!finite(anchor)||!finite(axis)||std::abs(norm(axis)-1)>1e-6||!std::isfinite(low)||!std::isfinite(high)||low>0||high<=0||low>=high||!std::isfinite(speed)||speed<=0||!std::isfinite(force)||force<=0||!std::isfinite(break_impulse)||break_impulse<=0)return std::nullopt;
        auto& aa=*body(a);auto& bb=*body(b);
        Actuator j;
        j.a=a;j.b=b;j.kind=kind;j.local_a=aa.local_point(anchor);j.local_b=bb.local_point(anchor);
        j.axis_a=rotate(conjugate(aa.pose().rotation),axis);
        auto side=cross(j.axis_a,std::abs(j.axis_a.y)<0.9?Vec3{0,1,0}:Vec3{1,0,0});
        j.side_a=side/norm(side);j.rest=conjugate(aa.pose().rotation)*bb.pose().rotation;
        j.low=low;j.high=high;j.speed=speed;j.force=force;j.break_impulse=break_impulse;
        actuators_.push_back(j);return actuators_.size()-1;
    }
    // A fixed cargo grip holds all six relative degrees of freedom without
    // changing either pose or mass. Reuse only a released fixed-joint slot.
    std::optional<std::size_t> grip(BodyId a,BodyId b,Vec3 anchor,double break_impulse,std::optional<std::size_t> slot={}){
        if(!a||!b||a==b||!body(a)||!body(b)||excluded(a,b)||!finite(anchor)||!std::isfinite(break_impulse)||break_impulse<=0)return std::nullopt;
        if(slot){
            if(*slot>=actuators_.size()||!actuators_[*slot].broken||actuators_[*slot].kind!=JointKind::fixed)return std::nullopt;
        }else if(actuators_.size()>=128)return std::nullopt;
        const auto& aa=*body(a);const auto& bb=*body(b);
        Actuator j;j.a=a;j.b=b;j.kind=JointKind::fixed;
        j.local_a=aa.local_point(anchor);j.local_b=bb.local_point(anchor);
        j.axis_a={0,0,1};j.side_a={1,0,0};
        j.rest=conjugate(aa.pose().rotation)*bb.pose().rotation;
        j.break_impulse=break_impulse;
        if(slot){actuators_[*slot]=j;return slot;}
        actuators_.push_back(j);return actuators_.size()-1;
    }
    bool release_grip(std::size_t i){
        if(i>=actuators_.size()||actuators_[i].kind!=JointKind::fixed||actuators_[i].broken)return false;
        actuators_[i].broken=true;return true;
    }
    bool grip_strength(std::size_t i,double impulse){
        if(i>=actuators_.size()||actuators_[i].kind!=JointKind::fixed||actuators_[i].broken||!std::isfinite(impulse)||impulse<=0)return false;
        actuators_[i].break_impulse=impulse;return true;
    }
    bool command_actuator(std::size_t i,double target,double power,double work_budget=std::numeric_limits<double>::infinity()){
        if(i>=actuators_.size()||actuators_[i].broken||actuators_[i].kind==JointKind::fixed||!std::isfinite(target)||!std::isfinite(power)||power<0||power>1||std::isnan(work_budget)||work_budget<0)return false;
        auto& j=actuators_[i];j.target=std::clamp(target,j.low,j.high);j.power=power;j.work_budget=work_budget;return true;
    }
    double actuator_position(std::size_t i)const{
        const auto& j=actuators_.at(i);return joint_position(*body(j.a),*body(j.b),j);
    }
    const std::vector<Actuator>& actuators()const{return actuators_;}
    std::size_t body_count()const{return bodies_.size();}
    const std::map<BodyId,Body>& bodies()const{return bodies_;}
    const std::map<BodyId,Box>& obstacles()const{return obstacles_;}
    std::optional<WorldReport> step(double dt,Vec3 gravity={0,-9.81,0},const Ground* ground=nullptr,
                                    const std::vector<WheelSideSweep>& wheel_sweeps={}){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!finite(gravity)||(ground&&!ground->valid()))return std::nullopt;
        // Path phase is advanced once per authoritative physics tick.
        for(auto& [id,p]:paths_){
            p.phase=std::fmod(p.phase+dt,p.motion.period);
            const double t=0.5*(1-std::cos(2*std::acos(-1.0)*p.phase/p.motion.period));
            kinematic_velocity_.at(id)=(p.start+p.motion.travel*t-obstacles_.at(id).center)/dt;
        }
        // Validate every prescribed endpoint before mutating obstacle poses.
        for(const auto& [id,v]:kinematic_velocity_)
            if(!finite(obstacles_.at(id).center+v*dt))return std::nullopt;
        using Clock=std::chrono::steady_clock;
        const auto started=Clock::now();
        const auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
        WorldReport report;
        std::map<std::pair<BodyId,BodyId>,Impact> strongest;
        const auto impact=[&](Impact event){
            if(event.severity()<=0)return;
            auto [it,inserted]=strongest.try_emplace(std::minmax(event.a,event.b),event);
            if(!inserted&&event.severity()>it->second.severity())it->second=event;
        };
        std::set<BodyId> linked,touched,disturbed;
        std::map<BodyId,double> quiet_before;
        std::set<std::pair<BodyId,BodyId>> stack_pairs;
        std::set<BodyId> stack_blocked;
        bool stack_contact=false;
        std::set<BodyId> stack_ground;
        const auto collect=[&](const auto& links){for(const auto& l:links)if(!l.broken){linked.insert(l.a);if(l.b)linked.insert(l.b);}};
        collect(pins_);collect(actuators_);collect(ropes_);collect(springs_);
        // The collision passes precede constraint solving, and do not
        // change joint topology. Build exact unordered pair exclusions
        // once per tick rather than scanning every pin and actuator per pair.
        std::vector<std::pair<BodyId,BodyId>> collision_exclusions;
        collision_exclusions.reserve(pins_.size()+actuators_.size());
        const auto collect_exclusions=[&](const auto& links){
            for(const auto& link:links)if(!link.broken&&link.b)
                collision_exclusions.emplace_back(std::min(link.a,link.b),std::max(link.a,link.b));
        };
        collect_exclusions(pins_);collect_exclusions(actuators_);
        std::sort(collision_exclusions.begin(),collision_exclusions.end());
        collision_exclusions.erase(std::unique(collision_exclusions.begin(),collision_exclusions.end()),collision_exclusions.end());
        const auto tick_excluded=[&](BodyId first,BodyId second){
            return std::binary_search(collision_exclusions.begin(),collision_exclusions.end(),
                std::pair{std::min(first,second),std::max(first,second)});
        };
        // Conservative first water solver: no cached dry support/sleep on
        // wet maps. Revalidation of individual wet islands comes later.
        const bool can_sleep=sleep_enabled_&&ground&&ground->water.empty()&&std::abs(gravity.x)<1e-9&&std::abs(gravity.z)<1e-9&&gravity.y<-0.1;
        std::set<BodyId> grouped;
        const auto wake_stack=[&](const Stack& group){
            for(const auto& [id,parent]:group){
                (void)parent;if(auto* b=body(id))b->wake();
                grouped.erase(id);stack_blocked.insert(id);
            }
            ++report.group_wakes;
        };
        // Revalidate all previously sleeping members before integration.
        // Removing a body, a support change, a new joint or an external
        // force on any member invalidates the entire saved group.
        for(const auto& group:sleeping_stacks_){
            if(can_sleep&&valid_stack(group,*ground,linked)&&
               std::all_of(group.begin(),group.end(),[&](const auto& e){return body(e.first)->sleeping();})){
                for(const auto& [id,parent]:group){(void)parent;grouped.insert(id);}
            }else wake_stack(group);
        }
        const auto wake_member=[&](BodyId id){
            if(!grouped.contains(id))return;
            for(const auto& group:sleeping_stacks_)if(group.contains(id)){wake_stack(group);break;}
        };
        for(auto& [id,b]:bodies_){
            quiet_before.emplace(id,b.quiet_seconds());
            if(b.sleeping()&&can_sleep&&!linked.contains(id)&&(grouped.contains(id)||b.flat_support(*ground)||static_support(b))){
                b.rest_tick();++report.skipped_integrations;report.ground_reports.emplace(id,StepReport{});continue;
            }
            if(b.sleeping())b.wake();
            auto r=ground?b.step_ground(dt,gravity,*ground):b.step(dt,gravity,std::nullopt);
            if(!r)return std::nullopt;
            report.ground_reports.emplace(id,*r);
            if(r->impact_speed>4)impact({id,0,r->impact_point,r->impact_speed,r->impact_impulse});
        }
        struct Proxy {BodyId id;Body* body;Compound shape;std::vector<Aabb> boxes;Vec3 velocity{};const BoxIndex* index{};};
        std::vector<Proxy> proxies;
        proxies.reserve(bodies_.size()+obstacles_.size());
        for(auto& [id,b]:bodies_){
            auto& proxy=proxies.emplace_back(Proxy{id,&b,{},{}});
            collider_into(proxy.shape,b,b.pose(),&proxy.boxes);
        }
        for(auto& [id,b]:obstacles_){
            const auto v=kinematic_velocity(id).value_or(Vec3{});
            b.center=b.center+v*dt;
            Aabb bb;
            if(static_cache_enabled_&&!kinematic_velocity_.contains(id)){
                auto it=static_bounds_.find(id);
                if(it==static_bounds_.end()){bb=bounds(b);static_bounds_.emplace(id,bb);++report.static_cache_misses;}
                else{bb=it->second;++report.static_cache_hits;}
            }else bb=bounds(b);
            proxies.push_back({id,nullptr,Compound{{b},bb},{bb},v});
        }
        const auto integrated=Clock::now();
        report.integrate_ms=ms(started,integrated);
        contacts_.clear();
        std::vector<std::pair<std::size_t,Impact>> candidates;
        std::set<std::pair<BodyId,BodyId>> swept_pairs;
        if(ccd_enabled_){
            struct Motion {Vec3 delta{};bool linear=true,angular=false;Pose from{},to{};};
            std::vector<Motion> motion(proxies.size());
            bool fast=!wheel_sweeps.empty();
            for(std::size_t k=0;k<proxies.size();++k)if(auto* b=proxies[k].body){
                const auto& a=b->previous_pose();const auto& z=b->pose();
                motion[k].delta=z.center-a.center;
                const auto q=a.rotation,r=z.rotation;
                motion[k].linear=std::abs(q.w*r.w+q.x*r.x+q.y*r.y+q.z*r.z)>0.99995;
                motion[k].from=a;motion[k].to=z;
                motion[k].angular=angular_ccd_enabled_&&!motion[k].linear&&!linked.contains(proxies[k].id)&&norm(b->angular_velocity())*dt<3.0;
                fast|=norm(motion[k].delta)>0.025||motion[k].angular;
            }else{
                motion[k].delta=proxies[k].velocity*dt;
                motion[k].from={proxies[k].shape.boxes.front().center-motion[k].delta,{}};
                motion[k].to={proxies[k].shape.boxes.front().center,{}};
                fast|=norm(motion[k].delta)>0.025;
            }
            if(fast){
                // Sweep broad phase uses the union of endpoint bounds.
                // Fixed-orientation tests are limited to significant relative
                // displacement. One earliest event per body per tick.
                std::vector<Compound> starts;std::vector<Aabb> swept;
                std::vector<std::vector<Aabb>> swept_boxes;
                std::vector<BoxIndex> swept_indices(proxies.size());
                std::vector<bool> swept_index_ready(proxies.size(),false);
                std::vector<std::size_t> shape_candidates;
                starts.reserve(proxies.size());swept.reserve(proxies.size());swept_boxes.reserve(proxies.size());
                for(std::size_t k=0;k<proxies.size();++k){
                    const auto& p=proxies[k];
                    auto& start=starts.emplace_back();
                    auto& boxes=swept_boxes.emplace_back();
                    if(p.body){
                        collider_into(start,*p.body,p.body->previous_pose(),&boxes);
                    }else{
                        start=p.shape;
                        start.boxes.front().center=start.boxes.front().center-motion[k].delta;
                        start.bounds=bounds(start.boxes.front());
                        boxes.push_back(start.bounds);
                    }
                    // Previous-pose per-shape bounds are consumed in place.
                    // Dynamic current bounds were already computed above;
                    // retain the original direct static CCD bounds path.
                    for(std::size_t u=0;u<p.shape.boxes.size();++u){
                        boxes[u]=motion[k].angular?angular_bounds({start.boxes[u],motion[k].from,motion[k].to}):
                            unite(boxes[u],p.body?p.boxes[u]:bounds(p.shape.boxes[u]));
                    }
                    auto total=boxes.front();for(std::size_t u=1;u<boxes.size();++u)total=unite(total,boxes[u]);
                    swept.push_back(total);
                }
                // Most distant compounds never reach narrow-phase CCD.
                // Build their swept BVH only on the first actual query.
                const auto query_swept=[&](std::size_t a,std::size_t u,std::size_t b){
                    if(shape_index_enabled_&&!swept_index_ready[b]&&swept_boxes[b].size()>8){
                        swept_indices[b].reset(swept_boxes[b]);
                        swept_index_ready[b]=true;++report.swept_index_builds;
                    }
                    swept_indices[b].query(swept_boxes[a][u],swept_boxes[b],shape_candidates,report.swept_shape_checks);
                };
                struct Event {std::size_t a,b;SweepHit hit;bool angular=false,wheel=false;};
                std::vector<Event> events;
                // Stable sweep-and-prune over swept bounds, rather than a
                // quadratic scan of all static and dynamic proxies.
                std::vector<std::size_t> order;
                order.reserve(proxies.size());for(std::size_t k=0;k<proxies.size();++k)order.push_back(k);
                std::sort(order.begin(),order.end(),[&](auto a,auto b){
                    return swept[a].low.x==swept[b].low.x?proxies[a].id<proxies[b].id:swept[a].low.x<swept[b].low.x;
                });
                for(std::size_t i=0;i<order.size();++i)for(std::size_t j=i+1;j<order.size();++j){
                    if(swept[order[j]].low.x>swept[order[i]].high.x)break;
                    ++report.sweep_broad_checks;
                    const auto a=std::min(order[i],order[j]),b=std::max(order[i],order[j]);
                    const auto& x=proxies[a];const auto& y=proxies[b];
                    if((!x.body&&!y.body)||!overlaps(swept[a],swept[b])||tick_excluded(x.id,y.id))continue;
                    const bool angular=motion[a].angular||motion[b].angular;
                    if(angular){
                        if((!motion[a].linear&&!motion[a].angular)||(!motion[b].linear&&!motion[b].angular)||
                           linked.contains(x.id)||linked.contains(y.id))continue;
                        // Compound shape pairs share a strict global SAT-probe
                        // budget; preserve earliest known event and discrete
                        // fallback when a later candidate cannot be resolved.
                        std::optional<SweepHit> earliest;
                        for(std::size_t u=0;u<starts[a].boxes.size();++u){
                            if(report.angular_probes>=4096){++report.angular_exhausted;break;}
                            query_swept(a,u,b);
                            for(auto v:shape_candidates){
                                if(report.angular_probes>=4096){++report.angular_exhausted;break;}
                                bool exhausted=false;
                                const ShapeMotion ma{starts[a].boxes[u],motion[a].from,motion[a].to};
                                const ShapeMotion mb{starts[b].boxes[v],motion[b].from,motion[b].to};
                                auto hit=angular_sweep(ma,mb,report.angular_probes,exhausted,
                                    static_cast<unsigned>(4096-report.angular_probes));
                                if(exhausted)++report.angular_exhausted;
                                if(hit&&(!earliest||hit->fraction<earliest->fraction))earliest=hit;
                            }
                        }
                        if(earliest)events.push_back({a,b,*earliest,true});
                        continue;
                    }
                    if(!motion[a].linear||!motion[b].linear||norm(motion[b].delta-motion[a].delta)<=0.05)continue;
                    std::optional<SweepHit> earliest;
                    for(std::size_t u=0;u<starts[a].boxes.size();++u){
                        query_swept(a,u,b);
                        for(auto v:shape_candidates){
                        const auto& aa=starts[a].boxes[u];const auto& bb=starts[b].boxes[v];
                        // End-overlap uses the normal discrete solver unless
                        // it is the exit side of an earlier swept crossing.
                        ++report.sweep_tests;
                        if(auto hit=sweep(aa,bb,motion[a].delta,motion[b].delta);hit&&(!earliest||hit->fraction<earliest->fraction))earliest=hit;
                        }
                    }
                    if(earliest)events.push_back({a,b,*earliest});
                }
                // Recheck the selected wheel/obstacle pair using actual
                // integrated carrier motion, not the pre-force prediction.
                // Both dynamic participants must be unlinked. Compound
                // targets share a bounded shape scan and angular probe
                // budget; preserve the earliest known valid side event.
                std::size_t wheel_probes=0,wheel_shape_checks=0;
                for(std::size_t k=0;k<std::min<std::size_t>(wheel_sweeps.size(),256);++k){
                    const auto& wheel=wheel_sweeps[k];
                    if(wheel.owner==wheel.obstacle||linked.contains(wheel.owner)||linked.contains(wheel.obstacle))continue;
                    const auto ai=std::find_if(proxies.begin(),proxies.end(),[&](const auto& x){return x.id==wheel.owner&&x.body;});
                    const auto bi=std::find_if(proxies.begin(),proxies.end(),[&](const auto& x){return x.id==wheel.obstacle;});
                    if(ai==proxies.end()||bi==proxies.end()||tick_excluded(ai->id,bi->id))continue;
                    const auto a=static_cast<std::size_t>(ai-proxies.begin()),b=static_cast<std::size_t>(bi-proxies.begin());
                    const ShapeMotion carrier{wheel.initial,motion[a].from,motion[a].to};
                    const double angle=carrier.angle();
                    const double other_angle=rotation_distance(motion[b].from.rotation,motion[b].to.rotation);
                    const bool angular=angle>=1e-4||other_angle>=1e-4;
                    if(angular&&(!angular_ccd_enabled_||angle>=3.0||other_angle>=3.0||
                       norm(ai->body->angular_velocity())*dt>=3.0||
                       (bi->body&&norm(bi->body->angular_velocity())*dt>=3.0)))continue;
                    const auto carrier_area=angular?angular_bounds(carrier):unite(bounds(wheel.initial),bounds(carrier.at(1)));
                    std::optional<SweepHit> earliest;
                    for(const auto& obstacle:starts[b].boxes){
                        if(wheel_shape_checks>=4096)break;
                        ++wheel_shape_checks;
                        const ShapeMotion obstacle_motion{obstacle,motion[b].from,motion[b].to};
                        const auto obstacle_area=angular?angular_bounds(obstacle_motion):
                            unite(bounds(obstacle),bounds(obstacle_motion.at(1)));
                        if(!overlaps(carrier_area,obstacle_area))continue;
                        std::optional<SweepHit> hit;
                        if(angular){
                            if(wheel_probes>=512)break;
                            bool exhausted=false;
                            hit=angular_sweep(carrier,obstacle_motion,wheel_probes,exhausted,
                                              static_cast<unsigned>(std::min<std::size_t>(64,512-wheel_probes)));
                        }else hit=sweep(wheel.initial,obstacle,motion[a].delta,motion[b].delta);
                        if(!hit||(earliest&&hit->fraction>=earliest->fraction))continue;
                        const auto up=carrier.at(hit->fraction).axes[2];
                        const auto normal=hit->normal*(-1);
                        if(normal.y>=0.15&&dot(normal,up)>=0.15)continue;
                        earliest=hit;
                    }
                    if(earliest)events.push_back({a,b,*earliest,angular,true});
                }
                std::stable_sort(events.begin(),events.end(),[&](const auto& a,const auto& b){
                    if(a.hit.fraction!=b.hit.fraction)return a.hit.fraction<b.hit.fraction;
                    if(a.wheel!=b.wheel)return !a.wheel;
                    return std::pair{proxies[a.a].id,proxies[a.b].id}<std::pair{proxies[b.a].id,proxies[b.b].id};
                });
                std::set<BodyId> clipped;
                for(const auto& e:events){
                    auto* a=&proxies[e.a];auto* b=&proxies[e.b];
                    if((a->body&&clipped.contains(a->id))||(b->body&&clipped.contains(b->id)))continue;
                    auto hit=e.hit;
                    const auto clip=[&](Proxy& p,Vec3 delta){
                        if(!p.body)return;
                        wake_member(p.id);stack_blocked.insert(p.id);
                        if(e.angular||e.wheel)p.body->clip_motion(hit.fraction);
                        else p.body->translate(delta*(hit.fraction-1));
                        p.body->wake();collider_into(p.shape,*p.body,p.body->pose(),&p.boxes);
                        clipped.insert(p.id);touched.insert(p.id);disturbed.insert(p.id);
                    };
                    clip(*a,motion[e.a].delta);clip(*b,motion[e.b].delta);
                    if(!a->body||(b->body&&b->id<a->id)){std::swap(a,b);hit.normal=hit.normal*(-1);}
                    // Keep the dynamic body on the entry side of a moving
                    // infinite-mass surface through the end of this tick.
                    if(!b->body){
                        const auto remaining=b->velocity*(dt*(1-hit.fraction));
                        const auto shift=hit.normal*std::min(0.0,dot(remaining,hit.normal));
                        a->body->translate(shift);
                        collider_into(a->shape,*a->body,a->body->pose(),&a->boxes);hit.point=hit.point+shift;
                    }
                    // A wheel proxy must not suppress a genuine chassis
                    // overlap in the subsequent discrete pass. It supplies
                    // only a normal, inelastic impulse, without side traction.
                    if(!e.wheel)swept_pairs.insert(std::minmax(a->id,b->id));
                    contacts_.push_back({a->body,b->body,{hit.normal,hit.point,0},e.wheel?CollisionMaterial{0,0}:material_,0,0,{},b->velocity});
                    contacts_.back().prepare();++report.ccd_contacts;if(e.angular)++report.angular_ccd;
                    const double closing=-dot(contacts_.back().relative_velocity(),hit.normal);
                    if(!e.wheel&&closing>4)candidates.emplace_back(contacts_.size()-1,Impact{a->id,b->id,hit.point,closing,0});
                }
            }
        }
        const auto swept_end=Clock::now();report.ccd_ms=ms(integrated,swept_end);
        // Keep only live compound indices. Rebuild periodically to recover
        // spatial quality after large orientation/topology changes.
        for(auto it=shape_indices_.begin();it!=shape_indices_.end();){
            if(!bodies_.contains(it->first))it=shape_indices_.erase(it);else ++it;
        }
        const BoxIndex reference_index;
        for(auto& p:proxies){
            // Exact current bounds were filled alongside the compound,
            // including any CCD correction before the discrete pass.
            p.index=&reference_index;
            if(shape_index_enabled_&&p.body&&p.boxes.size()>8){
                auto& cached=shape_indices_[p.id];
                if(cached.age<120&&cached.index.refit(p.boxes)){
                    ++cached.age;++report.index_refits;
                }else{cached.index.reset(p.boxes);cached.age=0;++report.index_rebuilds;}
                p.index=&cached.index;
            }else if(p.body)shape_indices_.erase(p.id);
        }
        std::vector<std::size_t> shape_candidates;
        // One bounded contact buffer reused across pairs; solver constraints
        // own their geometry before the next pair clears this scratch.
        std::vector<BoxContact> best;
        best.reserve(8);
        std::sort(proxies.begin(),proxies.end(),[](const auto& a,const auto& b){return a.shape.bounds.low.x==b.shape.bounds.low.x?a.id<b.id:a.shape.bounds.low.x<b.shape.bounds.low.x;});
        for(std::size_t i=0;i<proxies.size();++i)for(std::size_t j=i+1;j<proxies.size();++j){
            auto& x=proxies[i];auto& y=proxies[j];
            if(y.shape.bounds.low.x>x.shape.bounds.high.x)break;
            if((!x.body&&!y.body)||!overlaps(x.shape.bounds,y.shape.bounds)||tick_excluded(x.id,y.id)||swept_pairs.contains(std::minmax(x.id,y.id)))continue;
            const auto inactive=[](const Proxy& p){return p.body?p.body->sleeping():norm(p.velocity)<1e-12;};
            if(inactive(x)&&inactive(y))continue;
            ++report.broad_pairs;
            // Put dynamic A first; stable ID order for two dynamic bodies.
            auto* a=&x;auto* b=&y;
            if(!a->body||(b->body&&b->id<a->id))std::swap(a,b);
            best.clear();
            const auto collect_contact=[&](BoxContact point){
                for(auto& h:best)if(norm(h.point-point.point)<0.02&&dot(h.normal,point.normal)>0.99){
                    if(point.depth>h.depth)h=point;
                    return;
                }
                if(best.size()<8)best.push_back(point);
                else{
                    auto shallow=std::min_element(best.begin(),best.end(),[](auto u,auto v){return u.depth<v.depth;});
                    if(point.depth>shallow->depth)*shallow=point;
                }
            };
            for(std::size_t u=0;u<a->shape.boxes.size();++u){
                b->index->query(a->boxes[u],b->boxes,shape_candidates,report.shape_aabb_checks);
                for(auto v:shape_candidates){
                ++report.box_tests;
                auto hit=intersect_narrow(a->shape.boxes[u],b->shape.boxes[v]);if(!hit)continue;
                // Low-speed single-shape support contacts use clipped faces.
                // Keep the existing impact/compound path and its tuning.
                bool support=false;
                if(material_.restitution==0&&a->shape.boxes.size()==1&&b->shape.boxes.size()==1&&std::abs(hit->normal.y)>0.7){
                    const auto va=a->body->point_velocity(hit->point);
                    const auto vb=b->body?b->body->point_velocity(hit->point):b->velocity;
                    support=std::abs(dot(vb-va,hit->normal))<1;
                }
                if(support){
                    for(auto point:face_manifold(a->shape.boxes[u],b->shape.boxes[v],*hit))collect_contact(point);
                }else collect_contact(*hit);
            }
            }
            const auto start=contacts_.size();
            for(auto hit:best){
                contacts_.push_back({a->body,b->body,hit,material_,0,0,{},b->velocity});
                contacts_.back().prepare();report.max_depth=std::max(report.max_depth,hit.depth);
                const double closing=-dot(contacts_.back().relative_velocity(),hit.normal);
                if(closing>4)candidates.emplace_back(contacts_.size()-1,Impact{a->id,b->id,hit.point,closing,0});
            }
            // One positional correction per pair, not one full correction per
            // overlapping cell. Velocity impulses retain all selected contacts.
            if(!best.empty()){
                const bool stationary_support=!b->body&&!kinematic_velocity_.contains(b->id)&&
                    std::all_of(best.begin(),best.end(),[&](const auto& h){
                        return h.normal.y< -0.99&&norm(a->body->point_velocity(h.point))<0.25;
                    });
                wake_member(a->id);if(b->body)wake_member(b->id);
                if(!stationary_support)disturbed.insert(a->id);
                if(b->body){
                    disturbed.insert(b->id);
                    stack_pairs.emplace(std::minmax(a->id,b->id));
                    const bool calm=material_.restitution==0&&std::all_of(best.begin(),best.end(),[&](const auto& h){
                        return std::abs(h.normal.y)>0.98&&norm(b->body->point_velocity(h.point)-a->body->point_velocity(h.point))<0.25;
                    });
                    if(!calm){stack_blocked.insert(a->id);stack_blocked.insert(b->id);}
                    if(material_.restitution==0&&a->shape.boxes.size()==1&&b->shape.boxes.size()==1&&
                       std::abs(best.front().normal.y)>0.9&&std::abs(dot(b->body->point_velocity(best.front().point)-a->body->point_velocity(best.front().point),best.front().normal))<1)
                        {stack_contact=true;stack_ground.insert(a->id);stack_ground.insert(b->id);}
                }
                if(!b->body&&!stationary_support)stack_blocked.insert(a->id);
                a->body->wake();touched.insert(a->id);if(b->body){b->body->wake();touched.insert(b->id);}
                auto deepest=std::max_element(contacts_.begin()+static_cast<std::ptrdiff_t>(start),contacts_.end(),[](const auto& u,const auto& v){return u.geometry.depth<v.geometry.depth;});
                deepest->correct(0.75);
            }
        }
        const auto contacts_end=Clock::now();report.contacts_ms=ms(swept_end,contacts_end);
        for(auto& pin:pins_)pin.accumulated={};
        for(auto& rope:ropes_)rope.tension_impulse=0;
        for(auto& s:springs_){s.impulse=0;s.force=0;}
        for(auto& j:actuators_){j.linear_impulse={};j.angular_impulse={};j.motor_impulse=0;j.limit_impulse=0;j.motor_work=0;j.brake_work=0;}
        report.solver_passes=stack_contact&&linked.empty()?24:12;
        // Ground contacts must participate in the same iterative solve as
        // vertical stack contacts; otherwise the upper load pushes a base
        // downward after its ground velocity has already been resolved.
        if(!ground||!linked.empty())stack_ground.clear();
        std::vector<BodyId> grounded_stack;
        for(auto id:stack_ground)if(report.ground_reports.at(id).contacts>0)grounded_stack.push_back(id);
        // Resolve body addresses once, after collision correction.
        // No body or joint container is mutated structurally during solve.
        // Keep original constraint order and check broken flags each pass;
        // never retain these pointers across ticks or topology changes.
        struct JointBodies {std::size_t index;Body* first;Body* second;};
        const auto bind_joints=[&](const auto& links){
            std::vector<JointBodies> rows;
            rows.reserve(links.size());
            for(std::size_t i=0;i<links.size();++i){
                const auto& link=links[i];
                if(!link.broken)rows.push_back({i,&bodies_.at(link.a),link.b?&bodies_.at(link.b):nullptr});
            }
            return rows;
        };
        const auto pin_rows=bind_joints(pins_),rope_rows=bind_joints(ropes_),
            spring_rows=bind_joints(springs_),actuator_rows=bind_joints(actuators_);
        std::vector<Body*> ground_rows;
        ground_rows.reserve(grounded_stack.size());
        for(auto id:grounded_stack)ground_rows.push_back(&bodies_.at(id));
        for(std::size_t pass=0;pass<report.solver_passes;++pass){
            for(auto& contact:contacts_)contact.solve();
            for(const auto& row:pin_rows)solve_pin(pins_[row.index],*row.first,row.second,dt);
            for(const auto& row:rope_rows)solve_rope(ropes_[row.index],*row.first,row.second,dt);
            for(const auto& row:spring_rows)solve_spring(springs_[row.index],*row.first,row.second,dt);
            for(const auto& row:actuator_rows)if(!actuators_[row.index].broken)
                solve_actuator(*row.first,*row.second,actuators_[row.index],dt);
            for(auto* ground_body:ground_rows)ground_body->solve_ground_pass();
        }
        for(auto id:grounded_stack){
            auto& g=report.ground_reports.at(id);bodies_.at(id).refresh_ground_report(g);
            if(g.impact_speed>4)impact({id,0,g.impact_point,g.impact_speed,g.impact_impulse});
        }
        report.solve_ms=ms(contacts_end,Clock::now());
        for(auto& [index,event]:candidates){event.impulse=contacts_[index].accumulated;impact(event);}
        for(const auto& [key,event]:strongest){(void)key;report.impacts.push_back(event);}
        std::sort(report.impacts.begin(),report.impacts.end(),[](const auto& a,const auto& b){return a.severity()>b.severity();});
        if(report.impacts.size()>64)report.impacts.resize(64);
        report.contacts=contacts_.size();
        for(const auto& contact:contacts_)report.normal_impulse+=contact.accumulated;
        std::vector<Stack> next_sleeping;
        std::map<Stack,double> next_quiet;
        std::set<BodyId> handled;
        for(const auto& group:sleeping_stacks_)if(std::all_of(group.begin(),group.end(),[&](const auto& e){
            return grouped.contains(e.first)&&body(e.first)->sleeping();
        })){
            next_sleeping.push_back(group);
            for(const auto& [id,parent]:group){(void)parent;handled.insert(id);}
        }
        // Build connected components from the actual dynamic contact pairs
        // of this tick. Side contacts, external loads, moving supports and
        // live constraints prevent qualification; do not guess an island
        // merely from AABB overlap.
        if(can_sleep){
            std::map<BodyId,std::set<BodyId>> graph;
            for(const auto& [a,b]:stack_pairs){graph[a].insert(b);graph[b].insert(a);}
            std::set<BodyId> visited;
            for(const auto& [first,neighbors]:graph){
                (void)neighbors;if(!visited.insert(first).second)continue;
                std::vector<BodyId> component{first};
                for(std::size_t k=0;k<component.size();++k)for(auto id:graph.at(component[k]))
                    if(visited.insert(id).second)component.push_back(id);
                Stack group;bool safe=true;
                for(auto id:component){
                    if(stack_blocked.contains(id)||handled.contains(id)||linked.contains(id)){safe=false;break;}
                    BodyId parent=0;
                    for(auto other:graph.at(id)){
                        if(stack_support(id,other)){if(parent){safe=false;break;}parent=other;}
                        else if(!stack_support(other,id)){safe=false;break;}
                    }
                    if(!safe)break;
                    group.emplace(id,parent);
                }
                if(!safe||!valid_stack(group,*ground,linked))continue;
                const auto it=stack_quiet_.find(group);
                const double quiet=(it==stack_quiet_.end()?0.0:it->second)+dt;
                next_quiet.emplace(group,quiet);
                for(const auto& [id,parent]:group){
                    (void)parent;auto& b=bodies_.at(id);handled.insert(id);
                    if(quiet>=0.75)b.rest_update(dt,true,quiet);
                    else b.wake();
                }
                if(quiet>=0.75)next_sleeping.push_back(std::move(group));
            }
        }
        sleeping_stacks_=std::move(next_sleeping);stack_quiet_=std::move(next_quiet);
        report.sleeping_groups=sleeping_stacks_.size();
        for(const auto& group:sleeping_stacks_)report.group_sleeping+=group.size();
        for(auto& [id,b]:bodies_){
            if(handled.contains(id)){if(b.sleeping())++report.sleeping;continue;}
            const bool ground_rest=can_sleep&&!touched.contains(id)&&b.flat_support(*ground);
            const bool platform_rest=can_sleep&&!disturbed.contains(id)&&static_support(b);
            b.rest_update(dt,!linked.contains(id)&&(ground_rest||platform_rest),quiet_before.at(id));
            if(b.sleeping()){++report.sleeping;if(platform_rest&&!ground_rest)++report.static_sleeping;}
        }
        for(const auto& pin:pins_)if(pin.broken)++report.broken_pins;
        for(const auto& j:actuators_)if(j.broken)++report.broken_actuators;
        for(const auto& rope:ropes_)if(rope.broken)++report.broken_ropes;
        for(const auto& s:springs_)if(s.broken)++report.broken_springs;
        report.total_ms=ms(started,Clock::now());
        return report;
    }
};
} // namespace cv::physics
