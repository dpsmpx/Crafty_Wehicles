#pragma once
#include "net_wire.h"
#include "render_scene_values.h"
#include <set>
namespace cv::net {
struct Snapshot {
    std::uint64_t epoch{},tick{};
    render::Scene scene;
};
inline bool bounded(Vec3 v,double limit){return finite(v)&&std::abs(v.x)<=limit&&std::abs(v.y)<=limit&&std::abs(v.z)<=limit;}
inline bool valid(const render::Instance& i){
    const auto& b=i.shape;
    if(static_cast<unsigned>(i.key.kind)>static_cast<unsigned>(render::Kind::flex)||!i.key.id||
       static_cast<unsigned>(b.kind)>static_cast<unsigned>(ShapeKind::prism24)||!bounded(b.center,10000)||!bounded(b.half,100)||
       b.half.x<=0||b.half.y<=0||b.half.z<=0||!bounded(i.color,1)||i.color.x<0||i.color.y<0||i.color.z<0)return false;
    for(auto a:b.axes)if(!finite(a)||std::abs(norm(a)-1)>0.001)return false;
    return norm(cross(b.axes[0],b.axes[1])-b.axes[2])<0.002;
}
inline bool valid(const Snapshot& s){
    if(!s.epoch||s.scene.instances.size()>2048||s.scene.ropes.size()>256||s.scene.springs.size()>256)return false;
    // Captured/decoded scenes normally arrive sorted. Validate each
    // entry regardless of order; only allocate the duplicate index on
    // the legacy unsorted path. Adjacent duplicates always fail.
    bool sorted=true;
    const render::Key* previous=nullptr;
    for(const auto& i:s.scene.instances){
        if(!valid(i))return false;
        if(previous){
            if(*previous==i.key)return false;
            if(i.key<*previous)sorted=false;
        }
        previous=&i.key;
    }
    if(!sorted){
        std::set<render::Key> keys;
        for(const auto& i:s.scene.instances)if(!keys.insert(i.key).second)return false;
    }
    for(const auto* links:{&s.scene.ropes,&s.scene.springs})
        for(const auto& l:*links)if(!bounded(l.a,10000)||!bounded(l.b,10000))return false;
    return true;
}
inline std::optional<Bytes> encode(const Snapshot& s){
    if(!valid(s))return std::nullopt;
    Writer w;w.reserve(33+s.scene.instances.size()*90+(s.scene.ropes.size()+s.scene.springs.size())*24);
    w.header(Kind::snapshot,s.epoch);w.u64(s.tick);
    w.u32(static_cast<std::uint32_t>(s.scene.instances.size()));
    w.u32(static_cast<std::uint32_t>(s.scene.ropes.size()));w.u32(static_cast<std::uint32_t>(s.scene.springs.size()));
    for(const auto& i:s.scene.instances){
        w.u8(static_cast<std::uint8_t>(i.key.kind));w.u32(i.key.id);w.u32(i.key.piece);w.u32(i.key.player);w.u32(i.owner);
        w.u8(static_cast<std::uint8_t>(i.shape.kind));w.vec(i.shape.center);w.vec(i.shape.half);
        for(auto axis:i.shape.axes)w.vec(axis);
        w.vec(i.color);
    }
    for(const auto* links:{&s.scene.ropes,&s.scene.springs})for(const auto& l:*links){w.vec(l.a);w.vec(l.b);}
    auto bytes=w.finish();if(bytes.size()>max_snapshot)return std::nullopt;return bytes;
}
inline std::optional<Snapshot> decode_snapshot(std::span<const std::uint8_t> data){
    if(data.size()>max_snapshot||data.size()<33)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::snapshot);if(!epoch)return std::nullopt;
    Snapshot s;s.epoch=*epoch;s.tick=r.u64();const auto count=r.u32(),ropes=r.u32(),springs=r.u32();
    if(!r.good()||count>2048||ropes>256||springs>256||data.size()!=33+std::size_t(count)*90+std::size_t(ropes+springs)*24)return std::nullopt;
    s.scene.instances.reserve(count);s.scene.ropes.reserve(ropes);s.scene.springs.reserve(springs);
    for(std::uint32_t n=0;n<count;++n){
        render::Instance i;i.key.kind=static_cast<render::Kind>(r.u8());i.key.id=r.u32();i.key.piece=r.u32();i.key.player=r.u32();i.owner=r.u32();
        i.shape.kind=static_cast<ShapeKind>(r.u8());i.shape.center=r.vec();i.shape.half=r.vec();
        for(auto& axis:i.shape.axes)axis=r.vec();
        i.color=r.vec();s.scene.instances.push_back(i);
    }
    for(auto [links,n]:{std::pair{&s.scene.ropes,ropes},std::pair{&s.scene.springs,springs}})
        for(std::uint32_t i=0;i<n;++i)links->push_back({r.vec(),r.vec()});
    if(!r.done()||!valid(s))return std::nullopt;
    render::sort_scene(s.scene);return s;
}

} // namespace cv::net
