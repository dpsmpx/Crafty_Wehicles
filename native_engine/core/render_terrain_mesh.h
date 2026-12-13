#pragma once
#include "render_instances.h"
namespace cv::render {
// Identical world-space UV phase across cell/chunk/LOD boundaries.
inline void terrain_triangle(Mesh& m,Vec3 a,Vec3 b,Vec3 c,Vec3 color,UvChart chart){
    triangle(m,a,b,c,color,terrain_uv(a,chart),terrain_uv(b,chart),terrain_uv(c,chart),chart);
}
// Terrain geometry uses the exact heightfield diagonal and per-cell material.
inline void append_terrain_cell(Mesh& m,const Ground& g,double x,double z,double s){
    const auto point=[&](double px,double pz){return Vec3{px,g.height_at({px,0,pz}),pz};};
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
            if(d<distance&&g.height_at({px,0,pz})<w.level-min_water_depth)distance=d;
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
inline Surface terrain_cell_surface(const Ground& g,std::size_t x,std::size_t z){
    const auto& f=*g.field;
    if(!f.materials().empty())return f.materials()[z*(f.width()-1)+x];
    return g.at({f.x_origin()+(double(x)+0.5)*f.spacing(),0,f.z_origin()+(double(z)+0.5)*f.spacing()});
}
inline TerrainVertexStyle terrain_grid_style(const Ground& g,std::size_t x,std::size_t z){
    const auto& f=*g.field;
    const auto p=terrain_grid_vertex(g,x,z);
    const double wet=terrain_wetness(g,p);
    Vec3 sum{};unsigned count=0;unsigned mask=0;
    for(std::size_t iz=z?z-1:0;iz<=z&&iz+1<f.depth();++iz)
        for(std::size_t ix=x?x-1:0;ix<=x&&ix+1<f.width();++ix){
            const auto s=terrain_cell_surface(g,ix,iz);
            sum=sum+surface_color(s)*(1-wet*wet_darkening(s));
            mask|=1u<<static_cast<unsigned>(s);++count;
        }
    if(!count)return {surface_color(g.sample(p).surface),1.0f};
    return {sum/double(count),(mask&(mask-1u))?0.0f:1.0f};
}
// A build-local cache: only two rows for a flat mesh, or one chunk
// plus its shared border. Never kept after the mesh build.
class TerrainStyleGrid {
    std::size_t x_{},z_{},width_{};
    std::vector<TerrainVertexStyle> styles_;
public:
    void reset(const Ground& g,std::size_t x,std::size_t z,std::size_t ex,std::size_t ez){
        x_=x;z_=z;width_=ex-x+1;styles_.clear();
        styles_.reserve(width_*(ez-z+1));
        for(auto iz=z;iz<=ez;++iz)for(auto ix=x;ix<=ex;++ix)styles_.push_back(terrain_grid_style(g,ix,iz));
    }
    TerrainVertexStyle at(std::size_t x,std::size_t z)const{return styles_[(z-z_)*width_+x-x_];}
};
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
inline void append_terrain_grid_cell(Mesh& m,const Ground& g,std::size_t x,std::size_t z,const TerrainStyleGrid* styles=nullptr){
    const auto a=terrain_grid_vertex(g,x,z),b=terrain_grid_vertex(g,x+1,z),
        c=terrain_grid_vertex(g,x,z+1),d=terrain_grid_vertex(g,x+1,z+1);
    const auto surface=terrain_cell_surface(g,x,z);
    const auto chart=terrain_chart(surface);
    const auto style=[&](std::size_t ix,std::size_t iz){return styles?styles->at(ix,iz):terrain_grid_style(g,ix,iz);};
    const auto sa=style(x,z),sb=style(x+1,z),sc=style(x,z+1),sd=style(x+1,z+1);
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
        const auto nx=g.field->width()-1,nz=g.field->depth()-1;
        m.vertices.reserve(nx*nz*6);m.indices.reserve(nx*nz*6);
        TerrainStyleGrid styles;
        for(std::size_t z=0;z<nz;++z){
            styles.reset(g,0,z,nx,z+1);
            for(std::size_t x=0;x<nx;++x)append_terrain_grid_cell(m,g,x,z,&styles);
        }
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
// Immutable per-chunk counters. Exact same primitive counts as submission.
// Windows SDK defines the legacy near macro; use unambiguous enumerators.
enum class PlantSelection : std::uint8_t { hidden,full_detail,reduced };
struct PlantBatchCounts {
    std::size_t full_triangles{},reduced_triangles{},full_records{},reduced_records{};
};
inline PlantBatchCounts plant_batch_counts(const std::vector<PlantInstance>& plants){
    PlantBatchCounts counts;
    for(const auto& plant:plants){
        const auto full=plant_triangles(plant.kind,false),reduced=plant_triangles(plant.kind,true);
        counts.full_triangles+=full;counts.reduced_triangles+=reduced;
        if(full)++counts.full_records;
        if(reduced)++counts.reduced_records;
    }
    return counts;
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
inline bool append_coarse_terrain_patch(Mesh& m,const Ground& g,std::size_t x,std::size_t z,double& max_error,const TerrainStyleGrid* styles=nullptr){
    constexpr std::size_t n=4;
    if(!g.water.empty())return false; // exact shoreline mesh; no water LOD yet
    if(!g.field||!g.valid()||g.field->width()<=n||g.field->depth()<=n||
        x>=g.field->width()-n||z>=g.field->depth()-n)return false;
    const auto& f=*g.field;
    const auto spacing=f.spacing();
    const auto p=[&](std::size_t i,std::size_t j){return terrain_grid_vertex(g,x+i,z+j);};
    const auto material=[&](std::size_t i,std::size_t j){
        return terrain_cell_surface(g,x+i,z+j);
    };
    const auto surface=material(0,0);
    for(std::size_t j=0;j<n;++j)for(std::size_t i=0;i<n;++i)if(material(i,j)!=surface)return false;
    // Keep fine triangles wherever a neighboring material contributes
    // vertex color/texture fade. Uniform patches preserve the prior LOD.
    for(std::size_t j=0;j<=n;++j)for(std::size_t i=0;i<=n;++i)
        if((styles?styles->at(x+i,z+j):terrain_grid_style(g,x+i,z+j)).texture_strength<1.0f)return false;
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
    TerrainStyleGrid styles;
    for(std::size_t z=0;z<nz;z+=terrain_chunk_cells)for(std::size_t x=0;x<nx;x+=terrain_chunk_cells){
        const auto end_x=std::min(nx,x+terrain_chunk_cells),end_z=std::min(nz,z+terrain_chunk_cells);
        Mesh m;const auto vertices=(end_x-x)*(end_z-z)*6;
        m.vertices.reserve(vertices);m.indices.reserve(vertices);
        styles.reset(g,x,z,end_x,end_z);
        for(std::size_t iz=z;iz<end_z;++iz)for(std::size_t ix=x;ix<end_x;++ix)
            append_terrain_grid_cell(m,g,ix,iz,&styles);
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
            if(ex-ix==4&&ez-iz==4&&append_coarse_terrain_patch(coarse,g,ix,iz,error,&styles))continue;
            for(std::size_t j=iz;j<ez;++j)for(std::size_t i=ix;i<ex;++i)
                append_terrain_grid_cell(coarse,g,i,j,&styles);
        }
        if(coarse.indices.size()*8<=chunk.mesh.indices.size()*7){
            chunk.coarse=std::move(coarse);chunk.lod_error=error;
        }
        chunks.push_back(std::move(chunk));
    }
    return chunks;
}
} // namespace cv::render
