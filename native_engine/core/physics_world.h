#pragma once
#include "world_types.h"
#include "world_step_scratch.h"
namespace cv::physics {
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
    WorldStepScratch scratch_;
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
        const auto a=*collider_cell_at(*u,u->pose(),0),b=*collider_cell_at(*l,l->pose(),0);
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
        const auto shape=*collider_cell_at(body,body.pose(),0);
        if(std::abs(shape.axes[1].y-1)>1e-5)return false;
        const auto bottom=shape.center-shape.axes[1]*shape.half.y;
        for(const auto& [id,base]:obstacles_){
            if(kinematic_velocity_.contains(id)||base.kind!=ShapeKind::box||std::abs(base.axes[1].y-1)>1e-5)continue;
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
    static void solve_spring(Spring& s,Body& a,Body* b,double dt);
    static void solve_rope(Rope& rope,Body& a,Body* b,double dt);
    static void solve_pin(Pin& pin,Body& a,Body* b,double dt);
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
        // Reuse query-local storage; no pointers or geometry survive absorb.
        Compound incoming,existing;
        for(const auto& [id,b]:source.bodies_){
            (void)id;collider_into(incoming,b,b.pose());
            for(const auto& [other,p]:bodies_){
                (void)other;collider_into(existing,p,p.pose());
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
    // Retains old ID and stable joint indices; explicit endpoint remapping.
    bool replace_body(BodyId old,std::vector<std::pair<BodyId,Body>> pieces,const std::vector<JointBinding>& bindings,const std::vector<FlexBinding>& flexible={});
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
        if((kind!=JointKind::hinge&&kind!=JointKind::slider)||a==b||!body(a)||!body(b)||excluded(a,b)||actuators_.size()>=128||!finite(anchor)||!finite(axis)||std::abs(norm(axis)-1)>1e-6||!std::isfinite(low)||!std::isfinite(high)||low>0||high<=0||low>=high||!std::isfinite(speed)||speed<=0||!std::isfinite(force)||force<0||!std::isfinite(break_impulse)||break_impulse<=0)return std::nullopt;
        auto& aa=*body(a);auto& bb=*body(b);
        Actuator j;
        j.a=a;j.b=b;j.kind=kind;j.local_a=aa.local_point(anchor);j.local_b=bb.local_point(anchor);
        j.axis_a=rotate(conjugate(aa.pose().rotation),axis);
        auto side=cross(j.axis_a,std::abs(j.axis_a.y)<0.9?Vec3{0,1,0}:Vec3{1,0,0});
        j.side_a=side/norm(side);j.rest=conjugate(aa.pose().rotation)*bb.pose().rotation;
        j.low=low;j.high=high;j.speed=speed;j.force=force;j.break_impulse=break_impulse;
        actuators_.push_back(j);return actuators_.size()-1;
    }
    // Unpowered mechanical joint with projected limit rows on both stops.
    std::optional<std::size_t> passive_hinge(BodyId a,BodyId b,Vec3 anchor,Vec3 axis,double limit,double break_impulse){
        if(!std::isfinite(limit)||limit<=0||limit>std::acos(-1.0)*0.5)return std::nullopt;
        return actuator(a,b,JointKind::hinge,anchor,axis,-limit,limit,1,0,break_impulse);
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
        if(i>=actuators_.size()||actuators_[i].broken||actuators_[i].kind==JointKind::fixed||actuators_[i].force==0||!std::isfinite(target)||!std::isfinite(power)||power<0||power>1||std::isnan(work_budget)||work_budget<0)return false;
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
                                    const std::vector<WheelSideSweep>& wheel_sweeps={});
};
} // namespace cv::physics
#include "world_joint_solver.h"
#include "world_topology.h"
#include "world_step.h"
