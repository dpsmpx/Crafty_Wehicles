#pragma once
#include "collision.h"
#include "actuator_joint.h"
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
struct WorldReport {std::size_t broad_pairs{},box_tests{},contacts{},broken_pins{},broken_actuators{},broken_ropes{},broken_springs{};double max_depth{},normal_impulse{};std::map<BodyId,StepReport> ground_reports;std::vector<Impact> impacts;};
// Reference world with stable numeric IDs, sweep-and-prune on body AABBs,
// compound-cell SAT, bounded per-pair contacts and a bilateral point joint.
class World {
    std::map<BodyId,Body> bodies_;
    std::map<BodyId,Box> obstacles_;
    std::vector<Pin> pins_;
    std::vector<Actuator> actuators_;
    std::vector<Rope> ropes_;
    std::vector<Spring> springs_;
    std::vector<ContactConstraint> contacts_;
    CollisionMaterial material_{};
    bool excluded(BodyId a,BodyId b)const{
        for(const auto& p:pins_)if(!p.broken&&((p.a==a&&p.b==b)||(p.a==b&&p.b==a)))return true;
        for(const auto& j:actuators_)if(!j.broken&&((j.a==a&&j.b==b)||(j.a==b&&j.b==a)))return true;
        return false;
    }
    // Implicit compliant distance constraint. The impulse accumulator is
    // reset per tick, not per solver iteration. Both compression and tension
    // are supported; damping works on relative anchor velocity.
    void solve_spring(Spring& s,double dt){
        if(s.broken)return;
        auto& a=bodies_.at(s.a);auto* b=s.b?&bodies_.at(s.b):nullptr;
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
    void solve_rope(Rope& rope,double dt){
        if(rope.broken)return;
        auto& a=bodies_.at(rope.a);
        auto* b=rope.b?&bodies_.at(rope.b):nullptr;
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
    void solve_pin(Pin& pin,double dt){
        if(pin.broken)return;
        auto& a=bodies_.at(pin.a);auto* b=pin.b?&bodies_.at(pin.b):nullptr;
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
            auto n=source.bodies_.extract(source.bodies_.begin());n.key()=m.ids.at(n.key());bodies_.insert(std::move(n));
        }
        append(pins_,source.pins_);append(actuators_,source.actuators_);append(ropes_,source.ropes_);append(springs_,source.springs_);
        return m;
    }
    bool remove_bodies(const std::set<BodyId>& ids){
        if(ids.empty())return false;
        for(auto id:ids)if(!bodies_.contains(id))return false;
        const auto release=[&](auto& joints){for(auto& j:joints)if(ids.contains(j.a)||ids.contains(j.b))j.broken=true;};
        release(pins_);release(actuators_);release(ropes_);release(springs_);
        contacts_.clear();for(auto id:ids)bodies_.erase(id);return true;
    }
    bool add_body(BodyId id,Body body){
        if(!id||bodies_.size()>=64||obstacles_.contains(id)||body.local_cells().empty()||body.inverse_mass()<=0)return false;
        return bodies_.emplace(id,std::move(body)).second;
    }
    bool add_obstacle(BodyId id,Vec3 center,Vec3 half,Quat orientation={}){
        if(!id||obstacles_.size()>=256||bodies_.contains(id))return false;
        auto box=make_box(center,half,orientation);
        return box&&obstacles_.emplace(id,*box).second;
    }
    bool add_static_cylinder(BodyId id,Vec3 center,double radius,double half_height,Quat orientation={}){
        if(!id||obstacles_.size()>=256||bodies_.contains(id))return false;
        auto shape=make_cylinder(center,radius,half_height,orientation);
        return shape&&obstacles_.emplace(id,*shape).second;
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
    bool command_actuator(std::size_t i,double target,double power){
        if(i>=actuators_.size()||actuators_[i].broken||actuators_[i].kind==JointKind::fixed||!std::isfinite(target)||!std::isfinite(power)||power<0||power>1)return false;
        auto& j=actuators_[i];j.target=std::clamp(target,j.low,j.high);j.power=power;return true;
    }
    double actuator_position(std::size_t i)const{
        const auto& j=actuators_.at(i);return joint_position(*body(j.a),*body(j.b),j);
    }
    const std::vector<Actuator>& actuators()const{return actuators_;}
    std::size_t body_count()const{return bodies_.size();}
    const std::map<BodyId,Body>& bodies()const{return bodies_;}
    const std::map<BodyId,Box>& obstacles()const{return obstacles_;}
    std::optional<WorldReport> step(double dt,Vec3 gravity={0,-9.81,0},const Ground* ground=nullptr){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!finite(gravity)||(ground&&!ground->valid()))return std::nullopt;
        WorldReport report;
        std::map<std::pair<BodyId,BodyId>,Impact> strongest;
        const auto impact=[&](Impact event){
            if(event.severity()<=0)return;
            auto [it,inserted]=strongest.try_emplace(std::minmax(event.a,event.b),event);
            if(!inserted&&event.severity()>it->second.severity())it->second=event;
        };
        for(auto& [id,b]:bodies_){
            (void)id;
            auto r=ground?b.step_ground(dt,gravity,*ground):b.step(dt,gravity,std::nullopt);
            if(!r)return std::nullopt;
            report.ground_reports.emplace(id,*r);
            if(r->impact_speed>4)impact({id,0,r->impact_point,r->impact_speed,r->impact_impulse});
        }
        struct Proxy {BodyId id;Body* body;Compound shape;};
        std::vector<Proxy> proxies;
        proxies.reserve(bodies_.size()+obstacles_.size());
        for(auto& [id,b]:bodies_)proxies.push_back({id,&b,collider(b)});
        for(const auto& [id,b]:obstacles_)proxies.push_back({id,nullptr,Compound{{b},bounds(b)}});
        std::sort(proxies.begin(),proxies.end(),[](const auto& a,const auto& b){return a.shape.bounds.low.x==b.shape.bounds.low.x?a.id<b.id:a.shape.bounds.low.x<b.shape.bounds.low.x;});
        contacts_.clear();
        std::vector<std::pair<std::size_t,Impact>> candidates;
        for(std::size_t i=0;i<proxies.size();++i)for(std::size_t j=i+1;j<proxies.size();++j){
            auto& x=proxies[i];auto& y=proxies[j];
            if(y.shape.bounds.low.x>x.shape.bounds.high.x)break;
            if((!x.body&&!y.body)||!overlaps(x.shape.bounds,y.shape.bounds)||excluded(x.id,y.id))continue;
            ++report.broad_pairs;
            // Put dynamic A first; stable ID order for two dynamic bodies.
            auto* a=&x;auto* b=&y;
            if(!a->body||(b->body&&b->id<a->id))std::swap(a,b);
            std::vector<BoxContact> best;
            best.reserve(8);
            for(const auto& aa:a->shape.boxes)for(const auto& bb:b->shape.boxes){
                if(!overlaps(bounds(aa),bounds(bb)))continue;
                ++report.box_tests;
                auto hit=intersect(aa,bb);if(!hit)continue;
                bool duplicate=false;
                for(auto& h:best)if(norm(h.point-hit->point)<0.02&&dot(h.normal,hit->normal)>0.99){
                    if(hit->depth>h.depth)h=*hit;
                    duplicate=true;break;
                }
                if(duplicate)continue;
                if(best.size()<8)best.push_back(*hit);
                else{
                    auto shallow=std::min_element(best.begin(),best.end(),[](auto u,auto v){return u.depth<v.depth;});
                    if(hit->depth>shallow->depth)*shallow=*hit;
                }
            }
            const auto start=contacts_.size();
            for(auto hit:best){
                contacts_.push_back({a->body,b->body,hit,material_,0,0,{}});
                contacts_.back().prepare();report.max_depth=std::max(report.max_depth,hit.depth);
                const double closing=-dot(contacts_.back().relative_velocity(),hit.normal);
                if(closing>4)candidates.emplace_back(contacts_.size()-1,Impact{a->id,b->id,hit.point,closing,0});
            }
            // One positional correction per pair, not one full correction per
            // overlapping cell. Velocity impulses retain all selected contacts.
            if(!best.empty()){
                auto deepest=std::max_element(contacts_.begin()+static_cast<std::ptrdiff_t>(start),contacts_.end(),[](const auto& u,const auto& v){return u.geometry.depth<v.geometry.depth;});
                deepest->correct(0.75);
            }
        }
        for(auto& pin:pins_)pin.accumulated={};
        for(auto& rope:ropes_)rope.tension_impulse=0;
        for(auto& s:springs_){s.impulse=0;s.force=0;}
        for(auto& j:actuators_){j.linear_impulse={};j.angular_impulse={};j.motor_impulse=0;}
        for(int pass=0;pass<12;++pass){
            for(auto& contact:contacts_)contact.solve();
            for(auto& pin:pins_)solve_pin(pin,dt);
            for(auto& rope:ropes_)solve_rope(rope,dt);
            for(auto& s:springs_)solve_spring(s,dt);
            for(auto& j:actuators_)if(!j.broken)solve_actuator(bodies_.at(j.a),bodies_.at(j.b),j,dt);
        }
        for(auto& [index,event]:candidates){event.impulse=contacts_[index].accumulated;impact(event);}
        for(const auto& [key,event]:strongest){(void)key;report.impacts.push_back(event);}
        std::sort(report.impacts.begin(),report.impacts.end(),[](const auto& a,const auto& b){return a.severity()>b.severity();});
        if(report.impacts.size()>64)report.impacts.resize(64);
        report.contacts=contacts_.size();
        for(const auto& contact:contacts_)report.normal_impulse+=contact.accumulated;
        for(const auto& pin:pins_)if(pin.broken)++report.broken_pins;
        for(const auto& j:actuators_)if(j.broken)++report.broken_actuators;
        for(const auto& rope:ropes_)if(rope.broken)++report.broken_ropes;
        for(const auto& s:springs_)if(s.broken)++report.broken_springs;
        return report;
    }
};
} // namespace cv::physics
