#pragma once
#include "physics_world.h"
namespace cv::physics {
struct RayHit {double distance{};Vec3 point{},normal{};};
// Slab intersection in the oriented box basis. Only entering surfaces
// are returned; an origin already inside does not create an exit contact.
inline std::optional<RayHit> ray_box(const Box& box,Vec3 origin,Vec3 direction,double max_distance){
    if(!finite(origin)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(max_distance)||max_distance<0)return std::nullopt;
    const auto offset=origin-box.center;
    if(box.kind==ShapeKind::prism24){
        double enter=0,exit=max_distance;Vec3 normal{};
        const auto plane=[&](Vec3 n,double h){
            const double o=dot(offset,n)-h,d=dot(direction,n);
            if(std::abs(d)<1e-10)return o<=0;
            const double t=-o/d;
            if(d<0){if(t>=enter){enter=t;normal=n;}}
            else exit=std::min(exit,t);
            return enter<=exit;
        };
        if(!plane(box.axes[1],box.half.y)||!plane(box.axes[1]*(-1),box.half.y))return std::nullopt;
        for(auto n:prism_normals())if(!plane(radial_world(box,n),prism_apothem(box.half.x)))return std::nullopt;
        if(norm(normal)<0.5)return std::nullopt;
        return RayHit{enter,origin+direction*enter,normal};
    }
    const std::array<double,3> half{box.half.x,box.half.y,box.half.z};
    double near=0,far=max_distance;Vec3 normal{};
    for(std::size_t i=0;i<3;++i){
        double o=dot(offset,box.axes[i]),d=dot(direction,box.axes[i]);
        if(std::abs(d)<1e-10){if(std::abs(o)>half[i])return std::nullopt;continue;}
        double lo=(-half[i]-o)/d,hi=(half[i]-o)/d;
        auto n=box.axes[i]*(-1);
        if(lo>hi){std::swap(lo,hi);n=box.axes[i];}
        if(lo>=near){near=lo;normal=n;}
        far=std::min(far,hi);
        if(near>far)return std::nullopt;
    }
    if(norm(normal)<0.5)return std::nullopt;
    return RayHit{near,origin+direction*near,normal};
}
// Forward proximity sensor: nearest solid surface or terrain. No detection
// through obstacles, no dependence on object IDs. Terrain uses exact
// piecewise planar segment intersection.
inline double proximity(const World& world,const Ground& ground,Vec3 start,Vec3 direction,double range=8){
    if(!finite(start)||!finite(direction)||std::abs(norm(direction)-1)>1e-6||!std::isfinite(range)||range<=0||range>20||!ground.valid())return 0;
    double nearest=range;
    auto cast=[&](const Box& box){if(auto h=ray_box(box,start,direction,nearest))nearest=h->distance;};
    for(const auto& [id,box]:world.obstacles()){(void)id;cast(box);}
    Compound shape;
    for(const auto& [id,b]:world.bodies()){
        (void)id;collider_into(shape,b,b.pose());
        for(const auto& box:shape.boxes)cast(box);
    }
    if(auto fraction=terrain_contact_fraction(ground,start,start+direction*nearest))
        nearest*=*fraction;
    return std::clamp(1-nearest/range,0.0,1.0);
}
// Match the existing vertical radius approximation: cast from one
// radius above the fully compressed wheel's bottom, along suspension.
inline std::optional<WheelHit> scene_wheel_contact(const World& world,const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length){
    auto best=wheel_contact(ground,mount,up,radius,max_length);
    if(!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return best;
    const auto origin=mount+up*radius-Vec3{0,radius,0};
    for(const auto& [id,box]:world.obstacles()){
        (void)id;
        auto hit=ray_box(box,origin,up*(-1),max_length+radius);
        if(!hit||hit->normal.y<0.15)continue;
        const double length=hit->distance-radius;
        if(!best||length<best->length)best=WheelHit{length,hit->point,hit->normal,Surface::asphalt};
    }
    return best;
}
struct SceneWheelHit {WheelHit hit;BodyId dynamic_body{};Vec3 surface_velocity{};};
// Only explicit map props participate. Own vehicle clusters are excluded.
inline std::optional<SceneWheelHit> dynamic_wheel_contact(const World& world,const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length,const std::vector<BodyId>& props){
    std::optional<SceneWheelHit> best;
    if(auto h=wheel_contact(ground,mount,up,radius,max_length))best=SceneWheelHit{*h,0,{}};
    if(!finite(mount)||!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return best;
    const auto origin=mount+up*radius-Vec3{0,radius,0};
    for(const auto& [id,box]:world.obstacles()){
        auto hit=ray_box(box,origin,up*(-1),max_length+radius);
        if(!hit||hit->normal.y<0.15)continue;
        const double length=hit->distance-radius;
        if(!best||length<best->hit.length)best=SceneWheelHit{{length,hit->point,hit->normal,Surface::asphalt},0,world.kinematic_velocity(id).value_or(Vec3{})};
    }
    Compound shape;
    for(auto id:props){
        auto* body=world.body(id);if(!body)continue;
        // Map props currently have one convex primitive. Compound vehicle raycasts are not
        // performed here.
        collider_into(shape,*body,body->pose());
        for(const auto& box:shape.boxes){
            auto hit=ray_box(box,origin,up*(-1),max_length+radius);
            if(!hit||hit->normal.y<0.15)continue;
            const auto length=hit->distance-radius;
            if(!best||length<best->hit.length)best=SceneWheelHit{{length,hit->point,hit->normal,Surface::asphalt},id,{}};
        }
    }
    return best;
}
// Finite-width tire proxy shared with the renderer. The collision prism
// does not rotate with visual spin: its maximum radius error is <0.9%.
inline constexpr double tire_half_width=0.16;
inline std::optional<Box> tire_shape(Vec3 center,Vec3 up,Vec3 forward,double r,double half_width=tire_half_width){
    if(!finite(center)||!finite(up)||!finite(forward)||!std::isfinite(r)||r<=0||r>2||
       !std::isfinite(half_width)||half_width<=0||half_width>2||
       std::abs(norm(up)-1)>1e-6||std::abs(norm(forward)-1)>1e-6||std::abs(dot(up,forward))>1e-6)return std::nullopt;
    return Box{center,{r,half_width,r},{forward,cross(up,forward),up},ShapeKind::prism24};
}
// Terrain support uses the actual tire extent. Flat ground is exact for
// the proxy. On a heightfield, probe three width lanes and the lower
// semicircle of prism vertices, preserving the sampled surface material.
// Each probe intersects terrain triangles exactly, but this is not a full convex sweep.
inline std::optional<WheelHit> tire_ground_contact(const Ground& ground,const Box& tire,Vec3 up,double max_length){
    if(!ground.valid()||up.y<0.15||!std::isfinite(max_length)||max_length<0||max_length>4)return std::nullopt;
    const double min_length=-tire.half.x;
    if(!ground.field){
        const auto p=support(tire,{0,-1,0});
        const double t=(p.y-ground.height)/up.y;
        if(t>max_length)return std::nullopt;
        const double length=std::max(min_length,t);
        const auto q=p-up*length;
        return WheelHit{length,{q.x,ground.height,q.z},{0,1,0},ground.at(q)};
    }
    std::optional<WheelHit> best;
    const bool vertical=std::abs(up.x)+std::abs(up.z)<1e-8;
    const auto probe=[&](Vec3 p){
        double hi=best?best->length:max_length,lo=min_length;
        if(vertical){
            hi=std::max(min_length,(p.y-ground.height_at(p))/up.y);
            if(hi>(best?best->length:max_length))return;
        }else{
            const auto fraction=terrain_contact_fraction(ground,p-up*lo,p-up*hi);
            if(!fraction)return;
            hi=lo+(hi-lo)*(*fraction);
        }
        // Prefer the central tread on exact ties, avoiding an artificial
        // roll moment when both edges share the same height.
        if(best&&hi>=best->length-1e-7)return;
        const auto q=p-up*hi;const auto sample=ground.sample(q);
        best=WheelHit{hi,{q.x,sample.height,q.z},sample.normal,sample.surface};
    };
    // The radial offset does not depend on tread lane. Preserve the
    // center/left/right probe order and original floating-point grouping.
    std::array<Vec3,24> radial{};
    std::size_t count=0;
    for(const auto v:prism_ring())if(v.z<=1e-8)radial[count++]=radial_world(tire,v)*tire.half.x;
    for(double lane:{0.0,-1.0,1.0}){
        const auto center=tire.center+tire.axes[1]*(lane*tire.half.y);
        for(std::size_t i=0;i<count;++i)probe(center+radial[i]);
    }
    return best;
}
// Keep the application point on the tire, not the midpoint of the
// tire and a possibly very large platform. Clamp to a box face/edge.
inline Vec3 tire_contact_point(const Box& tire,const Box& obstacle,Vec3 normal){
    const auto p=support(tire,normal*(-1));
    if(obstacle.kind!=ShapeKind::box)return p;
    const auto d=p-obstacle.center;
    const std::array<double,3> h{obstacle.half.x,obstacle.half.y,obstacle.half.z};
    auto q=obstacle.center;
    for(std::size_t i=0;i<3;++i)q=q+obstacle.axes[i]*std::clamp(dot(d,obstacle.axes[i]),-h[i],h[i]);
    return q;
}
// Tick-local geometry snapshot for the private-world wheel prepass.
// Construct after topology updates, before accumulating wheel forces.
// Preserve obstacle ID order and the caller's prop order (even duplicates).
// No cached body pointers or velocities; values are rebuilt before use.
struct TireObstacleCache {
    struct StaticShape {BodyId id;Box box;Aabb area;};
    struct DynamicShape {BodyId id;Compound shape;std::vector<Aabb> areas;};
    std::vector<StaticShape> obstacles;
    std::vector<DynamicShape> dynamic;
    TireObstacleCache()=default;
    TireObstacleCache(const World& world,const std::vector<BodyId>& props){rebuild(world,props);}
    void rebuild(const World& world,const std::vector<BodyId>& props){
        obstacles.clear();obstacles.reserve(world.obstacles().size());
        for(const auto& [id,box]:world.obstacles())obstacles.push_back({id,box,bounds(box)});
        dynamic.resize(props.size());
        std::size_t used=0;
        for(auto id:props)if(const auto* body=world.body(id)){
            auto& row=dynamic[used++];row.id=id;
            collider_into(row.shape,*body,body->pose(),&row.areas);
        }
        dynamic.resize(used);
    }
};
template<class Visit>
inline void visit_tire_obstacles(const World& world,const std::vector<BodyId>& props,const Aabb& area,Visit visit,
                                 const TireObstacleCache* cache=nullptr){
    if(cache){
        for(const auto& row:cache->obstacles)if(overlaps(area,row.area))
            visit(row.box,BodyId{},world.kinematic_velocity(row.id).value_or(Vec3{}));
        for(const auto& row:cache->dynamic){
            if(!overlaps(area,row.shape.bounds))continue;
            for(std::size_t k=0;k<row.shape.boxes.size();++k)if(overlaps(area,row.areas[k]))
                visit(row.shape.boxes[k],row.id,Vec3{});
        }
        return;
    }
    for(const auto& [id,box]:world.obstacles())if(overlaps(area,bounds(box)))
        visit(box,BodyId{},world.kinematic_velocity(id).value_or(Vec3{}));
    Compound shape;
    for(auto id:props)if(const auto* body=world.body(id)){
        collider_into(shape,*body,body->pose());
        if(!overlaps(area,shape.bounds))continue;
        for(const auto& box:shape.boxes)if(overlaps(area,bounds(box)))visit(box,id,Vec3{});
    }
}
inline std::optional<SceneWheelHit> finite_tire_contact(const World& world,const Ground& ground,Vec3 mount,Vec3 up,Vec3 forward,double r,double max_length,const std::vector<BodyId>& props,
                                                       const TireObstacleCache* cache=nullptr){
    const auto tire=tire_shape(mount,up,forward,r);
    if(!tire||!ground.valid()||up.y<0.15||!std::isfinite(max_length)||max_length<0||max_length>4)return std::nullopt;
    std::optional<SceneWheelHit> best;
    if(auto h=tire_ground_contact(ground,*tire,up,max_length))best=SceneWheelHit{*h,0,{}};
    const double start=-r,end=best?best->hit.length:max_length;
    auto first=*tire;first.center=mount-up*start;
    auto last=*tire;last.center=mount-up*end;
    const auto delta=last.center-first.center;
    const auto area=unite(bounds(first),bounds(last));
    visit_tire_obstacles(world,props,area,[&](const Box& box,BodyId id,Vec3 velocity){
        double length=start;Vec3 normal{};
        if(auto overlap=intersect_narrow(first,box))normal=overlap->normal*(-1);
        else if(auto h=sweep(first,box,delta,{})){
            length=start+(end-start)*h->fraction;normal=h->normal*(-1);
        }else return;
        // Steep side contacts do not generate drive traction or suspension
        // support. They are handled separately at the actual tire pose.
        if(normal.y<0.15||dot(normal,up)<0.15||(best&&length>=best->hit.length-1e-7))return;
        auto at=*tire;at.center=mount-up*length;
        best=SceneWheelHit{{length,tire_contact_point(at,box,normal),normal,Surface::asphalt},id,velocity};
    },cache);
    return best;
}
struct TireSideHit {Vec3 point{},normal{};double depth{};BodyId dynamic_body{};Vec3 surface_velocity{};double fraction=1;bool predicted=false;BodyId obstacle{};};
// One deepest non-supporting side contact per tire, to bound work and
// avoid multiplying forces at overlapping obstacles. This handles existing
// penetration; the predictive translation sweep below handles future hits.
inline std::optional<TireSideHit> tire_side_contact(const World& world,const Box& tire,Vec3 up,const std::vector<BodyId>& props,
                                                   const TireObstacleCache* cache=nullptr){
    std::optional<TireSideHit> best;
    visit_tire_obstacles(world,props,bounds(tire),[&](const Box& box,BodyId id,Vec3 velocity){
        auto h=intersect_narrow(tire,box);if(!h)return;
        const auto normal=h->normal*(-1);
        if(normal.y>=0.15&&dot(normal,up)>=0.15)return;
        if(best&&h->depth<=best->depth)return;
        best=TireSideHit{tire_contact_point(tire,box,normal),normal,h->depth,id,velocity};
    },cache);
    return best;
}
// Optional angular prediction uses the rigid carrier pose, not an
// independently spinning tire: visual rim spin does not rotate the proxy.
// Bound the endpoint arc to less than pi; larger rotations retain the
// translation approximation, rather than wrapping onto a shorter arc.
inline bool tire_angular_motion(const Body* body,double dt){
    if(!body)return false;
    const auto angle=norm(body->angular_velocity())*dt;
    return std::isfinite(angle)&&angle>=1e-4&&angle<3.0;
}
inline ShapeMotion tire_shape_motion(const Box& box,Vec3 velocity,double dt,const Body* rotating){
    if(rotating){
        const auto from=rotating->pose();
        return {box,from,{from.center+rotating->velocity()*dt,rotation_delta(rotating->angular_velocity(),dt)*from.rotation}};
    }
    const Pose from{box.center,{}};
    return {box,from,{box.center+velocity*dt,{}}};
}
// Earliest non-supporting side hit over one tick. Exact translation is
// the fast path. Optional conservative angular advancement has a shared
// probe budget; exhaustion falls back to the translation approximation.
inline std::optional<TireSideHit> tire_side_sweep(const World& world,const Box& tire,Vec3 up,Vec3 velocity,double dt,const std::vector<BodyId>& props,
                                                 const Body* carrier=nullptr,std::size_t* angular_budget=nullptr,
                                                 const TireObstacleCache* cache=nullptr){
    if(!finite(velocity)||!finite(up)||!std::isfinite(dt)||dt<=0||dt>1.0/30)return std::nullopt;
    const auto da=velocity*dt;
    auto end=tire;end.center=end.center+da;
    const auto area=unite(bounds(tire),bounds(end));
    const bool rotates=angular_budget&&tire_angular_motion(carrier,dt);
    const auto a=tire_shape_motion(tire,velocity,dt,rotates?carrier:nullptr);
    const auto angular_area=rotates?angular_bounds(a):area;
    std::optional<TireSideHit> best;
    const auto visit=[&](const Box& box,BodyId id,Vec3 other_velocity,const Body* body,BodyId obstacle_id){
        const auto db=other_velocity*dt;
        auto moved=box;moved.center=moved.center+db;
        const auto other_area=unite(bounds(box),bounds(moved));
        const bool other_rotates=angular_budget&&tire_angular_motion(body,dt);
        std::optional<SweepHit> h;
        bool used_angular=false;
        const auto b=tire_shape_motion(box,other_velocity,dt,other_rotates?body:nullptr);
        if((rotates||other_rotates)&&*angular_budget>0){
            if(!overlaps(angular_area,other_rotates?angular_bounds(b):other_area))return;
            std::size_t probes=0;bool exhausted=false;
            h=angular_sweep(a,b,probes,exhausted,static_cast<unsigned>(std::min<std::size_t>(64,*angular_budget)));
            *angular_budget-=probes;
            used_angular=bool(h);
            if(!h&&!exhausted)return;
        }
        if(!h){
            if(norm(da-db)<1e-8||!overlaps(area,other_area))return;
            h=sweep(tire,box,da,db);
        }
        if(!h)return;
        const auto normal=h->normal*(-1);
        auto at=tire,obstacle=box;
        auto hit_up=up;
        if(used_angular){
            at=a.at(h->fraction);obstacle=b.at(h->fraction);
            hit_up=at.axes[2];
        }else{
            at.center=at.center+da*h->fraction;
            obstacle.center=obstacle.center+db*h->fraction;
        }
        if(normal.y>=0.15&&dot(normal,hit_up)>=0.15)return;
        if(best&&h->fraction>=best->fraction)return;
        // Bring the future contact back to the initial tire pose, retaining
        // a common force point and the predicted world contact normal.
        auto point=tire_contact_point(at,obstacle,normal);
        if(used_angular){
            const auto pose=pose_between(a.from,a.to,h->fraction);
            point=a.from.center+rotate(a.from.rotation*conjugate(pose.rotation),point-pose.center);
        }else point=point-da*h->fraction;
        best=TireSideHit{point,normal,0,id,other_velocity,h->fraction,true,obstacle_id};
    };
    if(cache){
        // Swept motion and velocities remain live; only geometry is shared.
        // Do not prune by current bounds: moving/rotating bodies can enter
        // the swept area later in the tick.
        for(const auto& row:cache->obstacles)
            visit(row.box,0,world.kinematic_velocity(row.id).value_or(Vec3{}),nullptr,row.id);
        for(const auto& row:cache->dynamic)if(const auto* body=world.body(row.id))
            for(const auto& box:row.shape.boxes)visit(box,row.id,body->point_velocity(box.center),body,0);
    }else{
        for(const auto& [id,box]:world.obstacles())visit(box,0,world.kinematic_velocity(id).value_or(Vec3{}),nullptr,id);
        Compound shape;
        for(auto id:props)if(const auto* body=world.body(id)){
            collider_into(shape,*body,body->pose());
            for(const auto& box:shape.boxes)visit(box,id,body->point_velocity(box.center),body,0);
        }
    }
    return best;
}
} // namespace cv::physics
