#pragma once
#include "terrain.h"
#include "convex_shape.h"
#include "blueprint_domain.h"
namespace cv::physics {
struct Pose {Vec3 center;Quat rotation;};
inline double rotation_distance(Quat a,Quat b){
    return 2*std::acos(std::clamp(std::abs(a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z),0.0,1.0));
}
inline Pose pose_between(Pose a,Pose b,double t){
    t=std::clamp(t,0.0,1.0);
    double d=a.rotation.w*b.rotation.w+a.rotation.x*b.rotation.x+a.rotation.y*b.rotation.y+a.rotation.z*b.rotation.z;
    if(d<0){d=-d;b.rotation={-b.rotation.w,-b.rotation.x,-b.rotation.y,-b.rotation.z};}
    double u=1-t,v=t;
    if(d<0.999999){
        const double angle=std::acos(std::clamp(d,0.0,1.0)),s=std::sin(angle);
        u=std::sin((1-t)*angle)/s;v=std::sin(t*angle)/s;
    }
    const auto q=a.rotation,r=b.rotation;
    return {a.center+(b.center-a.center)*t,*normalized({q.w*u+r.w*v,q.x*u+r.x*v,q.y*u+r.y*v,q.z*u+r.z*v})};
}
struct MassBox {
    Vec3 center{},half{};
    std::array<Vec3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    double mass{};
    bool collision=true;
};
struct Plane {double height=0,friction=0.8,restitution=0;};
struct StepReport {std::size_t contacts{};double normal_impulse{},max_penetration{};Vec3 impact_point{};double impact_speed{},impact_impulse{};double submerged_fraction{},displaced_volume{},buoyancy_force{};};
struct Immersion {double volume{},displaced{};double fraction()const{return volume>0?std::clamp(displaced/volume,0.0,1.0):0;}};
inline constexpr double water_density=1000.0; // kg/m³; still freshwater
inline constexpr double water_linear_damping=3.0,water_angular_damping=2.0; // s^-1 at full immersion
// First solver slice: one dynamic compound body against an infinite horizontal
// plane. All cube corners are cached once; wheels remain placeholder cells.
class Body {
    double inverse_mass_{};
    Tensor inverse_inertia_{};
    Vec3 reference_center_{};
    Pose pose_{},previous_{};
    Vec3 velocity_{},angular_momentum_{},force_{},torque_{};
    std::vector<Vec3> vertices_;
    std::vector<Vec3> cells_;
    std::vector<Vec3> half_extents_;
    std::vector<std::array<Vec3,3>> local_axes_;
    ShapeKind shape_=ShapeKind::box;
    bool sleeping_=false;
    double quiet_seconds_=0;
    struct Contact {Vec3 r,axis;double friction{},target{},normal{};Vec3 tangent{};double closing{};};
    std::vector<Contact> contacts_;
    Vec3 world_inverse(Vec3 v)const{
        return rotate(pose_.rotation,inverse_inertia_.apply(rotate(conjugate(pose_.rotation),v)));
    }
    void impulse(Vec3 j,Vec3 r){
        velocity_=velocity_+j*inverse_mass_;
        angular_momentum_=angular_momentum_+cross(r,j);
    }
    double effective(Vec3 r,Vec3 axis)const{
        return inverse_mass_+dot(axis,cross(world_inverse(cross(r,axis)),r));
    }
public:
    static std::optional<Body> create(const domain::Cluster& cluster,Vec3 origin={},bool wheel_contacts=false){
        const auto& m=cluster.properties;
        if(!finite(origin)||!finite(m.center)||!std::isfinite(m.mass)||m.mass<=0||cluster.shapes.empty()||cluster.shapes.size()>vehicle::max_parts*6)return std::nullopt;
        const auto& a=m.inertia;
        auto inverse=Tensor{a[0],a[1],a[2],a[3],a[4],a[5]}.inverse();
        if(!inverse)return std::nullopt;
        Body b;
        b.inverse_mass_=1/m.mass;b.inverse_inertia_=*inverse;b.reference_center_=m.center;
        b.pose_.center=origin+m.center;b.previous_=b.pose_;
        if(!finite(b.pose_.center)||!std::isfinite(b.inverse_mass_))return std::nullopt;
        std::set<std::array<int,3>> corners;
        for(const auto& s:cluster.shapes){
            if(!vehicle::inside(s.cell))return std::nullopt;
            if(wheel_contacts&&std::find(cluster.wheels.begin(),cluster.wheels.end(),s.part)!=cluster.wheels.end())continue;
            b.cells_.push_back(Vec3{double(s.cell.x),double(s.cell.y),double(s.cell.z)}-m.center);
            b.half_extents_.push_back({0.5,0.5,0.5});
            for(int x:{-1,1})for(int y:{-1,1})for(int z:{-1,1})
                corners.insert({2*s.cell.x+x,2*s.cell.y+y,2*s.cell.z+z});
        }
        if(corners.empty())return std::nullopt;
        for(const auto& q:corners)b.vertices_.push_back(Vec3{q[0]*0.5,q[1]*0.5,q[2]*0.5}-m.center);
        b.contacts_.reserve(b.vertices_.size());
        return b;
    }
    // Independent map body, in metres and kg, not constrained to blueprint cells.
    static std::optional<Body> box(Vec3 center,Vec3 half,double mass,Quat rotation={}){
        auto q=normalized(rotation);
        if(!q||!finite(center)||!finite(half)||half.x<0.05||half.y<0.05||half.z<0.05||half.x>20||half.y>20||half.z>20||!std::isfinite(mass)||mass<0.1||mass>100000)return std::nullopt;
        auto inverse=Tensor{mass*(half.y*half.y+half.z*half.z)/3,
                            mass*(half.x*half.x+half.z*half.z)/3,
                            mass*(half.x*half.x+half.y*half.y)/3,0,0,0}.inverse();
        if(!inverse)return std::nullopt;
        Body b;b.inverse_mass_=1/mass;b.inverse_inertia_=*inverse;
        b.pose_={center,*q};b.previous_=b.pose_;
        b.cells_.push_back({});b.half_extents_.push_back(half);
        for(int x:{-1,1})for(int y:{-1,1})for(int z:{-1,1})b.vertices_.push_back({x*half.x,y*half.y,z*half.z});
        b.contacts_.reserve(8);return b;
    }
    static std::optional<Body> cylinder(Vec3 center,double radius,double half_height,double mass,Quat rotation={}){
        // Reuse bounds/mass validation; use analytic solid-cylinder inertia.
        auto b=box(center,{radius,half_height,radius},mass,rotation);
        if(!b)return std::nullopt;
        const double transverse=mass*(3*radius*radius+4*half_height*half_height)/12;
        auto inverse=Tensor{transverse,mass*radius*radius/2,transverse,0,0,0}.inverse();
        if(!inverse)return std::nullopt;
        b->inverse_inertia_=*inverse;b->shape_=ShapeKind::prism24;
        b->vertices_.clear();
        for(auto v:prism_ring())for(int y:{-1,1})b->vertices_.push_back({v.x*radius,y*half_height,v.z*radius});
        b->contacts_.reserve(b->vertices_.size());return b;
    }
    // Generic oriented box compound, with mass from all components, including
    // noncolliding wheel placeholders. Geometry is expressed in design space.
    static std::optional<Body> compound(const std::vector<MassBox>& shapes,Vec3 origin={},Tensor* mass_tensor=nullptr){
        if(shapes.empty()||shapes.size()>1024||!finite(origin))return std::nullopt;
        double mass=0;Vec3 center{};
        for(const auto& s:shapes){
            if(!finite(s.center)||norm(s.center)>100||!finite(s.half)||s.half.x<=0||s.half.y<=0||s.half.z<=0||norm(s.half)>50||!std::isfinite(s.mass)||s.mass<=0)return std::nullopt;
            for(auto a:s.axes)if(!finite(a)||std::abs(norm(a)-1)>1e-6)return std::nullopt;
            if(norm(cross(s.axes[0],s.axes[1])-s.axes[2])>1e-6)return std::nullopt;
            mass+=s.mass;center=center+s.center*s.mass;
        }
        if(!std::isfinite(mass)||mass>100000||!finite(center))return std::nullopt;
        center=center/mass;
        Tensor inertia{};
        for(const auto& s:shapes){
            const auto h=s.half;
            const std::array<double,3> principal{s.mass*(h.y*h.y+h.z*h.z)/3,s.mass*(h.x*h.x+h.z*h.z)/3,s.mass*(h.x*h.x+h.y*h.y)/3};
            for(std::size_t k=0;k<3;++k){
                const auto a=s.axes[k];const double v=principal[k];
                inertia.xx+=v*a.x*a.x;inertia.yy+=v*a.y*a.y;inertia.zz+=v*a.z*a.z;
                inertia.xy+=v*a.x*a.y;inertia.xz+=v*a.x*a.z;inertia.yz+=v*a.y*a.z;
            }
            const auto r=s.center-center;
            inertia.xx+=s.mass*(r.y*r.y+r.z*r.z);inertia.yy+=s.mass*(r.x*r.x+r.z*r.z);inertia.zz+=s.mass*(r.x*r.x+r.y*r.y);
            inertia.xy-=s.mass*r.x*r.y;inertia.xz-=s.mass*r.x*r.z;inertia.yz-=s.mass*r.y*r.z;
        }
        auto inv=inertia.inverse();if(!inv)return std::nullopt;
        Body b;b.inverse_mass_=1/mass;b.inverse_inertia_=*inv;b.reference_center_=center;b.pose_.center=origin+center;b.previous_=b.pose_;
        if(!finite(b.pose_.center))return std::nullopt;
        for(const auto& s:shapes)if(s.collision){
            const auto p=s.center-center;
            b.cells_.push_back(p);b.half_extents_.push_back(s.half);b.local_axes_.push_back(s.axes);
            for(int x:{-1,1})for(int y:{-1,1})for(int z:{-1,1})
                b.vertices_.push_back(p+s.axes[0]*(x*s.half.x)+s.axes[1]*(y*s.half.y)+s.axes[2]*(z*s.half.z));
        }
        if(b.cells_.empty())return std::nullopt;
        b.contacts_.reserve(b.vertices_.size());
        if(mass_tensor)*mass_tensor=inertia;
        return b;
    }
    const std::vector<std::array<Vec3,3>>& local_axes()const{return local_axes_;}
    ShapeKind shape_kind()const{return shape_;}
    const std::vector<Vec3>& local_half_extents()const{return half_extents_;}
    bool sleeping()const{return sleeping_;}
    void wake(){sleeping_=false;quiet_seconds_=0;}
    // Conservative ground-only sleep. No suspended, linked, stacked or
    // sloped bodies are considered. Revalidate support on each skipped tick.
    bool flat_support(const Ground& ground)const{
        if(cells_.size()!=1)return false;
        unsigned supported=0;
        for(auto v:vertices_){
            const auto p=point_from_local(v);const auto g=ground.sample(p);
            const double gap=p.y-g.height;
            if(gap<-0.004)return false;
            if(gap<=0.004&&g.normal.y>0.9999)++supported;
        }
        return supported>=3;
    }
    double quiet_seconds()const{return quiet_seconds_;}
    // The world may preserve the pre-solver quiet interval for a stationary
    // support contact. Impulses from an active collision remain a wake event.
    void rest_update(double dt,bool eligible,std::optional<double> prior={}){
        if(!eligible||norm(velocity_)>0.025||norm(angular_velocity())>0.025){wake();return;}
        if(sleeping_)return;
        quiet_seconds_=prior.value_or(quiet_seconds_)+dt;
        if(quiet_seconds_>=0.75){sleeping_=true;velocity_=angular_momentum_=force_=torque_={};previous_=pose_;}
    }
    bool quiet()const{return norm(velocity_)<=0.025&&norm(angular_velocity())<=0.025;}
    void rest_tick(){previous_=pose_;}
    const Pose& pose()const{return pose_;}
    const std::vector<Vec3>& local_cells()const{return cells_;}
    double inverse_mass()const{return inverse_mass_;}
    double angular_inverse_mass(Vec3 axis)const{return dot(axis,world_inverse(axis));}
    bool add_angular_impulse(Vec3 j){auto l=angular_momentum_+j;if(!finite(l))return false;if(norm(j)>1e-12)wake();angular_momentum_=l;return true;}
    double point_inverse_mass(Vec3 point,Vec3 axis)const{return effective(point-pose_.center,axis);}
    Vec3 local_point(Vec3 point)const{return rotate(conjugate(pose_.rotation),point-pose_.center);}
    Vec3 point_from_local(Vec3 point)const{return pose_.center+rotate(pose_.rotation,point);}
    bool translate(Vec3 delta){auto p=pose_.center+delta;if(!finite(p))return false;if(norm(delta)>1e-12)wake();pose_.center=p;return true;}
    // CCD clips the predicted pose without discarding momentum or the
    // interpolation origin. The contact solver supplies the actual impulse.
    bool clip_motion(double fraction){
        if(!std::isfinite(fraction)||fraction<0||fraction>1)return false;
        pose_=pose_between(previous_,pose_,fraction);wake();return true;
    }
    const Pose& previous_pose()const{return previous_;}
    Vec3 velocity()const{return velocity_;}
    Vec3 angular_momentum()const{return angular_momentum_;}
    Vec3 angular_velocity()const{return world_inverse(angular_momentum_);}
    Vec3 point_velocity(Vec3 world)const{return velocity_+cross(angular_velocity(),world-pose_.center);}
    Vec3 world_point(Vec3 blueprint_point)const{return pose_.center+rotate(pose_.rotation,blueprint_point-reference_center_);}
    bool reset(Pose pose,Vec3 velocity={},Vec3 momentum={}){
        auto q=normalized(pose.rotation);
        if(!q||!finite(pose.center)||!finite(velocity)||!finite(momentum))return false;
        wake();pose.rotation=*q;pose_=previous_=pose;velocity_=velocity;angular_momentum_=momentum;force_=torque_={};return true;
    }
    bool add_force(Vec3 force,Vec3 point){
        if(!finite(force)||!finite(point))return false;
        const auto f=force_+force,t=torque_+cross(point-pose_.center,force);
        if(!finite(f)||!finite(t))return false;
        if(norm(force)>1e-12){wake();}
        force_=f;torque_=t;return true;
    }
    bool add_torque(Vec3 torque){
        auto t=torque_+torque;if(!finite(t))return false;if(norm(torque)>1e-12)wake();torque_=t;return true;
    }
    bool add_impulse(Vec3 j,Vec3 point){
        if(!finite(j)||!finite(point))return false;
        const auto r=point-pose_.center;
        if(!finite(velocity_+j*inverse_mass_)||!finite(angular_momentum_+cross(r,j)))return false;
        if(norm(j)>1e-12){wake();}
        impulse(j,r);return true;
    }
    std::optional<StepReport> step(double dt,Vec3 gravity={0,-9.81,0},std::optional<Plane> plane=Plane{}){
        if(plane&&(!std::isfinite(plane->height)||!std::isfinite(plane->friction)||plane->friction<0||plane->friction>2||!std::isfinite(plane->restitution)||plane->restitution<0||plane->restitution>1))return std::nullopt;
        return integrate(dt,gravity,bool(plane),[&](Vec3){return GroundSample{plane->height,{0,1,0},Surface::asphalt};},[&](Surface){return plane->friction;},plane?plane->restitution:0);
    }
    // Approximate solid displacement using eight sub-boxes per collision
    // shape. Axis-aligned boxes on a flat bed are exact in the interior;
    // tilted shapes and shore crossings use column samples, not fluid CFD.
    // No implicit watertight hull or displacement from visual-only wheels.
    Immersion immersion(const Ground& ground)const{
        Immersion out;
        if(ground.water.empty())return out;
        constexpr std::array<Vec3,3> identity{{{1,0,0},{0,1,0},{0,0,1}}};
        const double prism_factor=shape_==ShapeKind::prism24?3*std::sin(std::acos(-1.0)/12):1;
        for(std::size_t i=0;i<cells_.size();++i){
            const auto h=half_extents_[i];
            const double volume=8*h.x*h.y*h.z*prism_factor;
            out.volume+=volume;
            const auto center=point_from_local(cells_[i]);
            const auto& axes=local_axes_.empty()?identity:local_axes_[i];
            const auto x=rotate(pose_.rotation,axes[0])*h.x,
                       y=rotate(pose_.rotation,axes[1])*h.y,
                       z=rotate(pose_.rotation,axes[2])*h.z;
            const Vec3 extent{std::abs(x.x)+std::abs(y.x)+std::abs(z.x),
                              std::abs(x.y)+std::abs(y.y)+std::abs(z.y),
                              std::abs(x.z)+std::abs(y.z)+std::abs(z.z)};
            bool candidate=false;
            for(const auto& w:ground.water)if(center.x+extent.x>=w.x_min&&center.x-extent.x<=w.x_max&&
                center.z+extent.z>=w.z_min&&center.z-extent.z<=w.z_max&&center.y-extent.y<w.level){candidate=true;break;}
            if(!candidate||extent.y<=1e-12)continue;
            for(int sx:{-1,1})for(int sy:{-1,1})for(int sz:{-1,1}){
                const auto p=center+(x*sx+y*sy+z*sz)*0.5;
                const auto w=ground.water_at(p);if(!w)continue;
                const double bed=w->level-w->depth;
                const double lo=std::max(p.y-extent.y*0.5,bed),hi=std::min(p.y+extent.y*0.5,w->level);
                out.displaced+=volume/8*std::clamp((hi-lo)/extent.y,0.0,1.0);
            }
        }
        return out;
    }
    std::optional<StepReport> step_ground(double dt,Vec3 gravity,const Ground& ground){
        if(!ground.valid()||!std::isfinite(dt)||dt<=0||dt>1.0/30||!finite(gravity))return std::nullopt;
        const auto wet=immersion(ground);
        const double fraction=wet.fraction();
        double buoyancy=0;
        if(fraction>0){
            const double mass=1/inverse_mass_,g=std::max(0.0,-gravity.y);
            // Bound acceleration of light collision proxies to 3g. Apply
            // at COM for this slice, avoiding fictitious hull righting torque.
            buoyancy=std::min(water_density*wet.displaced,3*mass)*g;
            const double drag=-std::expm1(-water_linear_damping*fraction*dt)/dt;
            const double angular_drag=-std::expm1(-water_angular_damping*fraction*dt)/dt;
            if(!add_force(Vec3{0,buoyancy,0}-velocity_*(mass*drag),pose_.center)||
                !add_torque(angular_momentum_*(-angular_drag)))return std::nullopt;
        }
        auto report=integrate(dt,gravity,true,[&](Vec3 p){return ground.sample(p);},[](Surface s){return std::min(0.8,surface_profile(s).grip*0.32);},0);
        if(report){report->submerged_fraction=fraction;report->displaced_volume=wet.displaced;report->buoyancy_force=buoyancy;}
        return report;
    }
    // Continue the same accumulated ground constraints after body-body
    // impulses. Do not generate a second independent ground contact set.
    void solve_ground_pass(){
        for(auto& c:contacts_){
            auto pv=velocity_+cross(angular_velocity(),c.r);
            const double delta=(c.target-dot(pv,c.axis))/effective(c.r,c.axis);
            const double next=std::max(0.0,c.normal+delta);
            impulse(c.axis*(next-c.normal),c.r);c.normal=next;
            pv=velocity_+cross(angular_velocity(),c.r);
            const auto tangent=pv-c.axis*dot(pv,c.axis);
            const double speed=norm(tangent);
            if(speed>1e-10){
                const auto axis=tangent/speed;
                auto proposed=c.tangent-axis*(speed/effective(c.r,axis));
                const double limit=c.friction*c.normal,length=norm(proposed);
                if(length>limit)proposed=proposed*(limit/length);
                impulse(proposed-c.tangent,c.r);c.tangent=proposed;
            }else{
                const double limit=c.friction*c.normal,length=norm(c.tangent);
                if(length>limit){const auto next_t=c.tangent*(limit/length);impulse(next_t-c.tangent,c.r);c.tangent=next_t;}
            }
        }
    }
    void refresh_ground_report(StepReport& report)const{
        report.normal_impulse=0;report.impact_speed=0;report.impact_impulse=0;report.impact_point={};
        for(const auto& c:contacts_){
            report.normal_impulse+=c.normal;
            if(c.closing>4&&c.closing*c.normal>report.impact_speed*report.impact_impulse){
                report.impact_point=pose_.center+c.r;report.impact_speed=c.closing;report.impact_impulse=c.normal;
            }
        }
    }
private:
    template<class Sample,class Friction>
    std::optional<StepReport> integrate(double dt,Vec3 gravity,bool contacts,Sample sample,Friction friction,double restitution){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!finite(gravity))return std::nullopt;
        const auto v=velocity_+(gravity+force_*inverse_mass_)*dt;
        const auto l=angular_momentum_+torque_*dt;
        auto q=normalized(rotation_delta(world_inverse(l),dt)*pose_.rotation);
        const auto center=pose_.center+v*dt;
        if(!q||!finite(v)||!finite(l)||!finite(center))return std::nullopt;
        previous_=pose_;pose_={center,*q};velocity_=v;angular_momentum_=l;force_=torque_={};
        StepReport report;
        if(!contacts)return report;
        contacts_.clear();
        double deepest=0;
        for(auto local:vertices_){
            const auto r=rotate(pose_.rotation,local);
            const auto s=sample(pose_.center+r);
            const double depth=s.height-(pose_.center.y+r.y);
            deepest=std::max(deepest,depth);
            if(depth>=0){
                const double incoming=dot(velocity_+cross(angular_velocity(),r),s.normal);
                contacts_.push_back({r,s.normal,friction(s.surface),incoming<-1?-incoming*restitution:0,0,{},std::max(0.0,-incoming)});
            }
        }
        report.contacts=contacts_.size();report.max_penetration=deepest;
        // Split geometric correction: never inject upward kinetic energy merely
        // because a body started below the plane.
        pose_.center.y+=deepest;
        for(int pass=0;pass<12;++pass)solve_ground_pass();
        refresh_ground_report(report);
        return report;
    }
};
} // namespace cv::physics
