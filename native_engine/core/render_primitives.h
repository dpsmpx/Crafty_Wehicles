#pragma once
#include "convex_shape.h"
#include "terrain.h"
#include "material_texture.h"
namespace cv::render {
using namespace cv::physics;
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
} // namespace cv::render
