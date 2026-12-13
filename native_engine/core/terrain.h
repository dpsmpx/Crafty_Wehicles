#pragma once
#include "physics_math.h"
#include <memory>
#include <array>
#include <cstddef>
namespace cv::physics {
enum class Surface {asphalt,grass,gravel,mud,ice,sand};
struct SurfaceProfile {double grip,drag,offroad;};
inline SurfaceProfile surface_profile(Surface s){
    switch(s){
        case Surface::grass:return {1.85,0.10,1.12};
        case Surface::gravel:return {1.55,0.18,1.18};
        case Surface::mud:return {0.95,0.65,1.35};
        case Surface::ice:return {0.45,0.035,1};
        case Surface::sand:return {1.15,0.42,1.30};
        default:return {2.5,0,0.88};
    }
}

struct GroundSample {double height{};Vec3 normal{0,1,0};Surface surface=Surface::asphalt;};
inline bool valid_surface(Surface s){return static_cast<unsigned>(s)<=static_cast<unsigned>(Surface::sand);}
// Regular triangulated heightfield. Outside the rectangle the edge height
// extends continuously; each outside dimension has zero slope.
class Heightfield {
    std::size_t nx_{},nz_{};
    double x0_{},z0_{},spacing_{};
    std::vector<double> heights_;
    std::vector<Surface> materials_;
public:
    static constexpr std::size_t max_dimension=129;
    static std::optional<Heightfield> create(std::size_t nx,std::size_t nz,double x0,double z0,double spacing,std::vector<double> heights,std::vector<Surface> materials={}){
        if(nx<2||nz<2||nx>max_dimension||nz>max_dimension||!std::isfinite(x0)||!std::isfinite(z0)||std::abs(x0)>10000||std::abs(z0)>10000||!std::isfinite(spacing)||spacing<0.25||spacing>10||heights.size()!=nx*nz)return std::nullopt;
        if(!materials.empty()&&materials.size()!=(nx-1)*(nz-1))return std::nullopt;
        for(auto h:heights)if(!std::isfinite(h)||std::abs(h)>1000)return std::nullopt;
        for(auto s:materials)if(!valid_surface(s))return std::nullopt;
        Heightfield f;f.nx_=nx;f.nz_=nz;f.x0_=x0;f.z0_=z0;f.spacing_=spacing;f.heights_=std::move(heights);f.materials_=std::move(materials);return f;
    }
private:
    struct TriangleSample {double height{},dx{},dz{};std::size_t cell{};};
    bool sample_triangle(double x,double z,TriangleSample& out)const{
        if(!std::isfinite(x)||!std::isfinite(z)||heights_.empty())return false;
        const double raw_x=(x-x0_)/spacing_,raw_z=(z-z0_)/spacing_;
        const double u=std::clamp(raw_x,0.0,double(nx_-1)),v=std::clamp(raw_z,0.0,double(nz_-1));
        const auto ix=std::min(static_cast<std::size_t>(u),nx_-2),iz=std::min(static_cast<std::size_t>(v),nz_-2);
        const double a=u-double(ix),b=v-double(iz);
        const auto h=[&](std::size_t i,std::size_t j){return heights_[j*nx_+i];};
        const double h00=h(ix,iz),h10=h(ix+1,iz),h01=h(ix,iz+1),h11=h(ix+1,iz+1);
        double height,dx,dz;
        // Fixed diagonal between (1,0) and (0,1); renderer must use this too.
        if(a+b<=1){dx=h10-h00;dz=h01-h00;height=h00+a*dx+b*dz;}
        else{dx=h11-h01;dz=h11-h10;height=h11+(a-1)*dx+(b-1)*dz;}
        if(raw_x<0||raw_x>double(nx_-1))dx=0;
        if(raw_z<0||raw_z>double(nz_-1))dz=0;
        out={height,dx,dz,iz*(nx_-1)+ix};return true;
    }
public:
    double height_at(double x,double z)const{
        TriangleSample s;return sample_triangle(x,z,s)?s.height:0;
    }
    GroundSample sample(double x,double z,Surface fallback)const{
        TriangleSample s;
        if(!sample_triangle(x,z,s))return {0,{0,1,0},fallback};
        Vec3 normal{-s.dx/spacing_,1,-s.dz/spacing_};
        normal=normal/norm(normal);
        return {s.height,normal,materials_.empty()?fallback:materials_[s.cell]};
    }
    std::size_t width()const{return nx_;}
    std::size_t depth()const{return nz_;}
    double spacing()const{return spacing_;}
    double x_origin()const{return x0_;}
    double z_origin()const{return z0_;}
    const std::vector<double>& heights()const{return heights_;}
    const std::vector<Surface>& materials()const{return materials_;}
};
// Water is a separate finite medium, not a solid Surface or a collider.
// Region rectangles are world coordinates and may touch, but not overlap.
struct WaterRegion {
    double x_min{},z_min{},x_max{},z_max{},level{};
    bool operator==(const WaterRegion&)const=default;
};
inline constexpr std::size_t max_water_regions=4;
inline constexpr double min_water_depth=0.001;
struct WaterSample {double level{},depth{};};
inline bool valid_water_regions(const std::vector<WaterRegion>& regions,const Heightfield* field){
    if(regions.empty())return true;
    if(!field||regions.size()>max_water_regions)return false;
    const auto x0=field->x_origin(),z0=field->z_origin();
    const auto x1=x0+double(field->width()-1)*field->spacing(),z1=z0+double(field->depth()-1)*field->spacing();
    for(std::size_t i=0;i<regions.size();++i){
        const auto& w=regions[i];
        if(!std::isfinite(w.x_min)||!std::isfinite(w.z_min)||!std::isfinite(w.x_max)||!std::isfinite(w.z_max)||
           !std::isfinite(w.level)||std::abs(w.level)>1000||w.x_max-w.x_min<0.25||w.z_max-w.z_min<0.25||
           w.x_min<x0||w.z_min<z0||w.x_max>x1||w.z_max>z1)return false;
        for(std::size_t j=0;j<i;++j){
            const auto& b=regions[j];
            if(w.x_min<b.x_max&&w.x_max>b.x_min&&w.z_min<b.z_max&&w.z_max>b.z_min)return false;
        }
    }
    return true;
}
// Immutable plant placements in normalized terrain coordinates.
// Quantization keeps map/replay records exact and independent of refinement.
enum class PlantKind : unsigned {tree,bush,grass,solid_tree};
struct Plant {
    PlantKind kind{};unsigned u{},v{},variant{};
    bool operator==(const Plant&)const=default;
};
inline constexpr unsigned plant_coordinate_max=65535,max_plants=384,max_solid_trees=48;
inline double plant_scale(const Plant& p){return 0.8+0.04*p.variant;}
inline bool solid_tree(const Plant& p){return p.kind==PlantKind::solid_tree;}
class PlantSet {
    std::vector<Plant> plants_;
public:
    static std::optional<PlantSet> create(std::vector<Plant> plants){
        if(plants.empty()||plants.size()>max_plants)return std::nullopt;
        std::vector<std::pair<unsigned,unsigned>> positions;positions.reserve(plants.size());
        unsigned solid_count=0;
        for(const auto& p:plants){
            if(solid_tree(p)&&++solid_count>max_solid_trees)return std::nullopt;
            if(static_cast<unsigned>(p.kind)>3||p.u>plant_coordinate_max||p.v>plant_coordinate_max||p.variant>15)return std::nullopt;
            positions.emplace_back(p.u,p.v);
        }
        std::sort(positions.begin(),positions.end());
        if(std::adjacent_find(positions.begin(),positions.end())!=positions.end())return std::nullopt;
        PlantSet out;out.plants_=std::move(plants);return out;
    }
    const std::vector<Plant>& plants()const{return plants_;}
};
struct Ground {
    double height{};
    Surface base=Surface::asphalt;
    std::optional<double> boundary;
    Surface beyond=Surface::mud;
    std::shared_ptr<const Heightfield> field{};
    std::vector<WaterRegion> water{};
    std::shared_ptr<const PlantSet> vegetation{};
    Surface at(Vec3 p)const{return boundary&&p.z>=*boundary?beyond:base;}
    bool valid()const{return std::isfinite(height)&&(!boundary||std::isfinite(*boundary))&&valid_surface(base)&&valid_surface(beyond)&&valid_water_regions(water,field.get())&&(!vegetation||field);}
    GroundSample sample(Vec3 p)const{
        if(!field)return {height,{0,1,0},at(p)};
        auto s=field->sample(p.x,p.z,at(p));s.height+=height;return s;
    }
    double height_at(Vec3 p)const{return field?field->height_at(p.x,p.z)+height:height;}
    std::optional<WaterSample> water_at_bed(Vec3 p,double bed)const{
        if(water.empty()||!finite(p)||!field)return std::nullopt;
        // The highest level wins on shared rectangle edges only.
        std::optional<WaterSample> out;
        for(const auto& w:water){
            if(p.x<w.x_min||p.x>w.x_max||p.z<w.z_min||p.z>w.z_max)continue;
            const double depth=w.level-bed;
            if(depth>min_water_depth&&(!out||w.level>out->level))out=WaterSample{w.level,depth};
        }
        return out;
    }
    std::optional<WaterSample> water_at(Vec3 p)const{
        if(water.empty()||!finite(p)||!field)return std::nullopt;
        // Avoid terrain sampling entirely outside all water footprints.
        for(const auto& w:water)
            if(!(p.x<w.x_min||p.x>w.x_max||p.z<w.z_min||p.z>w.z_max))return water_at_bed(p,height_at(p));
        return std::nullopt;
    }
};
inline Vec3 plant_position(const Ground& g,const Plant& p){
    if(!g.field)return {};
    const auto& f=*g.field;
    Vec3 at{f.x_origin()+f.spacing()*double(f.width()-1)*p.u/plant_coordinate_max,0,
            f.z_origin()+f.spacing()*double(f.depth()-1)*p.v/plant_coordinate_max};
    at.y=g.height_at(at);return at;
}
// Sculpting or flooding does not delete the authored placement, but hides
// its cosmetic mesh if the current terrain no longer supports it.
inline bool plant_visible_on_ground(const Ground& g,Vec3 p){
    const auto s=g.sample(p);
    return s.surface==Surface::grass&&s.normal.y>=0.86&&!g.water_at_bed(p,s.height);
}
// First intersection of a point segment with the piecewise planar terrain,
// including the continuously extended edges. Returns a fraction in [0,1];
// an initially embedded point is a hit at zero. No heap allocation or
// fixed-distance sampling: split at crossed grid lines and triangle diagonals.
inline std::optional<double> terrain_contact_fraction(const Ground& ground,Vec3 start,Vec3 end){
    if(!ground.valid()||!finite(start)||!finite(end)||!finite(end-start))return std::nullopt;
    const auto delta=end-start;
    const auto gap=[&](double t){const auto p=start+delta*t;return p.y-ground.height_at(p);};
    double previous_gap=gap(0);
    if(previous_gap<=0)return 0.0;
    if(!ground.field||(delta.x==0&&delta.z==0)){
        const double last=gap(1);
        if(last<=0)return previous_gap/(previous_gap-last);
        return std::nullopt;
    }
    const auto& f=*ground.field;
    // At most 129 lines on each axis, plus the two endpoints.
    std::array<double,2*Heightfield::max_dimension+2> cuts;
    std::size_t count=0;
    cuts[count++]=0;
    const auto axis=[&](double a,double b,double origin,std::size_t n){
        if(a==b)return;
        const double spacing=f.spacing(),upper=static_cast<double>(n-1);
        const double low=(std::min(a,b)-origin)/spacing,high=(std::max(a,b)-origin)/spacing;
        if(high<0||low>upper)return;
        const auto first=static_cast<std::size_t>(std::ceil(std::clamp(low,0.0,upper)));
        const auto last=static_cast<std::size_t>(std::floor(std::clamp(high,0.0,upper)));
        for(auto i=first;i<=last;++i){
            const double t=(origin+static_cast<double>(i)*spacing-a)/(b-a);
            if(t>0&&t<1)cuts[count++]=t;
        }
    };
    axis(start.x,end.x,f.x_origin(),f.width());
    axis(start.z,end.z,f.z_origin(),f.depth());
    cuts[count++]=1;
    std::sort(cuts.begin(),cuts.begin()+static_cast<std::ptrdiff_t>(count));
    const auto coordinate=[&](double p,double origin,std::size_t n){
        return std::clamp((p-origin)/f.spacing(),0.0,static_cast<double>(n-1));
    };
    double previous=0;
    const auto check=[&](double t)->std::optional<double>{
        const double g=gap(t);
        if(g<=0)return previous+(t-previous)*(previous_gap/(previous_gap-g));
        previous=t;previous_gap=g;
        return std::nullopt;
    };
    for(std::size_t i=1;i<count;++i){
        const double lo=cuts[i-1],hi=cuts[i];
        if(hi<=lo)continue;
        const auto mid=start+delta*((lo+hi)*0.5);
        const auto ix=std::min(static_cast<std::size_t>(coordinate(mid.x,f.x_origin(),f.width())),f.width()-2);
        const auto iz=std::min(static_cast<std::size_t>(coordinate(mid.z,f.z_origin(),f.depth())),f.depth()-2);
        const auto diagonal=[&](double t){
            const auto p=start+delta*t;
            return coordinate(p.x,f.x_origin(),f.width())+coordinate(p.z,f.z_origin(),f.depth())-
                static_cast<double>(ix+iz+1);
        };
        const double da=diagonal(lo),db=diagonal(hi);
        if((da<0&&db>0)||(da>0&&db<0)){
            if(auto t=check(lo+(hi-lo)*(-da/(db-da))))return t;
        }
        if(auto t=check(hi))return t;
    }
    return std::nullopt;
}
struct WheelHit {double length{};Vec3 point{},normal{0,1,0};Surface surface=Surface::asphalt;};
// Bounded suspension ray for a vertical-radius wheel approximation.
// For an uneven field, intersect each crossed planar terrain triangle.
inline std::optional<WheelHit> wheel_contact(const Ground& ground,Vec3 mount,Vec3 up,double radius,double max_length){
    if(!ground.valid()||!finite(mount)||!finite(up)||up.y<0.15||!std::isfinite(radius)||radius<=0||radius>2||!std::isfinite(max_length)||max_length<0||max_length>4)return std::nullopt;
    const auto hit=[&](double t){
        const auto p=mount-up*t;const auto s=ground.sample(p);
        return WheelHit{t,{p.x,s.height,p.z},s.normal,s.surface};
    };
    if(!ground.field){
        const auto t=(mount.y-ground.height-radius)/up.y;
        if(t>max_length||t<-radius)return std::nullopt;
        return hit(t);
    }
    const auto start=mount+up*radius-Vec3{0,radius,0};
    if(start.y<ground.height_at(start))return std::nullopt;
    if(auto fraction=terrain_contact_fraction(ground,start,mount-up*max_length-Vec3{0,radius,0}))
        return hit(-radius+(max_length+radius)*(*fraction));
    return std::nullopt;
}
} // namespace cv::physics
