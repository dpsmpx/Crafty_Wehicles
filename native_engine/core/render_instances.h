#pragma once
#include "render_primitives.h"
#include "render_scene_values.h"
namespace cv::render {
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
} // namespace cv::render
