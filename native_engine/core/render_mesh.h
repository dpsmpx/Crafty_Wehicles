#pragma once
#include "render_scene.h"
#include "material_texture.h"
namespace cv::render {
using UV=std::array<double,2>;
// Stable shader mapping IDs. UVs are authored on unit primitives;
// actual repeat density is derived from the instance half extents.
enum class UvChart : unsigned {none,face_x,face_y,face_z,cylinder_side,cylinder_cap,
    terrain_asphalt,terrain_grass,terrain_gravel,terrain_mud,terrain_ice,terrain_sand,terrain_water};
// Keep the shader chart-to-layer mapping explicit and compile-time checked.
static_assert(static_cast<unsigned>(Material::asphalt)-static_cast<unsigned>(UvChart::terrain_asphalt)==4);
static_assert(static_cast<unsigned>(Material::water)-static_cast<unsigned>(UvChart::terrain_water)==4);
inline UvChart terrain_chart(Surface s){
    switch(s){
        case Surface::asphalt:return UvChart::terrain_asphalt;
        case Surface::grass:return UvChart::terrain_grass;
        case Surface::gravel:return UvChart::terrain_gravel;
        case Surface::mud:return UvChart::terrain_mud;
        case Surface::ice:return UvChart::terrain_ice;
        case Surface::sand:return UvChart::terrain_sand;
    }
    return UvChart::terrain_asphalt;
}
inline double terrain_repeat(UvChart chart){
    switch(chart){
        case UvChart::terrain_asphalt:return 2.0;
        case UvChart::terrain_grass:return 1.5;
        case UvChart::terrain_gravel:return 2.0;
        case UvChart::terrain_mud:return 0.75;
        case UvChart::terrain_ice:return 0.5;
        case UvChart::terrain_sand:return 1.0;
        case UvChart::terrain_water:return 0.25;
        default:return 1.0;
    }
}
inline UV terrain_uv(Vec3 p,UvChart chart){
    const auto repeat=terrain_repeat(chart);return {p.x*repeat,p.z*repeat};
}
struct Vertex {Vec3 position,normal,color;UV uv{};UvChart chart=UvChart::none;float texture_strength=1.0f;};
struct Mesh {
    std::vector<Vertex> vertices;std::vector<std::uint32_t> indices;
    // Optional per-vertex component-local metres and material layer.
    // Only authored compound meshes supply this stream.
    std::vector<std::array<float,4>> baked;
};
inline void triangle(Mesh& mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 color,UV ta={},UV tb={},UV tc={},UvChart chart=UvChart::none){
    auto n=cross(b-a,c-a);const auto l=norm(n);if(l<1e-12)return;
    n=n/l;const auto first=static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.insert(mesh.vertices.end(),{{a,n,color,ta,chart},{b,n,color,tb,chart},{c,n,color,tc,chart}});
    mesh.indices.insert(mesh.indices.end(),{first,first+1,first+2});
}
inline void quad(Mesh& mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 color){
    triangle(mesh,a,b,c,color);triangle(mesh,a,c,d,color);
}
// Unit primitives are reusable; instance transforms scale the geometry.
// Cylinders use the exact same 24-sided ring as collision geometry.
inline Mesh primitive(ShapeKind kind,unsigned cylinder_stride=1){
    Mesh m;const Vec3 color{1,1,1};
    if(kind==ShapeKind::box){
        constexpr std::array<Vec3,3> a{{{1,0,0},{0,1,0},{0,0,1}}};
        for(std::size_t i=0;i<3;++i)for(int sign:{-1,1}){
            const auto n=a[i]*double(sign),u=a[(i+1)%3]*double(sign),v=a[(i+2)%3];
            // Each face has its own UV island. Repeatable tile coordinates
            // have consistent orientation with the face's winding.
            const auto chart=static_cast<UvChart>(static_cast<unsigned>(UvChart::face_x)+i);
            triangle(m,n-u-v,n+u-v,n+u+v,color,{0,0},{1,0},{1,1},chart);
            triangle(m,n-u-v,n+u+v,n-u+v,color,{0,0},{1,1},{0,1},chart);
        }
    }else{
        const auto& r=prism_ring();
        const std::size_t stride=cylinder_stride==2?2:1;
        for(std::size_t i=0;i<r.size();i+=stride){
            auto a=r[i],b=r[(i+stride)%r.size()];
            auto lo=a+Vec3{0,-1,0},hi=a+Vec3{0,1,0},next_lo=b+Vec3{0,-1,0},next_hi=b+Vec3{0,1,0};
            // The duplicated seam uses U=0 and U=4 (integer repeats),
            // not a discontinuous interpolation across a single triangle.
            const double u0=4.0*i/r.size(),u1=4.0*(i+stride)/r.size();
            triangle(m,lo,hi,next_hi,color,{u0,0},{u0,1},{u1,1},UvChart::cylinder_side);
            triangle(m,lo,next_hi,next_lo,color,{u0,0},{u1,1},{u1,0},UvChart::cylinder_side);
            const auto cap=[](Vec3 p){return UV{0.5+0.5*p.x,0.5+0.5*p.z};};
            triangle(m,{0,1,0},next_hi,hi,color,{0.5,0.5},cap(next_hi),cap(hi),UvChart::cylinder_cap);
            triangle(m,{0,-1,0},lo,next_lo,color,{0.5,0.5},cap(lo),cap(next_lo),UvChart::cylinder_cap);
        }
    }
    return m;
}
// Merge identical GPU vertices, not positions alone: flat normals,
// UV seams, charts and colors must stay distinct. The key uses exactly
// the float attributes uploaded by GLES. Index order and triangles stay.
inline std::array<float,13> gpu_vertex_key(const Vertex& v){
    return {float(v.position.x),float(v.position.y),float(v.position.z),
        float(v.normal.x),float(v.normal.y),float(v.normal.z),
        float(v.color.x),float(v.color.y),float(v.color.z),
        float(v.uv[0]),float(v.uv[1]),float(v.chart),v.texture_strength};
}
inline Mesh indexed_primitive(ShapeKind kind,unsigned cylinder_stride=1){
    const auto source=primitive(kind,cylinder_stride);
    Mesh result;result.indices.reserve(source.indices.size());
    std::map<std::array<float,13>,std::uint32_t> seen;
    for(const auto index:source.indices){
        const auto& v=source.vertices[index];
        const auto [it,inserted]=seen.emplace(gpu_vertex_key(v),static_cast<std::uint32_t>(result.vertices.size()));
        if(inserted)result.vertices.push_back(v);
        result.indices.push_back(it->second);
    }
    return result;
}
struct PackedInstance {
    // Column-major affine matrix, normal inverse-scale matrix supplied
    // separately so non-uniform beam scale preserves lighting.
    std::array<float,16> model{};
    std::array<float,9> normal{};
    std::array<float,3> color{};
    float material{}; // exact integer layer encoded as float for GLES attributes
    bool operator==(const PackedInstance&)const=default;
};
inline PackedInstance pack(const Instance& i,Material material=Material::legacy){
    PackedInstance p;const auto& b=i.shape;
    const std::array<double,3> h{b.half.x,b.half.y,b.half.z};
    for(std::size_t k=0;k<3;++k){
        const auto a=b.axes[k];const std::array<double,3> values{a.x,a.y,a.z};
        for(std::size_t j=0;j<3;++j){
            p.model[k*4+j]=static_cast<float>(values[j]*h[k]);
            p.normal[k*3+j]=static_cast<float>(values[j]/h[k]);
        }
    }
    p.model[12]=static_cast<float>(b.center.x);p.model[13]=static_cast<float>(b.center.y);p.model[14]=static_cast<float>(b.center.z);p.model[15]=1;
    p.color={static_cast<float>(i.color.x),static_cast<float>(i.color.y),static_cast<float>(i.color.z)};
    p.material=static_cast<float>(material);
    return p;
}
// Exact, bounded sparse upload planner. Small gaps may be cheaper to
// transfer than another driver call; dense/fragmented changes upload once.
struct UploadRange {std::size_t first{},count{};};
struct UploadPlan {
    static constexpr std::size_t max_ranges=8;
    std::array<UploadRange,max_ranges> ranges{};
    std::size_t count{},instances{};
};
inline UploadPlan plan_instance_upload(const std::vector<PackedInstance>& resident,
                                       const std::vector<PackedInstance>& next,bool allocation_changed){
    const auto full=[&](){
        UploadPlan p;
        if(!next.empty()){p.ranges[0]={0,next.size()};p.count=1;p.instances=next.size();}
        return p;
    };
    if(next.empty())return {};
    if(allocation_changed)return full();
    // The full-upload decision is monotonic. Once scheduled bytes reach
    // 75%, inspecting more slots cannot change it. An appended tail
    // alone may already satisfy the same threshold.
    const auto dense=next.size()-next.size()/4;
    if(next.size()>resident.size()&&next.size()-resident.size()>=dense)return full();
    UploadPlan p;
    for(std::size_t k=0;k<next.size();++k){
        if(k<resident.size()&&resident[k]==next[k])continue;
        if(p.count){
            auto& prev=p.ranges[p.count-1];
            const auto end=prev.first+prev.count;
            if(k-end<=2){
                const auto add=k+1-end;prev.count+=add;p.instances+=add;
                if(p.instances>=dense)return full();
                continue;
            }
        }
        if(p.count==UploadPlan::max_ranges)return full();
        p.ranges[p.count++]={k,1};++p.instances;
        if(p.instances>=dense)return full();
    }
    return p;
}
// Mirror exactly the ranges scheduled for GPU upload, retaining the
// unchanged prefix and capacity. Caller validates the complete plan first.
inline void update_resident(std::vector<PackedInstance>& resident,const std::vector<PackedInstance>& next,const UploadPlan& plan){
    if(plan.count==1&&plan.ranges[0].first==0&&plan.ranges[0].count==next.size()){
        resident.assign(next.begin(),next.end());
        return;
    }
    // Append directly from the validated source, instead of zero-filling
    // every new slot and then writing it again. Existing slots are still
    // copied only when scheduled for upload.
    const auto overlap=std::min(resident.size(),next.size());
    if(next.size()>resident.size())
        resident.insert(resident.end(),next.begin()+overlap,next.end());
    else resident.resize(next.size());
    for(std::size_t k=0;k<plan.count;++k){
        const auto range=plan.ranges[k];
        if(range.first>=overlap)continue;
        std::copy_n(next.begin()+range.first,std::min(range.count,overlap-range.first),resident.begin()+range.first);
    }
}
// Explicit group ranges are emitted only for approved solid catalog
// parts. The source remains full detail for picking and other consumers.
struct BoxLodGroup {std::size_t first{},count{};PackedInstance proxy;bool standard_block{};};
struct Batches {
    std::vector<PackedInstance> boxes,cylinders;
    std::vector<BoxLodGroup> box_lod;
};
// A conservative homogeneous frustum test on the enclosing unit box.
// Works for cylinders as well as boxes; testing the larger box can only
// retain extra instances. Use a relative margin for float shader rounding.
struct ClipPlane {std::array<double,4> v{};};
using ClipPlanes=std::array<ClipPlane,6>;
inline ClipPlanes clip_planes(const std::array<float,16>& vp){
    ClipPlanes planes{};
    for(unsigned axis=0;axis<3;++axis)for(unsigned side=0;side<2;++side){
        const double sign=side?1:-1;
        auto& p=planes[axis*2+side].v;
        for(unsigned k=0;k<4;++k)p[k]=double(vp[k*4+3])+sign*double(vp[k*4+axis]);
    }
    return planes;
}
inline bool valid_instance_attributes(const PackedInstance& p){
    for(float v:p.model)if(!std::isfinite(v))return false;
    for(float v:p.normal)if(!std::isfinite(v))return false;
    for(float v:p.color)if(!std::isfinite(v))return false;
    return std::isfinite(p.material)&&p.material>=0&&p.material<material_layers&&std::floor(p.material)==p.material;
}
inline bool outside_detailed_frustum(const PackedInstance& p,const ClipPlanes& planes){
    if(!(p.material>=1&&p.material<material_layers))return false;
    const auto& m=p.model;
    // Only the affine transforms emitted by pack() are eligible.
    if(m[3]!=0||m[7]!=0||m[11]!=0||m[15]!=1)return false;
    for(const auto& plane:planes){
        const auto& v=plane.v;
        const auto component=[&](unsigned k){
            return v[0]*m[k*4]+v[1]*m[k*4+1]+v[2]*m[k*4+2]+v[3]*m[k*4+3];
        };
        const auto center=component(3);
        const auto radius=std::abs(component(0))+std::abs(component(1))+std::abs(component(2));
        if(!(center+radius<0))continue;
        // Bound cancellation in the float VP * model multiplication,
        // not just the possibly small result after cancellation.
        double magnitude=0;
        for(unsigned k=0;k<4;++k)for(unsigned j=0;j<4;++j)
            magnitude+=std::abs(v[j]*double(m[k*4+j]));
        if(std::isfinite(center)&&std::isfinite(radius)&&std::isfinite(magnitude)&&
           center+radius<-(1e-5+1e-5*magnitude))
            return valid_instance_attributes(p);
    }
    return false;
}
inline constexpr std::size_t min_frustum_batch=32;
// Preserve stable ordering and leave the original vector untouched.
// No copies for small batches or when nothing can be safely rejected.
inline const std::vector<PackedInstance>& visible_detailed_instances(
    const std::vector<PackedInstance>& source,const ClipPlanes& planes,
    std::vector<PackedInstance>& visible){
    visible.clear();
    if(source.size()<min_frustum_batch)return source;
    std::size_t first=0;
    while(first<source.size()&&!outside_detailed_frustum(source[first],planes))++first;
    if(first==source.size())return source;
    visible.reserve(source.size());
    visible.insert(visible.end(),source.begin(),source.begin()+first);
    for(std::size_t k=first+1;k<source.size();++k)
        if(!outside_detailed_frustum(source[k],planes))visible.push_back(source[k]);
    return visible;
}
// Conservative projected extent of the entire oriented instance box.
// Only detailed material cylinders can use the 12-sided GPU mesh.
// Near-plane intersections, invalid transforms and large components
// stay on the original mesh. This never changes physics or snapshots.
inline bool small_detailed_cylinder(const PackedInstance& p,const std::array<float,16>& vp,int width,int height,double threshold=12){
    if(!(p.material>=1&&p.material<material_layers)||width<=0||height<=0)return false;
    const auto& m=p.model;
    const auto row=[&](unsigned j,unsigned k){
        double v=0;for(unsigned n=0;n<4;++n)v+=double(vp[n*4+j])*m[k*4+n];
        return v;
    };
    const auto w=row(3,3);
    const auto extent=[&](unsigned j){return std::abs(row(j,0))+std::abs(row(j,1))+std::abs(row(j,2));};
    const auto dw=extent(3),near_w=w-dw;
    if(!std::isfinite(near_w)||near_w<=1e-5)return false;
    const auto x=row(0,3)/w,y=row(1,3)/w;
    const auto px=(extent(0)+std::abs(x)*dw)/near_w*width;
    const auto py=(extent(1)+std::abs(y)*dw)/near_w*height;
    // Keep objects intersecting near plane on the full mesh.
    const auto near_z=row(2,3)+w;
    if(!(near_z>extent(2)+dw))return false;
    return std::isfinite(px)&&std::isfinite(py)&&px<=threshold&&py<=threshold;
}
inline constexpr std::size_t min_cylinder_lod_batch=8;
inline bool partition_cylinder_lod(const std::vector<PackedInstance>& source,const std::array<float,16>& vp,int width,int height,
                                   std::vector<PackedInstance>& full,std::vector<PackedInstance>& small){
    full.clear();small.clear();
    if(source.size()<min_cylinder_lod_batch)return false;
    // Before the extra draw is justified, remember only indices. Avoid
    // copying the entire source batch on the common close-view fallback.
    std::array<std::size_t,min_cylinder_lod_batch> first{};
    std::size_t found=0,k=0;
    for(;k<source.size();++k){
        if(!small_detailed_cylinder(source[k],vp,width,height))continue;
        first[found++]=k;
        if(found==first.size())break;
    }
    if(found<first.size())return false;
    std::size_t cursor=0;
    for(auto index:first){
        full.insert(full.end(),source.begin()+cursor,source.begin()+index);
        small.push_back(source[index]);cursor=index+1;
    }
    for(;cursor<source.size();++cursor)
        (small_detailed_cylinder(source[cursor],vp,width,height)?small:full).push_back(source[cursor]);
    return true;
}
// Conservative whole-part screen LOD. Only a group created by batches()
// can replace its constituent boxes; no generic small-box deletion.
inline constexpr double solid_box_lod_pixels=6;
inline const std::vector<PackedInstance>& select_box_lod(const Batches& b,
    const std::array<float,16>& vp,int width,int height,std::vector<PackedInstance>& out,
    std::vector<PackedInstance>* merged=nullptr){
    out.clear();
    if(merged)merged->clear();
    if(b.box_lod.empty())return b.boxes;
    // Validate ranges before using them: stale or malformed group metadata
    // must not suppress arbitrary elements or overflow an index.
    std::size_t previous_end=0;
    for(const auto& g:b.box_lod){
        if(g.count<2||g.first<previous_end||g.first>b.boxes.size()||
           g.count>b.boxes.size()-g.first)return b.boxes;
        previous_end=g.first+g.count;
    }
    const auto coarse=[&](const BoxLodGroup& g){return small_detailed_cylinder(g.proxy,vp,width,height,solid_box_lod_pixels);};
    const auto valid_group=[&](const BoxLodGroup& g){
        if(!valid_instance_attributes(g.proxy))return false;
        for(auto k=g.first;k<g.first+g.count;++k)
            if(b.boxes[k].material<1||!valid_instance_attributes(b.boxes[k]))return false;
        return true;
    };
    // The original source remains available for small batches and for
    // any unsupported geometry. Do not introduce a draw for <8 blocks.
    std::size_t eligible=0;
    if(merged)for(const auto& g:b.box_lod)
        if(g.standard_block&&g.count==7&&!coarse(g)&&valid_group(g))++eligible;
    std::size_t copied=0;bool reduced=false;
    for(const auto& g:b.box_lod){
        const bool low=coarse(g);
        const bool combine=!low&&merged&&eligible>=8&&g.standard_block&&g.count==7;
        if((!low&&!combine)||!valid_group(g))continue;
        if(!reduced){out.reserve(b.boxes.size());reduced=true;}
        out.insert(out.end(),b.boxes.begin()+copied,b.boxes.begin()+g.first);
        if(combine)merged->push_back(g.proxy);else out.push_back(g.proxy);
        copied=g.first+g.count;
    }
    if(!reduced)return b.boxes;
    out.insert(out.end(),b.boxes.begin()+copied,b.boxes.end());
    return out;
}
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
            front({0,0.16,0.23},0.10,0.22,metal);
            front({0,0.16,0.46},0.14,0.018,dark);
            front({0,0.16,0.479},0.07,0.004,glow,Material::glass);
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
inline void batches_into(Batches& result,const Scene& scene,std::size_t extra_boxes=0,bool detailed=false,std::size_t extra_cylinders=0){
    result.boxes.clear();result.cylinders.clear();result.box_lod.clear();
    const auto boxes=static_cast<std::size_t>(std::count_if(scene.instances.begin(),scene.instances.end(),
        [](const Instance& i){return i.shape.kind==ShapeKind::box;}));
    result.boxes.reserve(boxes+extra_boxes);
    result.cylinders.reserve(scene.instances.size()-boxes+extra_cylinders);
    for(const auto& i:scene.instances){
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
// Identical world-space UV phase across cell/chunk/LOD boundaries.
inline void terrain_triangle(Mesh& m,Vec3 a,Vec3 b,Vec3 c,Vec3 color,UvChart chart){
    triangle(m,a,b,c,color,terrain_uv(a,chart),terrain_uv(b,chart),terrain_uv(c,chart),chart);
}
// Terrain geometry uses the exact heightfield diagonal and per-cell material.
inline void append_terrain_cell(Mesh& m,const Ground& g,double x,double z,double s){
    const auto point=[&](double px,double pz){return Vec3{px,g.sample({px,0,pz}).height,pz};};
    const auto a=point(x,z),b=point(x+s,z),c=point(x,z+s),d=point(x+s,z+s);
    const auto surface=g.sample({x+s*0.5,0,z+s*0.5}).surface;
    const auto color=surface_color(surface);const auto chart=terrain_chart(surface);
    terrain_triangle(m,a,c,b,color,chart);terrain_triangle(m,d,b,c,color,chart);
}
// All grid mesh variants use the exact same coordinate expression and
// stored height at a vertex, even for non-binary spacing and large origins.
inline Vec3 terrain_grid_vertex(const Ground& g,std::size_t x,std::size_t z){
    const auto& f=*g.field;
    return {f.x_origin()+double(x)*f.spacing(),f.heights()[z*f.width()+x]+g.height,f.z_origin()+double(z)*f.spacing()};
}
// Presentation-only wetness; physical water queries and Surface stay
// authoritative. A region's dry rectangle is not itself a water source.
// At most four water regions and 17 bounded probes per nearby region.
inline constexpr double bank_wet_distance=1.5,bank_wet_height=0.75;
inline double terrain_smooth(double t){t=std::clamp(t,0.0,1.0);return t*t*(3-2*t);}
inline double terrain_wetness(const Ground& g,Vec3 p){
    if(g.water.empty()||!g.field||!finite(p))return 0;
    double wet=0;
    for(const auto& w:g.water){
        const double x=std::clamp(p.x,w.x_min,w.x_max),z=std::clamp(p.z,w.z_min,w.z_max);
        const double horizontal=std::hypot(p.x-x,p.z-z),above=std::max(0.0,p.y-w.level);
        if(horizontal>=bank_wet_distance||above>=bank_wet_height)continue;
        double distance=bank_wet_distance;
        const auto probe=[&](double px,double pz){
            px=std::clamp(px,w.x_min,w.x_max);pz=std::clamp(pz,w.z_min,w.z_max);
            const double d=std::hypot(p.x-px,p.z-pz);
            if(d<distance&&g.sample({px,0,pz}).height<w.level-min_water_depth)distance=d;
        };
        probe(x,z);
        if(distance>horizontal){
            // Search toward the wet side, including diagonal directions.
            // This is a bounded visual approximation, not shoreline physics.
            constexpr std::array<std::array<double,2>,8> dirs{{{{1,0}},{{-1,0}},{{0,1}},{{0,-1}},{{0.7071067811865476,0.7071067811865476}},{{-0.7071067811865476,0.7071067811865476}},{{0.7071067811865476,-0.7071067811865476}},{{-0.7071067811865476,-0.7071067811865476}}}};
            for(const auto& d:dirs){
                probe(x+d[0]*bank_wet_distance*0.5,z+d[1]*bank_wet_distance*0.5);
                probe(x+d[0]*bank_wet_distance*0.95,z+d[1]*bank_wet_distance*0.95);
            }
        }
        wet=std::max(wet,(1-terrain_smooth(distance/bank_wet_distance))*(1-terrain_smooth(above/bank_wet_height)));
    }
    return wet;
}
inline double wet_darkening(Surface s){
    switch(s){
        case Surface::sand:return 0.34;
        case Surface::gravel:return 0.27;
        case Surface::mud:return 0.22;
        case Surface::grass:return 0.13;
        case Surface::asphalt:return 0.16;
        case Surface::ice:return 0.06;
    }
    return 0;
}
struct TerrainVertexStyle {Vec3 color{};float texture_strength=1.0f;};
// Average the incident cell colors at each shared grid vertex. The
// result depends on the global grid, not the current chunk/triangle.
// The chart still comes from the actual physical cell. Fade its texture
// contrast to zero at a mixed vertex, so different tiles meet seamlessly.
inline TerrainVertexStyle terrain_grid_style(const Ground& g,std::size_t x,std::size_t z){
    const auto& f=*g.field;
    const auto p=terrain_grid_vertex(g,x,z);
    const double wet=terrain_wetness(g,p);
    Vec3 sum{};unsigned count=0;unsigned mask=0;
    for(std::size_t iz=z?z-1:0;iz<=z&&iz+1<f.depth();++iz)
        for(std::size_t ix=x?x-1:0;ix<=x&&ix+1<f.width();++ix){
            const auto s=f.materials().empty()?g.sample({f.x_origin()+(double(ix)+0.5)*f.spacing(),0,f.z_origin()+(double(iz)+0.5)*f.spacing()}).surface:
                f.materials()[iz*(f.width()-1)+ix];
            sum=sum+surface_color(s)*(1-wet*wet_darkening(s));
            mask|=1u<<static_cast<unsigned>(s);++count;
        }
    if(!count)return {surface_color(g.sample(p).surface),1.0f};
    return {sum/double(count),(mask&(mask-1u))?0.0f:1.0f};
}
inline void styled_terrain_triangle(Mesh& m,Vec3 a,Vec3 b,Vec3 c,
    TerrainVertexStyle sa,TerrainVertexStyle sb,TerrainVertexStyle sc,UvChart chart){
    const auto first=m.vertices.size();
    terrain_triangle(m,a,b,c,sa.color,chart);
    if(m.vertices.size()!=first+3)return;
    const std::array<TerrainVertexStyle,3> styles{sa,sb,sc};
    for(std::size_t i=0;i<styles.size();++i){
        m.vertices[first+i].color=styles[i].color;
        m.vertices[first+i].texture_strength=styles[i].texture_strength;
    }
}
// Clip each original terrain triangle against the finite footprint and
// the horizontal water plane. Intersections retain the terrain height
// until projection, so the waterline follows the exact collision mesh.
inline void append_water_triangle(Mesh& m,const WaterRegion& w,Vec3 a,Vec3 b,Vec3 c){
    if(std::min({a.y,b.y,c.y})>=w.level-min_water_depth)return;
    std::array<Vec3,8> polygon{a,b,c},next{};
    std::size_t count=3;
    const auto clip=[&](auto distance){
        if(!count)return;
        std::size_t n=0;
        for(std::size_t i=0;i<count;++i){
            auto p=polygon[i],q=polygon[(i+1)%count];
            auto dp=distance(p),dq=distance(q);
            if(dp>=0)next[n++]=p;
            if((dp<0&&dq>0)||(dp>0&&dq<0)){
                // Consistent arithmetic on a shared edge regardless of winding.
                if(p.x>q.x||(p.x==q.x&&p.z>q.z)){std::swap(p,q);std::swap(dp,dq);}
                next[n++]=p+(q-p)*(dp/(dp-dq));
            }
        }
        polygon=next;count=n;
    };
    clip([&](Vec3 p){return p.x-w.x_min;});clip([&](Vec3 p){return w.x_max-p.x;});
    clip([&](Vec3 p){return p.z-w.z_min;});clip([&](Vec3 p){return w.z_max-p.z;});
    clip([&](Vec3 p){return w.level-min_water_depth-p.y;});
    if(count<3)return;
    const auto position=[&](Vec3 p){return Vec3{p.x,w.level,p.z};};
    const auto color=[&](Vec3 p){
        const double t=std::clamp((w.level-p.y)/3,0.0,1.0);
        return Vec3{0.20,0.62,0.69}*(1-t)+Vec3{0.035,0.22,0.40}*t;
    };
    for(std::size_t i=1;i+1<count;++i){
        const auto first=m.vertices.size();
        terrain_triangle(m,position(polygon[0]),position(polygon[i]),position(polygon[i+1]),color(polygon[0]),UvChart::terrain_water);
        if(m.vertices.size()==first+3){m.vertices[first+1].color=color(polygon[i]);m.vertices[first+2].color=color(polygon[i+1]);}
    }
}
inline void append_terrain_grid_cell(Mesh& m,const Ground& g,std::size_t x,std::size_t z){
    const auto& f=*g.field;
    const auto a=terrain_grid_vertex(g,x,z),b=terrain_grid_vertex(g,x+1,z),
        c=terrain_grid_vertex(g,x,z+1),d=terrain_grid_vertex(g,x+1,z+1);
    const auto surface=g.sample({f.x_origin()+(double(x)+0.5)*f.spacing(),0,f.z_origin()+(double(z)+0.5)*f.spacing()}).surface;
    const auto chart=terrain_chart(surface);
    const auto sa=terrain_grid_style(g,x,z),sb=terrain_grid_style(g,x+1,z),
        sc=terrain_grid_style(g,x,z+1),sd=terrain_grid_style(g,x+1,z+1);
    styled_terrain_triangle(m,a,c,b,sa,sc,sb,chart);
    styled_terrain_triangle(m,d,b,c,sd,sb,sc,chart);
    for(const auto& w:g.water){
        if(b.x<=w.x_min||a.x>=w.x_max||c.z<=w.z_min||a.z>=w.z_max)continue;
        append_water_triangle(m,w,a,c,b);append_water_triangle(m,w,d,b,c);
    }
}
// Flat maps use an explicit render extent; physics outside remains infinite.
inline std::optional<Mesh> terrain_mesh(const Ground& g,double flat_half_extent=32){
    if(!g.valid()||!std::isfinite(flat_half_extent)||flat_half_extent<=0||flat_half_extent>10000)return std::nullopt;
    Mesh m;
    if(g.field){
        if(g.field->width()<2||g.field->depth()<2)return std::nullopt;
        for(std::size_t z=0;z+1<g.field->depth();++z)for(std::size_t x=0;x+1<g.field->width();++x)
            append_terrain_grid_cell(m,g,x,z);
    }else append_terrain_cell(m,g,-flat_half_extent,-flat_half_extent,2*flat_half_extent);
    return m;
}
struct TerrainBounds {Vec3 lower{},upper{};};
struct PlantInstance {PlantKind kind{};PackedInstance transform;};
enum PlantMeshSlot : unsigned {trunk_near,trunk_reduced,canopy_near,canopy_reduced,bush_near,bush_reduced,grass_near,plant_mesh_count};
struct TerrainChunk {
    Mesh mesh;TerrainBounds bounds;std::optional<Mesh> coarse{};double lod_error{};
    // Baked meshes remain a CPU reference, not uploaded by the instanced path.
    Mesh vegetation{},vegetation_far{};TerrainBounds vegetation_bounds{};
    std::vector<PlantInstance> plants{};
};
inline constexpr std::size_t terrain_chunk_cells=16;
inline constexpr std::size_t max_terrain_chunks=64;
inline TerrainBounds terrain_bounds(const Mesh& mesh){
    if(mesh.vertices.empty())return {};
    TerrainBounds b{mesh.vertices.front().position,mesh.vertices.front().position};
    for(const auto& v:mesh.vertices){
        const auto p=v.position;
        b.lower={std::min(b.lower.x,p.x),std::min(b.lower.y,p.y),std::min(b.lower.z,p.z)};
        b.upper={std::max(b.upper.x,p.x),std::max(b.upper.y,p.y),std::max(b.upper.z,p.z)};
    }
    return b;
}
// Original low-poly plant geometry; no texture assets, alpha sorting,
// colliders or per-frame CPU generation. Far meshes remove grass and
// simplify conifers/bushes while retaining their approximate silhouettes.
inline void append_plant(Mesh& mesh,Vec3 p,const Plant& plant,bool reduced){
    const double scale=plant_scale(plant);
    const double phase=double(plant.variant)*0.39;
    const Vec3 bark{0.25,0.14,0.07};
    const Vec3 green{0.12+0.006*plant.variant,0.31+0.009*plant.variant,0.09+0.003*plant.variant};
    const auto ring=[&](unsigned i,unsigned n,double y,double radius){
        const double a=phase+2*std::acos(-1.0)*i/n;
        return p+Vec3{std::cos(a)*radius*scale,y*scale,std::sin(a)*radius*scale};
    };
    const auto cone=[&](unsigned n,double lo,double hi,double radius,Vec3 color){
        const auto tip=p+Vec3{0,hi*scale,0},bottom=p+Vec3{0,lo*scale,0};
        for(unsigned i=0;i<n;++i){
            const auto a=ring(i,n,lo,radius),b=ring((i+1)%n,n,lo,radius);
            triangle(mesh,a,tip,b,color);
            triangle(mesh,bottom,a,b,color*0.76);
        }
    };
    if(plant.kind==PlantKind::tree||solid_tree(plant)){
        const unsigned n=reduced?4:6;
        // Physical trunks are already rendered in authoritative scene
        // snapshots, even when decorative vegetation is disabled.
        if(!solid_tree(plant))for(unsigned i=0;i<n;++i){
            const auto a=ring(i,n,-0.15,0.19),b=ring((i+1)%n,n,-0.15,0.19);
            const auto c=ring((i+1)%n,n,2.1,0.13),d=ring(i,n,2.1,0.13);
            quad(mesh,a,d,c,b,bark);
        }
        cone(n,1.35,5.3,1.48,green);
        if(!reduced)cone(n,2.6,6.1,1.02,green*1.14);
        else cone(n,3.3,6.1,0.68,green*1.14);
    }else if(plant.kind==PlantKind::bush){
        const unsigned n=reduced?4:6;
        const auto top=p+Vec3{0,1.25*scale,0},bottom=p+Vec3{0,-0.15*scale,0};
        for(unsigned i=0;i<n;++i){
            const auto a=ring(i,n,0.48,0.82),b=ring((i+1)%n,n,0.48,0.82);
            triangle(mesh,a,top,b,green*1.18);triangle(mesh,bottom,a,b,green);
        }
    }else if(!reduced){
        for(unsigned i=0;i<5;++i){
            const double a=phase+i*2.399963;
            const Vec3 d{std::cos(a),0,std::sin(a)},side{-d.z,0,d.x};
            const auto root=p+d*(0.12*scale);
            const auto l=root-side*(0.09*scale),r=root+side*(0.09*scale);
            const auto tip=root+d*(0.32*scale)+Vec3{0,(0.32+0.045*i)*scale,0};
            triangle(mesh,l,tip,r,green*1.45);triangle(mesh,r,tip,l,green*1.45);
        }
    }
}
// Seven prototypes, independent of plant count and variant. Geometry
// is generated in local metres for variant zero, then scaled/rotated by
// the instance. Separate bark and foliage so the old colors remain exact.
inline Mesh plant_prototype(PlantMeshSlot slot){
    Mesh m;
    const bool reduced=slot==trunk_reduced||slot==canopy_reduced||slot==bush_reduced;
    if(slot==trunk_near||slot==trunk_reduced){
        Mesh tree;append_plant(tree,{},{PlantKind::tree,0,0,0},reduced);
        const std::size_t vertices=(reduced?8u:12u)*3u;
        m.vertices.assign(tree.vertices.begin(),tree.vertices.begin()+vertices);
        m.indices.assign(tree.indices.begin(),tree.indices.begin()+vertices);
    }else if(slot==canopy_near||slot==canopy_reduced)append_plant(m,{},{PlantKind::solid_tree,0,0,0},reduced);
    else if(slot==bush_near||slot==bush_reduced)append_plant(m,{},{PlantKind::bush,0,0,0},reduced);
    else if(slot==grass_near)append_plant(m,{},{PlantKind::grass,0,0,0},false);
    // Per-face local metre projection, dominant normal axis avoids
    // collapsed UVs on vertical foliage; repeat via existing sampler.
    for(auto& v:m.vertices){
        const auto n=v.normal,p=v.position;
        if(std::abs(n.y)>=std::max(std::abs(n.x),std::abs(n.z)))v.uv={p.x*2,p.z*2};
        else if(std::abs(n.x)>=std::abs(n.z))v.uv={p.z*2,p.y*2};
        else v.uv={p.x*2,p.y*2};
    }
    return m;
}
inline PlantInstance plant_instance(Vec3 p,const Plant& plant){
    const double scale=plant_scale(plant)/plant_scale({PlantKind::tree,0,0,0});
    const double phase=0.39*plant.variant,c=std::cos(phase),s=std::sin(phase);
    Instance i;i.shape={p,{scale,scale,scale},{{{c,0,s},{0,1,0},{-s,0,c}}}};
    i.color={(0.12+0.006*plant.variant)/0.12,(0.31+0.009*plant.variant)/0.31,(0.09+0.003*plant.variant)/0.09};
    return {plant.kind,pack(i,Material::foliage)};
}
inline unsigned plant_triangles(PlantKind kind,bool reduced){
    switch(kind){
        case PlantKind::tree:return reduced?24:36;
        case PlantKind::solid_tree:return reduced?16:24;
        case PlantKind::bush:return reduced?8:12;
        case PlantKind::grass:return reduced?0:10;
    }
    return 0;
}
inline void append_plant_instances(std::array<std::vector<PackedInstance>,plant_mesh_count>& batches,const PlantInstance& plant,bool reduced){
    if(plant.kind==PlantKind::tree){
        auto trunk=plant.transform;trunk.color={1,1,1};trunk.material=static_cast<float>(Material::wood);
        batches[reduced?trunk_reduced:trunk_near].push_back(trunk);
    }
    if(plant.kind==PlantKind::tree||plant.kind==PlantKind::solid_tree)batches[reduced?canopy_reduced:canopy_near].push_back(plant.transform);
    else if(plant.kind==PlantKind::bush)batches[reduced?bush_reduced:bush_near].push_back(plant.transform);
    else if(plant.kind==PlantKind::grass&&!reduced)batches[grass_near].push_back(plant.transform);
}
inline TerrainBounds plant_bounds(Vec3 p,const Plant& plant){
    const double s=plant_scale(plant);
    const bool tree=plant.kind==PlantKind::tree||solid_tree(plant);
    const double radius=(tree?1.48:plant.kind==PlantKind::bush?0.82:0.6)*s;
    const double height=(tree?6.1:plant.kind==PlantKind::bush?1.25:0.5)*s;
    return {p+Vec3{-radius,-0.15*s,-radius},p+Vec3{radius,height,radius}};
}
inline void attach_vegetation(TerrainChunk& chunk,const Ground& g,std::size_t x,std::size_t z,std::size_t ex,std::size_t ez,bool bake=true){
    if(!g.vegetation||!g.field)return;
    const auto nx=g.field->width()-1,nz=g.field->depth()-1;
    for(const auto& plant:g.vegetation->plants()){
        const auto ix=std::min(nx-1,std::size_t(plant.u)*nx/plant_coordinate_max);
        const auto iz=std::min(nz-1,std::size_t(plant.v)*nz/plant_coordinate_max);
        if(ix<x||ix>=ex||iz<z||iz>=ez)continue;
        const auto p=plant_position(g,plant);
        if(!plant_visible_on_ground(g,p))continue;
        if(bake){append_plant(chunk.vegetation,p,plant,false);append_plant(chunk.vegetation_far,p,plant,true);}
        const auto bounds=plant_bounds(p,plant);
        auto& b=chunk.vegetation_bounds;
        if(chunk.plants.empty())b=bounds;
        else{
            b.lower={std::min(b.lower.x,bounds.lower.x),std::min(b.lower.y,bounds.lower.y),std::min(b.lower.z,bounds.lower.z)};
            b.upper={std::max(b.upper.x,bounds.upper.x),std::max(b.upper.y,bounds.upper.y),std::max(b.upper.z,bounds.upper.z)};
        }
        chunk.plants.push_back(plant_instance(p,plant));
    }
}
inline bool vegetation_far_allowed(const TerrainBounds& b,const std::array<float,16>& vp){
    for(auto v:vp)if(!std::isfinite(v))return false;
    const Vec3 w{vp[3],vp[7],vp[11]};
    if(std::abs(norm(w)-1)>1e-3)return false;
    const double min_depth=w.x*(w.x>=0?b.lower.x:b.upper.x)+w.y*(w.y>=0?b.lower.y:b.upper.y)+
        w.z*(w.z>=0?b.lower.z:b.upper.z)+vp[15];
    return std::isfinite(min_depth)&&min_depth>=100;
}
// A conservative world-space AABB test. Keep intersecting chunks, including
// near-plane and boundary cases; invalid view data never rejects terrain.
inline bool terrain_outside_frustum(const TerrainBounds& b,const ClipPlanes& planes){
    if(!finite(b.lower)||!finite(b.upper)||b.lower.x>b.upper.x||b.lower.y>b.upper.y||b.lower.z>b.upper.z)return false;
    for(const auto& p:planes)for(auto x:p.v)if(!std::isfinite(x))return false;
    for(const auto& p:planes){
        const auto& v=p.v;
        const double x=v[0]>=0?b.upper.x:b.lower.x;
        const double y=v[1]>=0?b.upper.y:b.lower.y;
        const double z=v[2]>=0?b.upper.z:b.lower.z;
        const double support=v[0]*x+v[1]*y+v[2]*z+v[3];
        const double magnitude=std::abs(v[0])*std::max(std::abs(b.lower.x),std::abs(b.upper.x))+
            std::abs(v[1])*std::max(std::abs(b.lower.y),std::abs(b.upper.y))+
            std::abs(v[2])*std::max(std::abs(b.lower.z),std::abs(b.upper.z))+std::abs(v[3]);
        if(std::isfinite(support)&&std::isfinite(magnitude)&&support<-(1e-5+1e-5*magnitude))return true;
    }
    return false;
}
// Conservative projected vertical displacement bound in pixels. The view
// matrix is perspective with unit camera-forward row; orthographic or
// invalid input stays full resolution. No per-frame geometry generation.
inline bool terrain_lod_allowed(const TerrainBounds& b,const std::array<float,16>& vp,int width,int height,double error){
    if(width<=0||height<=0||!std::isfinite(error)||error<0||error>0.4||
       !finite(b.lower)||!finite(b.upper)||b.lower.x>b.upper.x||b.lower.y>b.upper.y||b.lower.z>b.upper.z)return false;
    for(float v:vp)if(!std::isfinite(v))return false;
    const Vec3 w_axis{vp[3],vp[7],vp[11]};
    if(std::abs(norm(w_axis)-1)>1e-3)return false;
    const auto center=(b.lower+b.upper)*0.5,half=(b.upper-b.lower)*0.5;
    const auto interval=[&](unsigned row){
        const Vec3 axis{vp[row],vp[4+row],vp[8+row]};
        const double mid=dot(axis,center)+vp[12+row];
        const double radius=std::abs(axis.x)*half.x+std::abs(axis.y)*half.y+std::abs(axis.z)*half.z;
        return std::array<double,2>{mid-radius,mid+radius};
    };
    const auto w=interval(3);
    const double dw=std::abs(double(vp[7]))*error;
    // Keep an entire near chunk full; no transition or near-plane skirt.
    if(!std::isfinite(w[0])||w[0]-dw<36)return false;
    const auto pixels=[&](unsigned row,int size){
        const auto v=interval(row);
        const double max_ndc=std::max(std::abs(v[0]),std::abs(v[1]))/w[0];
        return (std::abs(double(vp[4+row]))*error+max_ndc*dw)/(w[0]-dw)*size*0.5;
    };
    const auto px=pixels(0,width),py=pixels(1,height);
    return std::isfinite(px)&&std::isfinite(py)&&std::hypot(px,py)<=1.0;
}
// A 4x4 patch retains all 16 perimeter vertices. Its fan uses the original
// center sample and shares every boundary segment with full-resolution
// neighbors. Coarse and fine surfaces lie within a common planar slab;
// their vertical difference anywhere is bounded by twice its half-width.
inline bool append_coarse_terrain_patch(Mesh& m,const Ground& g,std::size_t x,std::size_t z,double& max_error){
    constexpr std::size_t n=4;
    if(!g.water.empty())return false; // exact shoreline mesh; no water LOD yet
    if(!g.field||!g.valid()||g.field->width()<=n||g.field->depth()<=n||
        x>=g.field->width()-n||z>=g.field->depth()-n)return false;
    const auto& f=*g.field;
    const auto spacing=f.spacing();
    const auto p=[&](std::size_t i,std::size_t j){return terrain_grid_vertex(g,x+i,z+j);};
    const auto material=[&](std::size_t i,std::size_t j){
        return g.sample({f.x_origin()+(double(x+i)+0.5)*spacing,0,f.z_origin()+(double(z+j)+0.5)*spacing}).surface;
    };
    const auto surface=material(0,0);
    for(std::size_t j=0;j<n;++j)for(std::size_t i=0;i<n;++i)if(material(i,j)!=surface)return false;
    // Keep fine triangles wherever a neighboring material contributes
    // vertex color/texture fade. Uniform patches preserve the prior LOD.
    for(std::size_t j=0;j<=n;++j)for(std::size_t i=0;i<=n;++i)
        if(terrain_grid_style(g,x+i,z+j).texture_strength<1.0f)return false;
    const auto origin=p(0,0);
    const double dx=(p(n,0).y-origin.y)/(n*spacing),dz=(p(0,n).y-origin.y)/(n*spacing);
    const Vec3 reference_normal=Vec3{-dx,1,-dz}/norm(Vec3{-dx,1,-dz});
    double slab=0;
    for(std::size_t j=0;j<=n;++j)for(std::size_t i=0;i<=n;++i){
        const auto v=p(i,j);
        slab=std::max(slab,std::abs(v.y-origin.y-dx*(v.x-origin.x)-dz*(v.z-origin.z)));
    }
    if(!std::isfinite(slab)||slab>0.2)return false;
    // Bound lighting/normal change as well as silhouette error. Sharp
    // crests and heavily sculpted patches keep their exact fine triangles.
    const auto normal_ok=[&](Vec3 a,Vec3 b,Vec3 c){
        const auto normal=cross(b-a,c-a);const auto length=norm(normal);
        return length>1e-12&&dot(normal/length,reference_normal)>=0.995;
    };
    for(std::size_t j=0;j<n;++j)for(std::size_t i=0;i<n;++i)
        if(!normal_ok(p(i,j),p(i,j+1),p(i+1,j))||!normal_ok(p(i+1,j+1),p(i+1,j),p(i,j+1)))return false;
    std::array<Vec3,4*n> ring{};
    for(std::size_t i=0;i<n;++i){
        ring[i]=p(0,i);ring[n+i]=p(i,n);ring[2*n+i]=p(n,n-i);ring[3*n+i]=p(n-i,0);
    }
    const auto center=p(n/2,n/2);
    for(std::size_t i=0;i<ring.size();++i)if(!normal_ok(center,ring[i],ring[(i+1)%ring.size()]))return false;
    const auto color=surface_color(surface);
    for(std::size_t i=0;i<ring.size();++i)terrain_triangle(m,center,ring[i],ring[(i+1)%ring.size()],color,terrain_chart(surface));
    max_error=std::max(max_error,2*slab);
    return true;
}
// Fixed grid partitions have no shared triangles, no skirts and no change
// to the physics diagonal. Partial edge chunks use the same vertex recipe.
inline std::optional<std::vector<TerrainChunk>> terrain_chunks(const Ground& g,double flat_half_extent=32,bool bake_vegetation=true){
    if(!g.valid()||!std::isfinite(flat_half_extent)||flat_half_extent<=0||flat_half_extent>10000)return std::nullopt;
    std::vector<TerrainChunk> chunks;
    if(!g.field||(g.field->width()<=terrain_chunk_cells+1&&g.field->depth()<=terrain_chunk_cells+1)){
        auto mesh=terrain_mesh(g,flat_half_extent);if(!mesh||mesh->vertices.empty())return std::nullopt;
        const auto bounds=terrain_bounds(*mesh);
        TerrainChunk chunk{std::move(*mesh),bounds};
        if(g.field)attach_vegetation(chunk,g,0,0,g.field->width()-1,g.field->depth()-1,bake_vegetation);
        chunks.push_back(std::move(chunk));return chunks;
    }
    const auto& f=*g.field;
    if(f.width()<2||f.depth()<2||f.width()>Heightfield::max_dimension||f.depth()>Heightfield::max_dimension)return std::nullopt;
    const auto nx=f.width()-1,nz=f.depth()-1;
    const auto count=((nx+terrain_chunk_cells-1)/terrain_chunk_cells)*((nz+terrain_chunk_cells-1)/terrain_chunk_cells);
    if(count>max_terrain_chunks)return std::nullopt;
    chunks.reserve(count);
    for(std::size_t z=0;z<nz;z+=terrain_chunk_cells)for(std::size_t x=0;x<nx;x+=terrain_chunk_cells){
        const auto end_x=std::min(nx,x+terrain_chunk_cells),end_z=std::min(nz,z+terrain_chunk_cells);
        Mesh m;const auto vertices=(end_x-x)*(end_z-z)*6;
        m.vertices.reserve(vertices);m.indices.reserve(vertices);
        for(std::size_t iz=z;iz<end_z;++iz)for(std::size_t ix=x;ix<end_x;++ix)
            append_terrain_grid_cell(m,g,ix,iz);
        if(m.vertices.empty())return std::nullopt;
        const auto bounds=terrain_bounds(m);
        TerrainChunk chunk{std::move(m),bounds};
        attach_vegetation(chunk,g,x,z,end_x,end_z,bake_vegetation);
        // Generate a second mesh only if it saves at least 1/8 of the
        // full triangles. Partial patches and material edges stay fine.
        if(!g.water.empty()){chunks.push_back(std::move(chunk));continue;}
        Mesh coarse;double error=0;
        for(std::size_t iz=z;iz<end_z;iz+=4)for(std::size_t ix=x;ix<end_x;ix+=4){
            const auto ex=std::min(end_x,ix+4),ez=std::min(end_z,iz+4);
            if(ex-ix==4&&ez-iz==4&&append_coarse_terrain_patch(coarse,g,ix,iz,error))continue;
            for(std::size_t j=iz;j<ez;++j)for(std::size_t i=ix;i<ex;++i)
                append_terrain_grid_cell(coarse,g,i,j);
        }
        if(coarse.indices.size()*8<=chunk.mesh.indices.size()*7){
            chunk.coarse=std::move(coarse);chunk.lod_error=error;
        }
        chunks.push_back(std::move(chunk));
    }
    return chunks;
}
} // namespace cv::render
