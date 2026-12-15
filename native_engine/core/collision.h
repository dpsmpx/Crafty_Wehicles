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
        // A separating face can terminate before any edge directions
        // are constructed. Keep the same axis values and visitation order.
        const auto faces=[&](const Box& s){
            if(s.kind==ShapeKind::box){
                for(auto axis:s.axes)if(!check(axis))return false;
            }else{
                if(!check(s.axes[1]))return false;
                const auto& normals=prism_normals();
                for(std::size_t i=0;i<12;++i)if(!check(radial_world(s,normals[i])))return false;
            }
            return true;
        };
        if(!faces(a)||!faces(b))return false;
        struct Directions {std::array<Vec3,13> edges{};std::size_t count{};};
        const auto edges=[](const Box& s){
            Directions d;
            if(s.kind==ShapeKind::box){d.count=3;for(std::size_t i=0;i<3;++i)d.edges[i]=s.axes[i];}
            else{
                d.count=13;d.edges[0]=s.axes[1];
                const auto& normals=prism_normals();
                for(std::size_t i=0;i<12;++i){const auto n=normals[i];d.edges[i+1]=radial_world(s,{-n.z,0,n.x});}
            }
            return d;
        };
        const auto x=edges(a),y=edges(b);
        for(std::size_t i=0;i<x.count;++i)for(std::size_t j=0;j<y.count;++j)if(!check(cross(x.edges[i],y.edges[j])))return false;
    }
    return true;
}
struct BoxContact {Vec3 normal,point;double depth;};
// Separating-axis theorem: six face axes and nine cross axes.
// Normal points from A towards B. Degenerate cross axes are skipped.
inline std::optional<BoxContact> intersect_narrow(const Box& a,const Box& b){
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
inline std::optional<BoxContact> intersect(const Box& a,const Box& b){
    if(!overlaps(bounds(a),bounds(b)))return std::nullopt;
    return intersect_narrow(a,b);
}
// Clip the incident box face against the four side planes of the reference
// face. Keep SAT's normal and use midpoint contacts at the actual overlap.
// Edge-axis contacts and non-box shapes retain the representative fallback.
struct FaceManifoldScratch {
    std::vector<Vec3> polygon,next;
    std::vector<BoxContact> contacts;
};
// Rebuild all values on every call; retained storage is not a contact cache.
inline const std::vector<BoxContact>& face_manifold_into(FaceManifoldScratch& scratch,const Box& a,const Box& b,const BoxContact& hit){
    auto& result=scratch.contacts;result.clear();
    if(a.kind!=ShapeKind::box||b.kind!=ShapeKind::box){result.push_back(hit);return result;}
    const auto face_axis=[](const Box& s,Vec3 n){
        std::size_t best=0;
        double alignment=std::abs(dot(s.axes[0],n));
        for(std::size_t i=1;i<3;++i){
            const auto candidate=std::abs(dot(s.axes[i],n));
            if(candidate>alignment){best=i;alignment=candidate;}
        }
        return best;
    };
    const auto ai=face_axis(a,hit.normal),bi=face_axis(b,hit.normal);
    const double ad=std::abs(dot(a.axes[ai],hit.normal)),bd=std::abs(dot(b.axes[bi],hit.normal));
    if(std::max(ad,bd)<1-1e-8){result.push_back(hit);return result;}
    const bool reference_a=ad>=bd;
    const auto& ref=reference_a?a:b;
    const auto& inc=reference_a?b:a;
    const auto n=hit.normal*(reference_a?1:-1);
    const auto ri=reference_a?ai:bi,ii=face_axis(inc,n);
    const std::array<double,3> rh{ref.half.x,ref.half.y,ref.half.z},ih{inc.half.x,inc.half.y,inc.half.z};
    const auto rc=ref.center+ref.axes[ri]*(dot(ref.axes[ri],n)>0?rh[ri]:-rh[ri]);
    const auto ic=inc.center+inc.axes[ii]*(dot(inc.axes[ii],n)>0?-ih[ii]:ih[ii]);
    const auto iu=inc.axes[(ii+1)%3]*ih[(ii+1)%3],iv=inc.axes[(ii+2)%3]*ih[(ii+2)%3];
    auto& polygon=scratch.polygon;
    auto& next=scratch.next;
    polygon.assign({ic-iu-iv,ic+iu-iv,ic+iu+iv,ic-iu+iv});
    const auto clip=[&](Vec3 axis,double limit){
        if(polygon.empty())return;
        next.clear();
        next.reserve(8);
        auto prev=polygon.back();
        double dp=dot(prev-rc,axis)-limit;
        for(auto point:polygon){
            const double dc=dot(point-rc,axis)-limit;
            if((dp<=0)!=(dc<=0))next.push_back(prev+(point-prev)*(dp/(dp-dc)));
            if(dc<=0)next.push_back(point);
            prev=point;dp=dc;
        }
        polygon.swap(next);
    };
    for(std::size_t i=0;i<3;++i)if(i!=ri){
        clip(ref.axes[i],rh[i]);
        clip(ref.axes[i]*(-1),rh[i]);
    }
    // Clip also against the contact plane, so tilted incident faces can
    // contribute their penetrating region rather than only original corners.
    clip(n,0);
    result.reserve(8);
    for(auto p:polygon){
        const double depth=std::max(0.0,-dot(p-rc,n));
        if(depth<1e-9)continue;
        const auto point=p+n*(depth*0.5);
        bool duplicate=false;
        for(const auto& old:result)if(norm(old.point-point)<1e-7){duplicate=true;break;}
        if(!duplicate&&result.size()<8)result.push_back({hit.normal,point,std::min(depth,hit.depth)});
    }
    if(result.empty())result.push_back(hit);
    return result;
}
// Value-returning compatibility API for callers without scratch.
inline std::vector<BoxContact> face_manifold(const Box& a,const Box& b,const BoxContact& hit){
    FaceManifoldScratch scratch;
    face_manifold_into(scratch,a,b,hit);
    return std::move(scratch.contacts);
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
// Rigid single-shape sweep. Rotation is the shortest endpoint arc;
// local center offsets rotate with the parent pose.
struct ShapeMotion {
    Box initial;Pose from,to;
    double reach()const{return norm(initial.center-from.center)+norm(initial.half);}
    double angle()const{return rotation_distance(from.rotation,to.rotation);}
    Box at(double t)const{
        const auto p=pose_between(from,to,t);
        const auto q=p.rotation*conjugate(from.rotation);
        auto b=initial;b.center=p.center+rotate(q,initial.center-from.center);
        for(auto& axis:b.axes)axis=rotate(q,axis);
        return b;
    }
};
inline Aabb angular_bounds(const ShapeMotion& m){
    const auto r=m.reach();const Vec3 h{r,r,r};
    return unite({m.from.center-h,m.from.center+h},{m.to.center-h,m.to.center+h});
}
// The largest SAT separating gap supplies a lower bound on distance.
// Advancing by gap / maximal relative surface travel cannot cross the
// current separating plane, including rotation of either shape.
inline std::optional<SweepHit> angular_sweep(const ShapeMotion& a,const ShapeMotion& b,std::size_t& probes,bool& exhausted,unsigned budget=64){
    exhausted=false;
    const double speed=norm((b.to.center-b.from.center)-(a.to.center-a.from.center))+a.reach()*a.angle()+b.reach()*b.angle();
    if(!std::isfinite(speed)||speed<1e-8)return std::nullopt;
    double t=0;
    for(unsigned iteration=0;iteration<std::min(64u,budget);++iteration){
        const auto x=a.at(t),y=b.at(t);double gap=-1e100;Vec3 normal{};
        const auto delta=y.center-x.center;
        ++probes;
        separating_axes(x,y,[&](Vec3 axis){
            const auto n=norm(axis);if(n<1e-9)return true;
            axis=axis/n;const auto d=dot(delta,axis);
            const auto g=std::abs(d)-radius(x,axis)-radius(y,axis);
            if(g>gap){gap=g;normal=axis*(d<0?-1:1);}
            return true;
        });
        if(gap<=0.0001){
            if(iteration==0)return std::nullopt; // existing contact stays discrete
            return SweepHit{t,normal,(support(x,normal)+support(y,normal*(-1)))*0.5};
        }
        const double next=t+gap/speed*0.9;
        if(next>1)return std::nullopt;
        if(next<=t)break;
        t=next;
    }
    exhausted=true;return std::nullopt;
}
// Balanced interval hierarchy. Leaves retain original shape IDs; query
// results are sorted to preserve the reference contact insertion order.
class BoxIndex {
    struct Node {Aabb bounds;std::size_t begin,end,left{},right{};};
    std::vector<std::size_t> order_;
    std::vector<Node> nodes_;
    std::size_t build(const std::vector<Aabb>& boxes,std::size_t begin,std::size_t end){
        auto bb=boxes[order_[begin]];
        for(auto i=begin+1;i<end;++i)bb=unite(bb,boxes[order_[i]]);
        const auto id=nodes_.size();nodes_.push_back({bb,begin,end,0,0});
        if(end-begin>4){
            const auto span=bb.high-bb.low;
            const unsigned axis=span.x>=span.y&&span.x>=span.z?0u:span.y>=span.z?1u:2u;
            const auto key=[&](std::size_t i){
                const auto& b=boxes[i];
                return axis==0?b.low.x+b.high.x:axis==1?b.low.y+b.high.y:b.low.z+b.high.z;
            };
            const auto mid=begin+(end-begin)/2;
            std::nth_element(order_.begin()+static_cast<std::ptrdiff_t>(begin),order_.begin()+static_cast<std::ptrdiff_t>(mid),order_.begin()+static_cast<std::ptrdiff_t>(end),
                [&](auto a,auto b){const auto x=key(a),y=key(b);return x==y?a<b:x<y;});
            const auto left=build(boxes,begin,mid),right=build(boxes,mid,end);
            nodes_[id].left=left;nodes_[id].right=right;
        }
        return id;
    }
    Aabb refit_node(std::size_t id,const std::vector<Aabb>& boxes){
        auto& n=nodes_[id];
        if(n.end-n.begin<=4){
            auto bb=boxes[order_[n.begin]];
            for(auto i=n.begin+1;i<n.end;++i)bb=unite(bb,boxes[order_[i]]);
            n.bounds=bb;
        }else n.bounds=unite(refit_node(n.left,boxes),refit_node(n.right,boxes));
        return n.bounds;
    }
    void visit(std::size_t id,const Aabb& query,const std::vector<Aabb>& boxes,std::vector<std::size_t>& out,std::size_t& checks)const{
        const auto& n=nodes_[id];++checks;
        if(!overlaps(query,n.bounds))return;
        // A fully contained subtree needs no individual overlap tests.
        // Query still sorts original IDs, preserving solver order.
        if(query.low.x<=n.bounds.low.x&&query.low.y<=n.bounds.low.y&&query.low.z<=n.bounds.low.z&&
           query.high.x>=n.bounds.high.x&&query.high.y>=n.bounds.high.y&&query.high.z>=n.bounds.high.z){
            out.insert(out.end(),order_.begin()+static_cast<std::ptrdiff_t>(n.begin),
                       order_.begin()+static_cast<std::ptrdiff_t>(n.end));
            return;
        }
        if(n.end-n.begin<=4){
            for(auto i=n.begin;i<n.end;++i){++checks;if(overlaps(query,boxes[order_[i]]))out.push_back(order_[i]);}
        }else{visit(n.left,query,boxes,out,checks);visit(n.right,query,boxes,out,checks);}
    }
public:
    void reset(const std::vector<Aabb>& boxes){
        order_.clear();nodes_.clear();
        if(boxes.size()<=8)return;
        order_.reserve(boxes.size());nodes_.reserve(boxes.size()*2);
        for(std::size_t i=0;i<boxes.size();++i)order_.push_back(i);
        build(boxes,0,boxes.size());
    }
    // Topology stores only indices, not addresses or world-space geometry.
    // Refit remains exact even if the body rotates or its shape order changes.
    bool refit(const std::vector<Aabb>& boxes){
        if(nodes_.empty()||boxes.size()!=order_.size())return false;
        refit_node(0,boxes);return true;
    }
    void query(const Aabb& a,const std::vector<Aabb>& boxes,std::vector<std::size_t>& out,std::size_t& checks)const{
        out.clear();
        if(nodes_.empty()||boxes.size()!=order_.size()){
            for(std::size_t i=0;i<boxes.size();++i){++checks;if(overlaps(a,boxes[i]))out.push_back(i);}
        }else{visit(0,a,boxes,out,checks);std::sort(out.begin(),out.end());}
    }
};
struct Compound {
    std::vector<Box> boxes;
    Aabb bounds{};
};
// Shared transform for a single cell; caller supplies valid local index.
inline Box collider_cell(const Body& body,const Pose& pose,std::size_t i,const std::array<Vec3,3>& axes){
    const auto q=pose.rotation;
    auto orientation=axes;
    if(!body.local_axes().empty())for(std::size_t k=0;k<3;++k)orientation[k]=rotate(q,body.local_axes()[i][k]);
    return {pose.center+rotate(q,body.local_cells()[i]),body.local_half_extents()[i],orientation,body.shape_kind()};
}
// Checked direct shape access for support queries; no vector or AABB.
inline std::optional<Box> collider_cell_at(const Body& body,const Pose& pose,std::size_t i){
    if(i>=body.local_cells().size())return std::nullopt;
    const auto q=pose.rotation;
    const std::array<Vec3,3> axes{rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1})};
    return collider_cell(body,pose,i,axes);
}
// Build the compound and optionally retain the exact per-shape bounds
// already computed for its union. Reuse caller-owned storage on CCD clips.
inline void collider_into(Compound& result,const Body& body,const Pose& pose,std::vector<Aabb>* shape_bounds=nullptr){
    result.boxes.clear();result.bounds={};
    result.boxes.reserve(body.local_cells().size());
    if(shape_bounds){shape_bounds->clear();shape_bounds->reserve(body.local_cells().size());}
    const auto q=pose.rotation;
    const std::array<Vec3,3> axes{rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1})};
    for(std::size_t i=0;i<body.local_cells().size();++i){
        const auto b=collider_cell(body,pose,i,axes);
        const auto bb=bounds(b);
        result.bounds=result.boxes.empty()?bb:unite(result.bounds,bb);
        result.boxes.push_back(b);
        if(shape_bounds)shape_bounds->push_back(bb);
    }
}
inline Compound collider_at(const Body& body,const Pose& pose){
    Compound result;collider_into(result,body,pose);return result;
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
    Vec3 surface_velocity{}; // prescribed translation for an infinite-mass obstacle
    Vec3 relative_velocity()const{return (b?b->point_velocity(geometry.point):surface_velocity)-a->point_velocity(geometry.point);}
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
