#pragma once
#include "map_definition.h"

namespace cv::engineering {
using namespace cv::physics;
// Original, deterministic layouts. The existing 33x33 map budget is retained;
// 8 m spacing gives 256x256 m without increasing terrain triangle count.
inline maps::Definition water_proving_ground(){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    // Two original finite basins with gentle banks. Shallow western ford
    // (0.6 m depth), deep eastern lake (5 m); dry central access corridor.
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const auto shallow=smooth((1-std::hypot((x+44)/40,(z-8)/48))*3);
        const auto deep=smooth((1-std::hypot((x-48)/52,(z-24)/60))*3);
        const double rim=smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        t.heights.push_back(std::round((2-2.6*shallow-7*deep+3*rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const double a=std::hypot((x+44)/40,(z-8)/48),b=std::hypot((x-48)/52,(z-24)/60);
        t.materials.push_back(a<1.1||b<1.1?Surface::sand:std::abs(x)<12?Surface::gravel:Surface::grass);
    }
    d.water={{-88,-44,0,60,0},{0,-40,104,88,0}};
    d.spawn={0,3,-104};
    // Dry staging props for testing the two material densities in water.
    d.objects={{{1000,PropKind::crate,{-6,2.5,-92},{0.5,0.5,0.5},500,{}},false},
               {{1001,PropKind::crate,{6,2.5,-92},{0.5,0.5,0.5},2000,{}},false}};
    return d;
}
// Stable integer mixing: independent of standard-library RNG implementation.
inline std::uint32_t vegetation_hash(std::uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;
}
inline void populate_forest(maps::Definition& d){
    const auto g=maps::ground(d);if(!g)return;
    constexpr std::array<Vec3,6> route{{{0,0,-104},{0,0,-64},{-40,0,-16},{0,0,32},{48,0,64},{0,0,104}}};
    const auto route_distance=[&](Vec3 p){
        double dist=1e9;
        for(std::size_t i=1;i<route.size();++i){
            const auto a=route[i-1],v=route[i]-a;
            const auto u=std::clamp(((p.x-a.x)*v.x+(p.z-a.z)*v.z)/(v.x*v.x+v.z*v.z),0.0,1.0);
            dist=std::min(dist,std::hypot(p.x-a.x-u*v.x,p.z-a.z-u*v.z));
        }
        return dist;
    };
    std::vector<std::pair<std::uint32_t,Plant>> candidates;
    for(unsigned iz=0;iz<32;++iz)for(unsigned ix=0;ix<32;++ix){
        const auto hash=vegetation_hash(0xc7a91u+iz*32+ix);
        const unsigned type=hash%10;
        Plant p{type<4?PlantKind::tree:type<7?PlantKind::bush:PlantKind::grass,
                ix*2048+512+((hash>>8)&1023u),iz*2048+512+((hash>>18)&1023u),(hash>>4)&15u};
        const auto at=plant_position(*g,p);
        if(!plant_visible_on_ground(*g,at)||route_distance(at)<16||
            std::hypot(at.x-d.spawn.x,at.z-d.spawn.z)<25)continue;
        bool clear=true;
        for(const auto& o:d.objects)if(std::hypot(at.x-o.prop.center.x,at.z-o.prop.center.z)<8+std::hypot(o.prop.half.x,o.prop.half.z)){clear=false;break;}
        if(clear)candidates.emplace_back(hash,p);
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    d.plants.clear();
    for(const auto& entry:candidates){if(d.plants.size()==max_plants)break;d.plants.push_back(entry.second);}
}
// Original river valley: a shallow gravel ford in the central lane,
// deeper side channels, sandy banks, wooded slopes and a dry staging pad.
inline std::optional<maps::Definition> river_valley(bool freight){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double side=smooth((std::abs(x)-12)/24);
        const double bank=smooth((std::abs(z)-4)/12);
        const double hill=side*bank*(2+5*std::pow(std::sin(x/26+z/42),2));
        const double bed=-0.25-2.75*side;
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        t.heights.push_back(std::round((bed*(1-bank)+(0.75+hill)*bank+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        t.materials.push_back(std::abs(x)<12?Surface::gravel:std::abs(z)<16?Surface::sand:
            std::abs(z)<24?Surface::mud:Surface::grass);
    }
    d.water={{-112,-12,112,12,0}};
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(0,-100,1);
    BodyId id=1000;
    for(int x:{-44,44})for(int z:{-72,-40,40,72}){
        d.objects.push_back({{id++,PropKind::boulder,at(double(x),double(z),0.9),{1.5,0.9,1.5},10000,{}},true});
    }
    if(freight){
        constexpr BodyId cargo=1200;
        // Face the haul road with the crate behind the rear winch.
        d.spawn=at(0,-79,1);
        d.objects.push_back({{cargo,PropKind::crate,at(0,-84,0.5),{0.5,0.5,0.5},25,{}},false});
        d.goals.push_back({cargo,at(0,-84,0.5),4,3,2,0.1,maps::CargoCondition::attached});
        for(int z:{-36,36,80})d.goals.push_back({cargo,at(0,double(z),0.5),7,4,8,0.1,maps::CargoCondition::attached});
        d.goals.push_back({cargo,at(0,100,0.5),7,3,0.5,1,maps::CargoCondition::released});
        d.time_limit=900;d.rules={0,0,0,240,480};
    }
    // A deterministic, bounded placement grid; no plants on the ford,
    // cargo route, water or near the fixed rocks.
    for(unsigned iz=0;iz<16;++iz)for(unsigned ix=0;ix<16;++ix){
        const auto hash=vegetation_hash(0x71a1u+iz*16+ix);
        const unsigned kind=hash%5;
        Plant p{kind<2?PlantKind::tree:kind<4?PlantKind::bush:PlantKind::grass,
            ix*4096+1024+((hash>>8)&2047u),iz*4096+1024+((hash>>19)&2047u),(hash>>4)&15u};
        const auto pos=plant_position(*g,p);
        if(std::abs(pos.x)<20||std::abs(pos.z)<24||!plant_visible_on_ground(*g,pos))continue;
        if(std::any_of(d.objects.begin(),d.objects.end(),[&](const auto& o){
            return std::hypot(pos.x-o.prop.center.x,pos.z-o.prop.center.z)<6;
        }))continue;
        d.plants.push_back(p);
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
// Original alpine landscape with a continuous climbing serpentine.
// The main lane remains gravel; optional flanks are steeper and icy.
inline double alpine_lane_x(double z){
    return 32*std::sin((z+104)*3.14159265358979323846/104);
}
inline std::optional<maps::Definition> alpine_pass(bool ascent){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double dist=std::abs(x-alpine_lane_x(z));
        const double climb=16*smooth((z+88)/176);
        const double flank=smooth((dist-14)/32)*(12+8*std::pow(std::sin(x/31+z/29),2));
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        t.heights.push_back(std::round((climb+flank+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const double dist=std::abs(x-alpine_lane_x(z));
        t.materials.push_back(dist<18?Surface::gravel:z>56&&dist>30?Surface::ice:
            dist>42?Surface::gravel:Surface::grass);
    }
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(0,-104,1);
    BodyId id=1000;
    for(int x:{-80,80})for(int z:{-64,-16,32,80}){
        d.objects.push_back({{id++,PropKind::boulder,at(double(x),double(z),1.2),{2,1.2,2},18000,{}},true});
    }
    if(ascent){
        for(int z:{-72,-40,-8,24,56,88,104}){
            const bool finish=z==104;
            d.goals.push_back({0,at(alpine_lane_x(double(z)),double(z),1),6,4,finish?2.0:100.0,finish?1.0:0.0});
        }
        d.time_limit=720;d.rules={0,0,0,180,360};
    }
    // Sparse treeline below the ice fields, on safe grassy slopes.
    for(unsigned iz=0;iz<20;++iz)for(unsigned ix=0;ix<20;++ix){
        const auto hash=vegetation_hash(0xa17e3u+iz*20+ix);
        Plant p{hash%3==0?PlantKind::tree:hash%3==1?PlantKind::bush:PlantKind::grass,
            ix*3276+512+((hash>>8)&2047u),iz*3276+512+((hash>>19)&2047u),(hash>>4)&15u};
        const auto pos=plant_position(*g,p);
        if(pos.z>48||std::abs(pos.x-alpine_lane_x(pos.z))<22||!plant_visible_on_ground(*g,pos))continue;
        if(std::hypot(pos.x-d.spawn.x,pos.z-d.spawn.z)<24)continue;
        if(std::any_of(d.objects.begin(),d.objects.end(),[&](const auto& o){
            return std::hypot(pos.x-o.prop.center.x,pos.z-o.prop.center.z)<8;
        }))continue;
        if(d.plants.size()==max_plants)break;
        d.plants.push_back(p);
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
// Original desert basin with a long closed gravel course among sand dunes.
// 65x65 cells over 384m preserve the existing heightfield and mesh budgets.
inline constexpr std::array<Vec3,13> desert_course{{
    {-120,0,-120},{-120,0,-40},{-120,0,40},{-96,0,120},
    {-48,0,144},{48,0,144},{96,0,120},{120,0,40},
    {120,0,-40},{96,0,-120},{48,0,-144},{-48,0,-144},{-120,0,-120}}};
inline double desert_course_distance(double x,double z){
    double best=1e9;
    for(std::size_t i=1;i<desert_course.size();++i){
        const auto a=desert_course[i-1],v=desert_course[i]-a;
        const double u=std::clamp(((x-a.x)*v.x+(z-a.z)*v.z)/(v.x*v.x+v.z*v.z),0.0,1.0);
        best=std::min(best,std::hypot(x-a.x-u*v.x,z-a.z-u*v.z));
    }
    return best;
}
inline std::optional<maps::Definition> desert_basin(bool race){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-192;t.spacing=6;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double dist=desert_course_distance(x,z);
        const double lane=smooth((dist-14)/24);
        const double dunes=8*std::pow(std::sin((x+0.38*z)/22),2)+5*std::pow(std::sin((z-0.21*x)/35),2);
        const double undulation=1.2*std::sin(z/48)+0.8*std::cos(x/53);
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-168)/24);
        t.heights.push_back(std::round((undulation+lane*dunes+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const double dist=desert_course_distance(x,z);
        t.materials.push_back(dist<18?Surface::gravel:Surface::sand);
    }
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(desert_course.front().x,desert_course.front().z,1);
    BodyId id=1000;
    for(int x:{-60,0,60})for(int z:{-72,0,72}){
        const double r=1.5+0.5*(x==0),h=1.2+0.3*(z==0);
        d.objects.push_back({{id++,PropKind::boulder,at(double(x),double(z),h),{r,h,r},14000,{}},true});
    }
    if(race){
        for(std::size_t i=1;i<desert_course.size();++i){
            const auto p=desert_course[i];
            d.goals.push_back({0,at(p.x,p.z,1),9,4,100,0});
        }
        d.time_limit=480;d.rules={0,0,0,120,240};
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
// Terraced quarry: gentle western haul road and steeper eastern alternative.
inline std::optional<maps::Definition> quarry_terraces(bool haul){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double west=12*smooth((z+48)/96),east=12*smooth((z+12)/24);
        const double mix=smooth((x+24)/48);
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        t.heights.push_back(std::round((west*(1-mix)+east*mix+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        t.materials.push_back(std::abs(z)>72?Surface::asphalt:
            std::abs(x+48)<16||std::abs(x-48)<12?Surface::gravel:
            z< -16&&x>0?Surface::mud:Surface::sand);
    }
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(-48,-104,1);
    BodyId id=1000;
    for(int x:{-96,0,96})for(int z:{-56,0,56}){
        d.objects.push_back({{id++,PropKind::boulder,at(double(x),double(z),1.2),{2,1.2,2},18000,{}},true});
    }
    if(haul){
        constexpr BodyId cargo=1200;
        const auto pickup=at(-48,-84,0.5),delivery=at(-48,96,0.5);
        d.spawn=at(-48,-79,1);
        d.objects.push_back({{cargo,PropKind::crate,pickup,{0.5,0.5,0.5},35,{}},false});
        d.goals={{cargo,pickup,4,3,2,0.1,maps::CargoCondition::attached},
                 {cargo,delivery,7,3,2,0.25,maps::CargoCondition::attached},
                 {cargo,delivery,7,3,0.5,1,maps::CargoCondition::released},
                 {0,at(-28,96,1),6,4,1,1}};
        d.time_limit=900;d.rules={0,0,0,240,480};
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
// Crossing basin: physical cable bridge and separate shallow ford.
inline std::optional<maps::Definition> crossing_basin(bool trial){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double channel=std::max(0.0,1-std::abs(z)/8);
        const double ford=smooth((std::abs(x-40)-8)/16);
        const double hills=5*smooth((std::abs(x)-64)/32)*smooth((std::abs(z)-24)/32)*
            std::pow(std::sin(x/24+z/31),2);
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        // Leave the dry banks and channel free of deck intersections.
        // The load-bearing bridge approaches are explicit map objects.
        t.heights.push_back(std::round((hills-(0.25+1.75*ford)*channel+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const bool road=std::abs(x+40)<12||std::abs(x-40)<12||
            (std::abs(std::abs(z)-48)<12&&std::abs(x)<56);
        t.materials.push_back(road?Surface::gravel:std::abs(z)<16?Surface::sand:Surface::grass);
    }
    d.water={{-104,-8,104,8,-0.05}};
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(-40,-80,1);
    BridgeDesc b;b.first_id=1100;b.start={-40,0.25,-8};b.end={-40,0.25,8};
    b.segments=8;b.width=6;b.segment_mass=180;b.cable_height=2;b.cable_slack=1.03;
    d.bridges.push_back(b);
    // Inclined solid approach slabs meet the nominal deck top without
    // occupying the volume swept by the moving deck. The outer edge
    // is buried slightly in the dry road, so there is no entry lip.
    const double deck_top=b.start.y+b.thickness*0.5;
    const double ramp_low=-0.025,ramp_high=deck_top+0.005;
    const double rise=ramp_high-ramp_low,run=8.0,half_thick=0.25;
    const double angle=std::atan2(rise,run);
    BodyId structure=1150;
    for(double sign:{-1.0,1.0}){
        const auto rotation=rotation_delta({1,0,0},sign*angle);
        const Vec3 top_mid{-40,(ramp_high+ramp_low)*0.5,sign*12.06};
        const auto center=top_mid-rotate(rotation,{0,half_thick,0});
        d.objects.push_back({{structure++,PropKind::platform,center,
            {3.0,half_thick,std::hypot(run,rise)*0.5},10000,rotation},true});
    }
    // Real fixed piers under alternating deck seams bear vertical load,
    // limiting sag/roll without fixing the dynamic spans or their pins.
    // 2.5 cm nominal clearance keeps the initial deck non-penetrating.
    const double bearing=b.start.y-b.thickness*0.5-0.025;
    for(double z:{-6.0,-2.0,2.0,6.0}){
        const double bottom=g->sample({-40,0,z}).height-0.20;
        d.objects.push_back({{structure++,PropKind::platform,{-40,(bearing+bottom)*0.5,z},
            {2.85,(bearing-bottom)*0.5,0.9},10000,{}},true});
    }
    BodyId id=1000;
    for(int x:{-88,88})for(int z:{-72,-40,40,72}){
        d.objects.push_back({{id++,PropKind::boulder,at(double(x),double(z),1.0),{1.6,1,1.6},16000,{}},true});
    }
    if(trial){
        d.goals={{0,at(-40,-24,1),6,4,100,0},
                 {0,{-40,1,0},4,4,100,0},
                 {0,at(-40,48,1),6,4,100,0},
                 {0,at(40,48,1),6,4,100,0},
                 {0,at(40,0,1),5,4,100,0},
                 {0,at(40,-48,1),6,4,100,0},
                 {0,at(-40,-48,1),6,4,2,1}};
        d.time_limit=720;d.rules={0,0,0,180,360};
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
// Forest course: shared terrain and props, distinct sandbox/training/combined
// objectives. Clear central range lane and two alternative outer routes.
enum class ForestCourseMode {sandbox,training,patrol};
inline std::optional<maps::Definition> forest_course(ForestCourseMode mode){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    const auto road_distance=[](double x,double z){
        return std::min({std::abs(x),std::abs(std::abs(x)-48),std::abs(std::abs(z)-88)});
    };
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double hill=smooth((road_distance(x,z)-12)/16)*
            (2+5*std::pow(std::sin(x/24+z/29),2));
        const double rim=3*smooth((std::max(std::abs(x),std::abs(z))-112)/16);
        t.heights.push_back(std::round((hill+rim)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const double dist=road_distance(x,z);
        t.materials.push_back(dist<10?Surface::gravel:
            std::abs(x)>80&&z< -32?Surface::mud:Surface::grass);
    }
    const auto g=maps::ground(d);if(!g)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,g->sample({x,0,z}).height+lift,z};};
    d.spawn=at(0,-104,1);
    BodyId cover=1000,target=1300;
    for(int x:{-28,28})for(int z:{-48,0,48}){
        d.objects.push_back({{cover++,PropKind::boulder,at(double(x),double(z),1.2),{2,1.2,2},18000,{}},true});
    }
    for(int z:{-64,-24,24,64})for(int x:{-12,12}){
        const double health=z<0?50.0:75.0;
        d.objects.push_back({{target,PropKind::barrel,at(double(x),double(z),0.9),{0.8,0.9,0.8},40,{}},true});
        if(mode!=ForestCourseMode::sandbox)d.targets.push_back({target,health,z<0?100u:150u});
        ++target;
    }
    if(mode!=ForestCourseMode::sandbox)d.time_limit=600;
    if(mode==ForestCourseMode::patrol){
        d.goals={{0,at(0,-64,1),6,4,100,0},
                 {0,at(0,-24,1),6,4,100,0},
                 {0,at(0,24,1),6,4,100,0},
                 {0,at(0,64,1),6,4,100,0},
                 {0,at(0,88,1),6,4,2,1}};
        d.rules={0,0,0,180,360};
    }
    // Trees and bushes outside the range and the alternate drive corridors.
    // Use the same deterministic plant recipe for all three variants.
    for(unsigned iz=0;iz<20;++iz)for(unsigned ix=0;ix<20;++ix){
        const auto hash=vegetation_hash(0xf03e1u+iz*20+ix);
        const unsigned kind=hash%5;
        Plant p{kind<2?PlantKind::tree:kind<4?PlantKind::bush:PlantKind::grass,
            ix*3276+512+((hash>>8)&2047u),iz*3276+512+((hash>>19)&2047u),(hash>>4)&15u};
        const auto pos=plant_position(*g,p);
        if(std::abs(pos.x)<64||road_distance(pos.x,pos.z)<16||
            !plant_visible_on_ground(*g,pos))continue;
        if(std::any_of(d.objects.begin(),d.objects.end(),[&](const auto& o){
            return std::hypot(pos.x-o.prop.center.x,pos.z-o.prop.center.z)<8;
        }))continue;
        if(d.plants.size()==max_plants)break;
        d.plants.push_back(p);
    }
    return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
}
inline std::optional<maps::Definition> expedition_map(std::string_view key){
    if(key=="forest_course")return forest_course(ForestCourseMode::sandbox);
    if(key=="forest_range")return forest_course(ForestCourseMode::training);
    if(key=="forest_patrol")return forest_course(ForestCourseMode::patrol);
    if(key=="crossing_basin"||key=="crossing_trial")return crossing_basin(key=="crossing_trial");
    if(key=="quarry_terraces"||key=="quarry_haul")return quarry_terraces(key=="quarry_haul");
    if(key=="desert_basin"||key=="desert_circuit")return desert_basin(key=="desert_circuit");
    if(key=="alpine_pass"||key=="alpine_ascent")return alpine_pass(key=="alpine_ascent");
    if(key=="river_valley"||key=="river_valley_freight")return river_valley(key=="river_valley_freight");
    if(key=="boulder_yard"){
        maps::Definition d;auto& t=d.terrain;t.nx=t.nz=33;t.x=t.z=-32;t.spacing=2;
        t.heights.assign(33*33,0);t.materials.assign(32*32,Surface::gravel);
        d.spawn={0,1,-24};
        BodyId id=1000;
        for(int z:{-8,4,16})for(int x:{-9,9}){
            const double radius=1.2+0.15*(z+8)/12;
            const double h=0.65+0.1*(z+8)/12;
            d.objects.push_back({{id++,PropKind::boulder,{double(x),h,double(z)},{radius,h,radius},12000,{}},true});
        }
        for(int z:{-12,0,12})for(int x:{-3,3}){
            const double radius=0.5+0.1*(z+12)/12;
            const double h=0.4+0.05*(z+12)/12;
            d.objects.push_back({{id++,PropKind::boulder,{double(x),h,double(z)},{radius,h,radius},1800+100.0*(z+12),{}},false});
        }
        return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
    }
    if(key=="rock_pass"){
        auto map=expedition_map("highland_basin");if(!map)return std::nullopt;
        auto refined=maps::refined_terrain(map->terrain);if(!refined)return std::nullopt;
        map->terrain=std::move(*refined);
        // This is a separate sandbox, not an update to Highland basin.
        // Replace its artificial cover with terrain-integrated rock formations.
        map->objects.clear();
        constexpr std::array<Vec3,6> route{{{0,0,-104},{0,0,-64},{-40,0,-16},{0,0,32},{48,0,64},{0,0,104}}};
        const auto distance=[&](Vec3 p){
            double best=1e9;
            for(std::size_t i=1;i<route.size();++i){
                const auto a=route[i-1],v=route[i]-a;
                const double u=std::clamp(((p.x-a.x)*v.x+(p.z-a.z)*v.z)/(v.x*v.x+v.z*v.z),0.0,1.0);
                best=std::min(best,std::hypot(p.x-a.x-u*v.x,p.z-a.z-u*v.z));
            }
            return best;
        };
        struct Candidate {std::uint32_t hash;Vec3 point;};
        std::vector<Candidate> candidates;
        for(int z=-104;z<=104;z+=24)for(int x=-104;x<=104;x+=24){
            const auto hash=vegetation_hash(0xa6c31u+unsigned(x+104)*257u+unsigned(z+104));
            candidates.push_back({hash,{double(x),0,double(z)}});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.hash<b.hash;});
        std::vector<Vec3> placed;
        for(const auto& candidate:candidates){
            const auto p=candidate.point;
            const bool ridge=(candidate.hash&1u)!=0;
            const double extent=maps::rock_radius(map->terrain,ridge)+1.5*map->terrain.spacing;
            if(distance(p)<extent+12||std::hypot(p.x-map->spawn.x,p.z-map->spawn.z)<extent+16)continue;
            if(std::any_of(placed.begin(),placed.end(),[&](Vec3 q){return std::hypot(p.x-q.x,p.z-q.z)<32;}))continue;
            if(maps::sculpt_rock(*map,p,ridge,(candidate.hash>>4)&15u))placed.push_back(p);
            if(placed.size()==14)break;
        }
        if(placed.size()<8||!maps::valid(*map))return std::nullopt;
        return map;
    }
    if(key=="water_proving_ground"){
        auto d=water_proving_ground();
        return maps::valid(d)?std::optional<maps::Definition>(std::move(d)):std::nullopt;
    }
    const bool woodland=key=="woodland_trail";
    const bool forest=key=="forest_expedition"||woodland;
    const bool sandbox=key=="highland_basin"||forest,ridge=key=="ridge_expedition",rally=key=="dune_rally",
        freight=key=="ravine_freight",training=key=="quarry_range",combined=key=="combined_outpost";
    if(!sandbox&&!ridge&&!rally&&!freight&&!training&&!combined)return std::nullopt;
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=33;t.x=t.z=-128;t.spacing=8;
    const std::vector<Vec3> route=rally?std::vector<Vec3>{{0,0,-104},{-48,0,-72},{-80,0,-16},{-40,0,48},{24,0,88},{80,0,48},{80,0,-24},{32,0,-80},{0,0,-104}}:
        ridge?std::vector<Vec3>{{0,0,-104},{-32,0,-64},{-64,0,-16},{-32,0,24},{32,0,48},{64,0,88},{0,0,104}}:
        freight?std::vector<Vec3>{{0,0,-104},{0,0,-80},{-40,0,-40},{-40,0,8},{24,0,48},{48,0,88}}:
        std::vector<Vec3>{{0,0,-104},{0,0,-64},{-40,0,-16},{0,0,32},{48,0,64},{0,0,104}};
    const auto distance=[&](double x,double z){
        double best=1e9;
        for(std::size_t i=1;i<route.size();++i){
            const auto a=route[i-1],b=route[i],v=b-a;
            const double u=std::clamp(((x-a.x)*v.x+(z-a.z)*v.z)/(v.x*v.x+v.z*v.z),0.0,1.0);
            best=std::min(best,std::hypot(x-a.x-u*v.x,z-a.z-u*v.z));
        }
        return best;
    };
    const auto smooth=[](double v){v=std::clamp(v,0.0,1.0);return v*v*(3-2*v);};
    t.heights.clear();t.materials.clear();
    for(unsigned iz=0;iz<t.nz;++iz)for(unsigned ix=0;ix<t.nx;++ix){
        const double x=t.x+t.spacing*ix,z=t.z+t.spacing*iz;
        const double edge=smooth((std::max(std::abs(x),std::abs(z))-108)/20);
        const double lane=smooth((distance(x,z)-8)/24);
        const double start=smooth((std::hypot(x,z+104)-12)/16);
        const double base=rally?2.8*std::sin((z+0.38*x)/25)+1.4*std::cos(x/18):
            ridge?5*std::sin(z/45)+2.5*std::cos(x/32):
            freight?-4*std::exp(-std::pow((z-4)/28,2))+2*std::sin(x/36):
            2.0*std::sin(z/37)+1.6*std::cos(x/29);
        const double relief=rally?5*std::sin(x/17+z/35):
            training||combined?4*std::cos(x/21)*std::sin(z/26):
            8*std::sin(x/29)*std::cos(z/31)+3*std::cos((x+z)/21);
        t.heights.push_back(std::round((start*(base+lane*relief)+edge*4)*100)/100);
    }
    for(unsigned iz=0;iz+1<t.nz;++iz)for(unsigned ix=0;ix+1<t.nx;++ix){
        const double x=t.x+t.spacing*(ix+0.5),z=t.z+t.spacing*(iz+0.5);
        const auto dist=distance(x,z);
        const auto surface=rally?(dist<10?Surface::gravel:Surface::sand):
            dist<10?Surface::gravel:freight&&std::abs(z-4)<24?Surface::mud:
            ridge&&z>56&&std::abs(x)>48?Surface::ice:
            training||combined?(dist<26?Surface::asphalt:Surface::sand):
            std::abs(x)>76?Surface::gravel:Surface::grass;
        t.materials.push_back(surface);
    }
    const auto ground=maps::ground(d);if(!ground)return std::nullopt;
    const auto at=[&](double x,double z,double lift){return Vec3{x,ground->sample({x,0,z}).height+lift,z};};
    d.spawn=at(0,-104,1);
    // Fixed collidable cover and boulders use existing validated primitives,
    // kept off the main route; no hidden changes to collision or body budget.
    BodyId object_id=1000;
    for(int iz=-2;iz<=2;++iz)for(int ix:{-2,-1,1,2}){
        const double x=ix*40.0+(iz%2)*6,z=iz*40.0+12;
        if(distance(x,z)<16||std::hypot(x,z+104)<24)continue;
        const Vec3 half{2.0+0.5*std::abs(ix),1.2+0.3*std::abs(iz),2.0};
        d.objects.push_back({{object_id++,PropKind::container,at(x,z,half.y),half,100,{}},true});
    }
    if(!sandbox&&!training&&!freight){
        for(std::size_t i=1;i<route.size();++i){
            const auto p=route[i];const bool finish=i+1==route.size();
            d.goals.push_back({0,at(p.x,p.z,1),rally?8.0:6.0,4,rally||!finish?100.0:2.0,finish&&!rally?0.5:0});
        }
        d.time_limit=rally?360:600;
        d.rules={0,0,0,rally?110.0:180.0,rally?220.0:360.0};
    }
    if(freight){
        constexpr BodyId cargo=1200;
        d.objects.push_back({{cargo,PropKind::crate,at(0,-88,0.5),{0.5,0.5,0.5},25,{}},false});
        d.goals.push_back({cargo,at(0,-88,0.5),4,3,2,0.1,maps::CargoCondition::attached});
        for(std::size_t i=2;i<route.size();++i){
            const auto p=route[i];
            d.goals.push_back({cargo,at(p.x,p.z,0.5),7,4,8,0.1,maps::CargoCondition::attached});
        }
        d.goals.push_back({cargo,at(48,88,0.5),7,3,0.5,1,maps::CargoCondition::released});
        d.time_limit=900;d.rules={0,0,0,300,600};
    }
    if(training||combined){
        // Real damageable training targets (not AI bots).
        const std::array<Vec3,6> target_positions{{{-8,0,-72},{12,0,-48},{-24,0,-24},{-26,0,4},{16,0,40},{40,0,80}}};
        BodyId target_id=1300;
        for(const auto p:target_positions){
            d.objects.push_back({{target_id,PropKind::barrel,at(p.x,p.z,0.9),{0.8,0.9,0.8},40,{}},true});
            d.targets.push_back({target_id++,50,100});
        }
        if(training)d.time_limit=600;
    }
    if(forest)populate_forest(d);
    if(woodland){
        unsigned solid=0;
        for(auto& plant:d.plants)if(plant.kind==PlantKind::tree&&solid<max_solid_trees){
            plant.kind=PlantKind::solid_tree;++solid;
        }
    }
    if(!maps::valid(d))return std::nullopt;
    return d;
}
} // namespace cv::engineering
