#pragma once
#include "replay_timeline.h"
namespace cv::replay {
inline constexpr std::uint32_t archive_v2_magic=0x32505243u; // CRP2
inline constexpr std::size_t ground_limit=96u*1024u;
inline constexpr std::uint32_t water_ground_magic=0x31525743u; // CWR1 optional extension
inline constexpr std::uint32_t plant_ground_magic=0x31505643u; // CVP1 optional extension
// Immutable terrain only. No map rules, scripts, drafts, player names or secrets.
inline std::optional<Bytes> encode_ground(const physics::Ground& g){
    if(!g.valid()||std::abs(g.height)>10000||(g.boundary&&std::abs(*g.boundary)>10000))return std::nullopt;
    net::Writer w;w.f32(g.height);w.u8(static_cast<std::uint8_t>(g.base));w.u8(static_cast<std::uint8_t>(g.beyond));
    w.u8(g.boundary?1:0);if(g.boundary)w.f32(*g.boundary);
    w.u8(g.field?1:0);
    if(g.field){
        const auto& f=*g.field;
        w.u32(static_cast<std::uint32_t>(f.width()));w.u32(static_cast<std::uint32_t>(f.depth()));
        w.f32(f.x_origin());w.f32(f.z_origin());w.f32(f.spacing());
        for(double h:f.heights())w.f32(h);
        w.u8(f.materials().empty()?0:1);
        for(auto m:f.materials())w.u8(static_cast<std::uint8_t>(m));
    }
    if(!g.water.empty()){
        w.u32(water_ground_magic);w.u8(static_cast<std::uint8_t>(g.water.size()));
        // Preserve water coordinates exactly: replay heightfields use f32
        // origins, so normalize the region bounds to the recorded field.
        const auto& f=*g.field;
        const double x0=static_cast<float>(f.x_origin()),z0=static_cast<float>(f.z_origin()),s=static_cast<float>(f.spacing());
        const double x1=x0+double(f.width()-1)*s,z1=z0+double(f.depth()-1)*s;
        std::vector<physics::WaterRegion> recorded;
        for(const auto& r:g.water){
            physics::WaterRegion v{std::max(x0,r.x_min),std::max(z0,r.z_min),std::min(x1,r.x_max),std::min(z1,r.z_max),r.level};
            recorded.push_back(v);
            for(double d:{v.x_min,v.z_min,v.x_max,v.z_max,v.level})w.u64(std::bit_cast<std::uint64_t>(d));
        }
        // Check the rounded field and extension before accepting a recording.
        auto rounded=physics::Heightfield::create(f.width(),f.depth(),x0,z0,s,f.heights(),f.materials());
        if(!rounded||!physics::valid_water_regions(recorded,&*rounded))return std::nullopt;
    }
    if(g.vegetation){
        const auto& plants=g.vegetation->plants();
        if(plants.empty()||plants.size()>physics::max_plants)return std::nullopt;
        w.u32(plant_ground_magic);w.u32(static_cast<std::uint32_t>(plants.size()));
        for(const auto& p:plants){
            w.u8(static_cast<std::uint8_t>(p.kind));w.u32(p.u|(p.v<<16));w.u8(static_cast<std::uint8_t>(p.variant));
        }
    }
    auto data=w.finish();if(data.size()>ground_limit)return std::nullopt;return data;
}
inline std::optional<physics::Ground> decode_ground(std::span<const std::uint8_t> bytes){
    if(bytes.size()<8||bytes.size()>ground_limit)return std::nullopt;
    net::Reader r(bytes);physics::Ground g;g.height=r.f32();g.base=static_cast<physics::Surface>(r.u8());g.beyond=static_cast<physics::Surface>(r.u8());
    const auto boundary=r.u8();if(boundary>1)return std::nullopt;if(boundary)g.boundary=r.f32();
    const auto field=r.u8();if(field>1||!r.good()||!g.valid()||std::abs(g.height)>10000||(g.boundary&&std::abs(*g.boundary)>10000))return std::nullopt;
    if(field){
        const auto nx=r.u32(),nz=r.u32();const auto x=r.f32(),z=r.f32(),spacing=r.f32();
        if(!r.good()||nx<2||nx>129||nz<2||nz>129)return std::nullopt;
        std::vector<double> heights;heights.reserve(nx*nz);
        for(unsigned i=0;i<nx*nz;++i)heights.push_back(r.f32());
        const auto material=r.u8();if(!r.good()||material>1)return std::nullopt;
        std::vector<physics::Surface> materials;
        if(material)for(unsigned i=0;i<(nx-1)*(nz-1);++i)materials.push_back(static_cast<physics::Surface>(r.u8()));
        auto f=physics::Heightfield::create(nx,nz,x,z,spacing,std::move(heights),std::move(materials));
        if(!f)return std::nullopt;
        g.field=std::make_shared<physics::Heightfield>(std::move(*f));
    }
    // Canonical extension order: optional water, then optional vegetation.
    if(!r.done()){
        auto magic=r.u32();
        if(magic==water_ground_magic){
            const auto count=r.u8();if(!count||count>physics::max_water_regions)return std::nullopt;
            const auto f64=[&](){return std::bit_cast<double>(r.u64());};
            for(unsigned i=0;i<count;++i)g.water.push_back({f64(),f64(),f64(),f64(),f64()});
            if(r.done())return g.valid()?std::optional<physics::Ground>(std::move(g)):std::nullopt;
            magic=r.u32();
        }
        if(magic==plant_ground_magic){
            const auto count=r.u32();if(!count||count>physics::max_plants)return std::nullopt;
            std::vector<physics::Plant> plants;plants.reserve(count);
            for(unsigned i=0;i<count;++i){
                const auto kind=static_cast<physics::PlantKind>(r.u8());
                const auto uv=r.u32();const auto variant=r.u8();
                plants.push_back({kind,uv&65535u,uv>>16,variant});
            }
            auto set=physics::PlantSet::create(std::move(plants));if(!set)return std::nullopt;
            g.vegetation=std::make_shared<const physics::PlantSet>(std::move(*set));
        }else return std::nullopt;
    }
    if(!r.done()||!g.valid())return std::nullopt;
    return g;
}
inline std::optional<Bytes> pack_archive(const Timeline& timeline,std::span<const std::uint8_t> ground){
    auto inner=timeline.finish();if(!inner||ground.empty()||ground.size()>ground_limit||inner->size()+ground.size()+16>archive_limit)return std::nullopt;
    net::Writer w;w.u32(archive_v2_magic);w.u32(static_cast<std::uint32_t>(timeline.count()));w.u32(static_cast<std::uint32_t>(ground.size()));
    auto out=w.finish();out.reserve(inner->size()+ground.size()+16);
    out.insert(out.end(),ground.begin(),ground.end());out.insert(out.end(),inner->begin(),inner->end());
    net::Writer crc;crc.u32(crc32(out));auto tail=crc.finish();out.insert(out.end(),tail.begin(),tail.end());return out;
}
struct Archive {
    Timeline timeline;
    physics::Ground ground;
    bool has_terrain{};
    static std::optional<Archive> decode(std::span<const std::uint8_t> bytes){
        if(bytes.size()<12||bytes.size()>archive_limit)return std::nullopt;
        net::Reader head(bytes.first(8));const auto magic=head.u32(),count=head.u32();
        if(magic==archive_magic){auto timeline=Timeline::decode(bytes);if(!timeline)return std::nullopt;return Archive{std::move(*timeline),{},false};}
        if(magic!=archive_v2_magic||bytes.size()<28||count==0||count>count_limit)return std::nullopt;
        net::Reader len(bytes.subspan(8,4)),crc(bytes.last(4));const auto size=len.u32();
        if(size<8||size>ground_limit||size>bytes.size()-28||crc.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
        auto terrain=decode_ground(bytes.subspan(12,size));
        auto timeline=Timeline::decode(bytes.subspan(12+size,bytes.size()-16-size));
        if(!terrain||!timeline||timeline->count()!=count)return std::nullopt;
        return Archive{std::move(*timeline),std::move(*terrain),true};
    }
};
}
