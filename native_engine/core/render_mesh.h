#pragma once
#include "render_scene.h"
namespace cv::render {
struct Vertex {Vec3 position,normal,color;};
struct Mesh {std::vector<Vertex> vertices;std::vector<std::uint32_t> indices;};
inline void triangle(Mesh& mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 color){
    auto n=cross(b-a,c-a);const auto l=norm(n);if(l<1e-12)return;
    n=n/l;const auto first=static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.insert(mesh.vertices.end(),{{a,n,color},{b,n,color},{c,n,color}});
    mesh.indices.insert(mesh.indices.end(),{first,first+1,first+2});
}
inline void quad(Mesh& mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 color){
    triangle(mesh,a,b,c,color);triangle(mesh,a,c,d,color);
}
// Unit primitives are reusable; instance transforms scale the geometry.
// Cylinders use the exact same 24-sided ring as collision geometry.
inline Mesh primitive(ShapeKind kind){
    Mesh m;const Vec3 color{1,1,1};
    if(kind==ShapeKind::box){
        constexpr std::array<Vec3,3> a{{{1,0,0},{0,1,0},{0,0,1}}};
        for(std::size_t i=0;i<3;++i)for(int sign:{-1,1}){
            const auto n=a[i]*double(sign),u=a[(i+1)%3]*double(sign),v=a[(i+2)%3];
            quad(m,n-u-v,n+u-v,n+u+v,n-u+v,color);
        }
    }else{
        const auto& r=prism_ring();
        for(std::size_t i=0;i<r.size();++i){
            auto a=r[i],b=r[(i+1)%r.size()];
            auto lo=a+Vec3{0,-1,0},hi=a+Vec3{0,1,0},next_lo=b+Vec3{0,-1,0},next_hi=b+Vec3{0,1,0};
            quad(m,lo,hi,next_hi,next_lo,color);
            triangle(m,{0,1,0},next_hi,hi,color);
            triangle(m,{0,-1,0},lo,next_lo,color);
        }
    }
    return m;
}
struct PackedInstance {
    // Column-major affine matrix, normal inverse-scale matrix supplied
    // separately so non-uniform beam scale preserves lighting.
    std::array<float,16> model{};
    std::array<float,9> normal{};
    std::array<float,3> color{};
    bool operator==(const PackedInstance&)const=default;
};
inline PackedInstance pack(const Instance& i){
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
    return p;
}
struct Batches {std::vector<PackedInstance> boxes,cylinders;};
inline Batches batches(const Scene& scene,std::size_t extra_boxes=0){
    Batches result;
    const auto boxes=static_cast<std::size_t>(std::count_if(scene.instances.begin(),scene.instances.end(),
        [](const Instance& i){return i.shape.kind==ShapeKind::box;}));
    result.boxes.reserve(boxes+extra_boxes);
    result.cylinders.reserve(scene.instances.size()-boxes);
    for(const auto& i:scene.instances)(i.shape.kind==ShapeKind::box?result.boxes:result.cylinders).push_back(pack(i));
    return result;
}
// Terrain geometry uses the exact heightfield diagonal and per-cell material.
// Flat maps use an explicit render extent; physics outside remains infinite.
inline std::optional<Mesh> terrain_mesh(const Ground& g,double flat_half_extent=32){
    if(!g.valid()||!std::isfinite(flat_half_extent)||flat_half_extent<=0||flat_half_extent>10000)return std::nullopt;
    Mesh m;
    const auto point=[&](double x,double z){return Vec3{x,g.sample({x,0,z}).height,z};};
    const auto cell=[&](double x,double z,double s){
        auto a=point(x,z),b=point(x+s,z),c=point(x,z+s),d=point(x+s,z+s);
        const auto color=surface_color(g.sample({x+s*0.5,0,z+s*0.5}).surface);
        triangle(m,a,c,b,color);triangle(m,d,b,c,color);
    };
    if(g.field){
        if(g.field->width()<2||g.field->depth()<2)return std::nullopt;
        const double s=g.field->spacing();
        for(std::size_t z=0;z+1<g.field->depth();++z)for(std::size_t x=0;x+1<g.field->width();++x)
            cell(g.field->x_origin()+double(x)*s,g.field->z_origin()+double(z)*s,s);
    }else cell(-flat_half_extent,-flat_half_extent,2*flat_half_extent);
    return m;
}
} // namespace cv::render
