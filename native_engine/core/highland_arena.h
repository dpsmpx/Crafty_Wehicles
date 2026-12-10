#pragma once
#include "bot_navigation.h"
namespace cv::play {
// Original rotationally symmetric large arena. Dry central and flank
// corridors remain open; the two side basins are optional obstacles.
inline constexpr std::array<Vec3,4> highland_starts{{{-16,1,-64},{16,1,64},{16,1,-64},{-16,1,64}}};
inline maps::Definition highland_battlefield(){
    maps::Definition d;auto& t=d.terrain;t.nx=t.nz=65;t.x=t.z=-128;t.spacing=4;
    t.heights.clear();t.materials.clear();
    const auto height=[](double x,double z){
        const double ax=std::abs(x),az=std::abs(z);
        const double hill=std::max(0.0,1-std::hypot((ax-48)/20,(az-36)/24));
        const double basin=std::max(0.0,1-std::hypot((ax-84)/24,z/32));
        const double rim=std::max(0.0,(std::max(ax,az)-112)/4);
        return std::round((5*hill-4*basin+rim)*100)/100;
    };
    for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x)
        t.heights.push_back(height(t.x+t.spacing*x,t.z+t.spacing*z));
    for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
        const double ax=std::abs(t.x+t.spacing*(x+0.5)),az=std::abs(t.z+t.spacing*(z+0.5));
        t.materials.push_back(ax<8?Surface::asphalt:std::abs(ax-28)<8?Surface::gravel:
            (ax>60&&ax<108&&az<32)?Surface::sand:Surface::grass);
    }
    d.spawn=highland_starts[0];
    d.water={{-108,-32,-60,32,-1},{60,-32,108,32,-1}};
    BodyId id=1000;
    for(int sign:{-1,1}){
        const double edge=124.0*sign;
        // Segmented walls sit on the raised rim; no long giant collider.
        for(int p:{-93,-31,31,93}){
            d.objects.push_back({{id++,PropKind::platform,{edge,5,double(p)},{0.5,2,31},100,{}},true});
            d.objects.push_back({{id++,PropKind::platform,{double(p),5,edge},{31,2,0.5},100,{}},true});
        }
    }
    for(int sx:{-1,1})for(int sz:{-1,1}){
        d.objects.push_back({{id++,PropKind::platform,{12.0*sx,1.5,16.0*sz},{4,1.5,2},100,{}},true});
        d.objects.push_back({{id++,PropKind::boulder,{40.0*sx,1.2,12.0*sz},{2,1.2,2},12000,{}},true});
    }
    return d;
}
inline bool highland_spawn_clear(const Ground& g,Vec3 p){
    const auto area=navigation_area(g);
    // Check a conservative flat, dry staging pad before real body admission.
    for(int x:{-6,0,6})for(int z:{-6,0,6}){
        const auto q=p+Vec3{double(x),0,double(z)};
        const auto s=g.sample(q);
        if(!area.contains(q)||std::abs(s.height-(p.y-1))>0.1||s.normal.y<0.98||g.water_at(q))return false;
    }
    return true;
}
inline constexpr bool highland_reverse_heading(unsigned slot){return slot%2!=0;}
}
