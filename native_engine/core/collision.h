#pragma once
#include "rigid_body.h"
namespace cv::physics {
struct Aabb {Vec3 low,high;};
inline bool overlaps(const Aabb& a,const Aabb& b){
    return a.low.x<=b.high.x&&b.low.x<=a.high.x&&a.low.y<=b.high.y&&b.low.y<=a.high.y&&a.low.z<=b.high.z&&b.low.z<=a.high.z;
}
struct Box {
    Vec3 center{},half{0.5,0.5,0.5};
    std::array<Vec3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    ShapeKind kind=ShapeKind::box;
};
inline std::optional<Box> make_box(Vec3 center,Vec3 half,Quat orientation={}){
    auto q=normalized(orientation);
    if(!q||!finite(center)||!finite(half)||half.x<=0||half.y<=0||half.z<=0)return std::nullopt;
    return Box{center,half,{rotate(*q,{1,0,0}),rotate(*q,{0,1,0}),rotate(*q,{0,0,1})}};
}
inline std::optional<Box> make_cylinder(Vec3 center,double radius,double half_height,Quat orientation={}){
    auto b=make_box(center,{radius,half_height,radius},orientation);
    if(b)b->kind=ShapeKind::prism24;
    return b;
}
inline Vec3 radial_world(const Box& b,Vec3 local){return b.axes[0]*local.x+b.axes[2]*local.z;}
inline double radius(const Box& b,Vec3 axis){
    if(b.kind==ShapeKind::prism24){
        const double x=dot(axis,b.axes[0]),z=dot(axis,b.axes[2]);
        double best=0;
        for(auto v:prism_ring())best=std::max(best,x*v.x+z*v.z);
        return b.half.x*best+b.half.y*std::abs(dot(axis,b.axes[1]));
    }
    return b.half.x*std::abs(dot(b.axes[0],axis))+b.half.y*std::abs(dot(b.axes[1],axis))+b.half.z*std::abs(dot(b.axes[2],axis));
}
inline Aabb bounds(const Box& b){
    Vec3 r{radius(b,{1,0,0}),radius(b,{0,1,0}),radius(b,{0,0,1})};
    return {b.center-r,b.center+r};
}
inline Aabb unite(Aabb a,Aabb b){
    return {{std::min(a.low.x,b.low.x),std::min(a.low.y,b.low.y),std::min(a.low.z,b.low.z)},
            {std::max(a.high.x,b.high.x),std::max(a.high.y,b.high.y),std::max(a.high.z,b.high.z)}};
}
// Representative support point: a face center on unconstrained axes rather
// than an arbitrary corner. Full clipping/manifold generation is future work.
inline Vec3 support(const Box& b,Vec3 n){
    if(b.kind==ShapeKind::prism24){
        const double x=dot(n,b.axes[0]),z=dot(n,b.axes[2]),y=dot(n,b.axes[1]);
        double best=-1e100;
        Vec3 sum{};unsigned count=0;
        for(auto v:prism_ring()){
            double d=x*v.x+z*v.z;
            if(d>best+1e-8){best=d;sum=v;count=1;}
            else if(std::abs(d-best)<=1e-8){sum=sum+v;++count;}
        }
        return b.center+radial_world(b,sum)*(b.half.x/double(count))+b.axes[1]*(std::abs(y)<1e-8?0:(y>0?b.half.y:-b.half.y));
    }
    const std::array<double,3> h{b.half.x,b.half.y,b.half.z};
    auto p=b.center;
    for(std::size_t i=0;i<3;++i){
        double d=dot(b.axes[i],n);
        if(std::abs(d)>1e-8)p=p+b.axes[i]*(d>0?h[i]:-h[i]);
    }
    return p;
}
template<class Check>
inline bool separating_axes(const Box& a,const Box& b,Check check){
    if(a.kind==ShapeKind::box&&b.kind==ShapeKind::box){
        for(auto axis:a.axes)if(!check(axis))return false;
        for(auto axis:b.axes)if(!check(axis))return false;
        for(auto x:a.axes)for(auto y:b.axes)if(!check(cross(x,y)))return false;
    }else{
        // SAT for two centrally symmetric convex polyhedra: face normals
        // and cross products of unique edge directions (opposites omitted).
        struct Directions {std::array<Vec3,13> faces{},edges{};std::size_t count{};};
        const auto directions=[](const Box& s){
            Directions d;
            if(s.kind==ShapeKind::box){d.count=3;for(std::size_t i=0;i<3;++i)d.faces[i]=d.edges[i]=s.axes[i];}
            else{
                d.count=13;d.faces[0]=d.edges[0]=s.axes[1];
                for(std::size_t i=0;i<12;++i){
                    auto n=prism_normals()[i];d.faces[i+1]=radial_world(s,n);
                    d.edges[i+1]=radial_world(s,{-n.z,0,n.x});
                }
            }
            return d;
        };
        auto x=directions(a),y=directions(b);
        for(std::size_t i=0;i<x.count;++i)if(!check(x.faces[i]))return false;
        for(std::size_t j=0;j<y.count;++j)if(!check(y.faces[j]))return false;
        for(std::size_t i=0;i<x.count;++i)for(std::size_t j=0;j<y.count;++j)if(!check(cross(x.edges[i],y.edges[j])))return false;
    }
    return true;
}
struct BoxContact {Vec3 normal,point;double depth;};
// Separating-axis theorem: six face axes and nine cross axes.
// Normal points from A towards B. Degenerate cross axes are skipped.
inline std::optional<BoxContact> intersect(const Box& a,const Box& b){
    if(!overlaps(bounds(a),bounds(b)))return std::nullopt;
    const auto delta=b.center-a.center;
    double depth=1e100;Vec3 normal{};
    const auto check=[&](Vec3 axis){
        double length=norm(axis);if(length<1e-9)return true;
        axis=axis/length;
        const double signed_distance=dot(delta,axis);
        const double overlap=radius(a,axis)+radius(b,axis)-std::abs(signed_distance);
        if(overlap<=0)return false;
        if(overlap<depth){depth=overlap;normal=axis*(signed_distance<0?-1:1);}
        return true;
    };
    if(!separating_axes(a,b,check))return std::nullopt;
    return BoxContact{normal,(support(a,normal)+support(b,normal*(-1)))*0.5,depth};
}
struct SweepHit {double fraction;Vec3 normal,point;};
// Continuous SAT for translation of fixed-orientation convex shapes.
// The normal is A -> B. Already penetrating pairs use discrete correction.
inline std::optional<SweepHit> sweep(const Box& a,const Box& b,Vec3 da,Vec3 db){
    const auto relative=db-da,delta=b.center-a.center;
    double enter=-1e100,exit=1;Vec3 normal{};
    const auto check=[&](Vec3 axis){
        const double len=norm(axis);if(len<1e-9)return true;
        axis=axis/len;
        const double p=dot(delta,axis),v=dot(relative,axis),r=radius(a,axis)+radius(b,axis);
        if(std::abs(v)<1e-12)return std::abs(p)<=r;
        double lo=(-r-p)/v,hi=(r-p)/v;
        if(lo>hi)std::swap(lo,hi);
        if(lo>enter){enter=lo;normal=axis*(v>0?-1:1);}
        exit=std::min(exit,hi);return enter<=exit;
    };
    if(!separating_axes(a,b,check)||enter<-1e-9||enter>1||exit<0||norm(normal)<0.5||dot(relative,normal)>=0)return std::nullopt;
    const double t=std::max(0.0,enter);
    auto aa=a,bb=b;aa.center=aa.center+da*t;bb.center=bb.center+db*t;
    return SweepHit{t,normal,(support(aa,normal)+support(bb,normal*(-1)))*0.5};
}
struct Compound {
    std::vector<Box> boxes;
    Aabb bounds{};
};
inline Compound collider_at(const Body& body,const Pose& pose){
    Compound result;
    result.boxes.reserve(body.local_cells().size());
    const auto q=pose.rotation;
    const std::array<Vec3,3> axes{rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1})};
    for(std::size_t i=0;i<body.local_cells().size();++i){
        auto orientation=axes;
        if(!body.local_axes().empty())for(std::size_t k=0;k<3;++k)orientation[k]=rotate(q,body.local_axes()[i][k]);
        Box b{pose.center+rotate(q,body.local_cells()[i]),body.local_half_extents()[i],orientation,body.shape_kind()};
        const auto bb=bounds(b);
        result.bounds=result.boxes.empty()?bb:unite(result.bounds,bb);
        result.boxes.push_back(b);
    }
    return result;
}
inline Compound collider(const Body& body){return collider_at(body,body.pose());}
struct CollisionMaterial {double friction=0.6,restitution=0;};
inline bool valid(CollisionMaterial m){return std::isfinite(m.friction)&&m.friction>=0&&m.friction<=2&&std::isfinite(m.restitution)&&m.restitution>=0&&m.restitution<=1;}
struct ContactConstraint {
    Body* a{};
    Body* b{}; // nullptr = immovable box
    BoxContact geometry{};
    CollisionMaterial material{};
    double accumulated{},target{};
    Vec3 tangent{};
    Vec3 relative_velocity()const{return (b?b->point_velocity(geometry.point):Vec3{})-a->point_velocity(geometry.point);}
    double effective(Vec3 n)const{return a->point_inverse_mass(geometry.point,n)+(b?b->point_inverse_mass(geometry.point,n):0);}
    void apply(Vec3 j){
        a->add_impulse(j*(-1),geometry.point);
        if(b)b->add_impulse(j,geometry.point);
    }
    void prepare(){
        const double incoming=dot(relative_velocity(),geometry.normal);
        target=incoming<-1?-incoming*material.restitution:0;
    }
    void solve(){
        const auto n=geometry.normal;
        const double k=effective(n);
        if(k<=1e-12)return;
        const double next=std::max(0.0,accumulated+(target-dot(relative_velocity(),n))/k);
        apply(n*(next-accumulated));accumulated=next;
        auto v=relative_velocity();v=v-n*dot(v,n);
        const double speed=norm(v);
        auto proposed=tangent;
        if(speed>1e-9){auto axis=v/speed;const double t=effective(axis);if(t>1e-12)proposed=proposed-axis*(speed/t);}
        const double limit=material.friction*accumulated,len=norm(proposed);
        if(len>limit)proposed=proposed*(limit/len);
        apply(proposed-tangent);tangent=proposed;
    }
    void correct(double factor){
        const double w=a->inverse_mass()+(b?b->inverse_mass():0);
        if(w<=0)return;
        const auto shift=geometry.normal*(std::min(0.2,std::max(0.0,geometry.depth-0.002))*factor/w);
        a->translate(shift*(-a->inverse_mass()));
        if(b)b->translate(shift*b->inverse_mass());
    }
};
} // namespace cv::physics
