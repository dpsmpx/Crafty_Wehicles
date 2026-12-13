#pragma once
#include "net_snapshot.h"
namespace cv::net {
// Shared visual extension for LAN and replay. Only catalog IDs and
// bounded presentation state are accepted, never arbitrary meshes.
inline bool has_electrical(const render::Instance& i){return i.electrical_level!=-1.0;}
inline bool has_motion(const render::Instance& i){return i.motion_level!=-1.0;}
inline bool has_state(const render::Instance& i){return has_electrical(i)||has_motion(i);}
inline bool has_state(const render::Scene& scene){
    return std::any_of(scene.instances.begin(),scene.instances.end(),[](const auto& i){return has_state(i);});
}
inline bool valid_motion(const render::Instance& i){
    if(!has_motion(i))return true;
    return !has_electrical(i)&&std::isfinite(i.motion_level)&&i.motion_level>=0&&i.motion_level<=1&&
        i.key.kind==render::Kind::part&&i.key.piece==0&&render::rotating_model(i.visual_id);
}
inline bool has_visual(const render::Instance& i){
    return !i.visual_id.empty()||i.grip_closed||i.visual_health!=1.0||has_state(i);
}
inline bool valid_electrical(const render::Instance& i){
    if(!has_electrical(i))return true;
    if(!std::isfinite(i.electrical_level)||i.electrical_level<0||i.electrical_level>1||
       i.key.kind!=render::Kind::part||i.key.piece!=0)return false;
    const auto* spec=domain::find_spec(i.visual_id);
    if(!spec)return false;
    if(spec->id=="switch")return i.electrical_level==0||i.electrical_level==1;
    return spec->id=="lamp"||spec->capacity>0;
}
inline bool valid_visual(const render::Instance& i){
    if(!std::isfinite(i.visual_health)||i.visual_health<0||i.visual_health>1||i.visual_id.size()>32||!valid_electrical(i)||!valid_motion(i))return false;
    if(i.visual_id.empty())return !i.grip_closed&&(!has_visual(i)||i.key.kind==render::Kind::beam);
    if(i.visual_id==render::rock_visual){
        if((i.key.kind!=render::Kind::prop&&i.key.kind!=render::Kind::obstacle)||
           i.key.piece!=0||i.shape.kind!=physics::ShapeKind::prism24||i.grip_closed||i.visual_health!=1||has_state(i))return false;
        for(const auto& axis:i.visual_axes)if(!physics::finite(axis)||std::abs(physics::norm(axis)-1)>0.001)return false;
        return physics::norm(physics::operator-(physics::cross(i.visual_axes[0],i.visual_axes[1]),i.visual_axes[2]))<0.002;
    }
    const auto* spec=domain::find_spec(i.visual_id);
    if(!spec||(i.key.kind!=render::Kind::part&&i.key.kind!=render::Kind::wheel)||
       (i.key.kind==render::Kind::wheel&&!spec->has(domain::Flag::wheel))||
       (i.grip_closed&&i.visual_id!="gripper"))return false;
    if(i.key.piece>=static_cast<unsigned>(spec->size.x*spec->size.y*spec->size.z))return false;
    // Vec3 is declared in vehicle, while vector math lives in physics.
    // Qualify calls explicitly rather than relying on ADL (which finds
    // vehicle::cross for integer Cell instead).
    for(const auto& axis:i.visual_axes)
        if(!physics::finite(axis)||std::abs(physics::norm(axis)-1)>0.001)return false;
    return physics::norm(physics::operator-(physics::cross(i.visual_axes[0],i.visual_axes[1]),i.visual_axes[2]))<0.002;
}
inline constexpr std::uint32_t wheel_mount_extension=0x31534d57u; // WMS1
inline bool valid_wheel_mounts(const render::Scene& scene){
    if(scene.wheel_mounts.empty())return true;
    if(scene.wheel_mounts.size()>scene.instances.size()||scene.wheel_mounts.size()>2048)return false;
    const auto valid_mount=[](const render::WheelMountVisual& wheel,Vec3 hub){
        return bounded(wheel.attachment,10000)&&bounded(wheel.mount,10000)&&bounded(wheel.hub,10000)&&
            std::abs(norm(wheel.attachment-wheel.mount)-0.5)<=0.005&&
            norm(wheel.hub-wheel.mount)<=1.81&&norm(wheel.hub-hub)<=0.005;
    };
    const auto by_key=[](const auto& a,const auto& b){return a.key<b.key;};
    if(std::is_sorted(scene.instances.begin(),scene.instances.end(),by_key)&&
       std::is_sorted(scene.wheel_mounts.begin(),scene.wheel_mounts.end(),by_key)){
        // Linear merge, no tree allocations for canonical scenes.
        auto hub=scene.instances.begin();
        const render::Key* previous=nullptr;
        for(const auto& wheel:scene.wheel_mounts){
            if(previous&&*previous==wheel.key)return false;
            previous=&wheel.key;
            while(hub!=scene.instances.end()&&hub->key<wheel.key)++hub;
            if(hub==scene.instances.end()||hub->key!=wheel.key||hub->key.kind!=render::Kind::wheel||
               !valid_mount(wheel,hub->shape.center))return false;
        }
        return true;
    }
    std::map<render::Key,Vec3> hubs;
    for(const auto& instance:scene.instances)if(instance.key.kind==render::Kind::wheel)hubs.emplace(instance.key,instance.shape.center);
    std::set<render::Key> seen;
    for(const auto& wheel:scene.wheel_mounts){
        auto it=hubs.find(wheel.key);
        if(it==hubs.end()||!seen.insert(wheel.key).second||!valid_mount(wheel,it->second))return false;
    }
    return true;
}
inline std::optional<Bytes> encode_visual(const render::Scene& scene,bool electrical=false){
    if(scene.instances.size()>2048||scene.actuator_rods.size()>256||!valid_wheel_mounts(scene))return std::nullopt;
    std::size_t size=8+scene.actuator_rods.size()*24;
    if(!scene.wheel_mounts.empty())size+=8+scene.wheel_mounts.size()*44;
    for(const auto& i:scene.instances){
        if(!valid_visual(i)||(!electrical&&has_state(i)))return std::nullopt;
        size+=6+(electrical?1u:0u)+i.visual_id.size()+(i.visual_id.empty()?0u:36u);
    }
    net::Writer w;w.reserve(size);w.u32(static_cast<std::uint32_t>(scene.instances.size()));
    for(const auto& i:scene.instances){
        w.u8(static_cast<std::uint8_t>(i.visual_id.size()));
        for(char ch:i.visual_id)w.u8(static_cast<std::uint8_t>(ch));
        if(!i.visual_id.empty())for(auto axis:i.visual_axes)w.vec(axis);
        w.f32(i.visual_health);w.u8(i.grip_closed?1:0);
        // 255 is unknown; 0..254 represent [0,1], exact at endpoints.
        if(electrical){
            const auto level=has_motion(i)?i.motion_level:i.electrical_level;
            w.u8(has_state(i)?static_cast<std::uint8_t>(std::lround(level*254)):255);
        }
    }
    w.u32(static_cast<std::uint32_t>(scene.actuator_rods.size()));
    for(const auto& rod:scene.actuator_rods){
        if(!net::bounded(rod.a,10000)||!net::bounded(rod.b,10000))return std::nullopt;
        w.vec(rod.a);w.vec(rod.b);
    }
    if(!scene.wheel_mounts.empty()){
        w.u32(wheel_mount_extension);w.u32(static_cast<std::uint32_t>(scene.wheel_mounts.size()));
        for(const auto& mount:scene.wheel_mounts){
            w.u32(mount.key.id);w.u32(mount.key.player);
            w.vec(mount.attachment);w.vec(mount.mount);w.vec(mount.hub);
        }
    }
    return w.finish();
}
inline bool decode_visual(std::span<const std::uint8_t> bytes,render::Scene& scene,bool electrical=false){
    net::Reader r(bytes);
    if(r.u32()!=scene.instances.size()||!r.good())return false;
    for(auto& i:scene.instances){
        const auto size=r.u8();if(size>32||!r.good())return false;
        if(size){
            const auto raw=r.take(size);
            if(!r.good())return false;
            const std::string_view id(reinterpret_cast<const char*>(raw.data()),raw.size());
            if(id==render::rock_visual)i.visual_id=render::rock_visual;
            else{
                const auto* spec=domain::find_spec(id);if(!spec)return false;
                i.visual_id=spec->id; // canonical static catalog lifetime
            }
            for(auto& axis:i.visual_axes)axis=r.vec();
        }
        i.visual_health=r.f32();const auto grip=r.u8();i.grip_closed=grip==1;
        const auto level=electrical?r.u8():255;
        const auto state=level==255?-1.0:double(level)/254;
        i.electrical_level=render::rotating_model(i.visual_id)?-1:state;
        i.motion_level=render::rotating_model(i.visual_id)?state:-1;
        if(!r.good()||grip>1||!valid_visual(i))return false;
    }
    const auto rods=r.u32();if(rods>256||!r.good())return false;
    scene.actuator_rods.reserve(rods);
    for(unsigned k=0;k<rods;++k){
        render::Segment rod{r.vec(),r.vec()};
        if(!r.good()||!net::bounded(rod.a,10000)||!net::bounded(rod.b,10000))return false;
        scene.actuator_rods.push_back(rod);
    }
    scene.wheel_mounts.clear();
    if(!r.done()){
        if(r.u32()!=wheel_mount_extension)return false;
        const auto count=r.u32();if(!r.good()||count==0||count>2048||count>scene.instances.size())return false;
        scene.wheel_mounts.reserve(count);
        for(unsigned k=0;k<count;++k){
            const auto id=r.u32(),player=r.u32();
            render::WheelMountVisual mount{r.vec(),r.vec(),r.vec(),{render::Kind::wheel,id,0,player}};
            if(!r.good())return false;
            scene.wheel_mounts.push_back(mount);
        }
        if(!valid_wheel_mounts(scene))return false;
        std::sort(scene.wheel_mounts.begin(),scene.wheel_mounts.end(),[](const auto& x,const auto& y){return x.key<y.key;});
    }
    return r.done();
}
// Preserve the old snapshot codec for legacy replay frames and tests.
// LAN v20 accepts both visual envelopes and may fall back to a base snapshot if
// the detailed state would exceed the publication budget.
inline std::optional<Bytes> encode_visual_snapshot(Snapshot s){
    render::sort_scene(s.scene);
    auto base=encode(s);if(!base)return std::nullopt;
    const bool electrical=has_state(s.scene);
    auto visual=encode_visual(s.scene,electrical);if(!visual)return std::nullopt;
    constexpr std::size_t publication_limit=max_snapshot-16*1024;
    if(17+base->size()+visual->size()>publication_limit)return base;
    Writer w;w.reserve(17+base->size()+visual->size());
    w.header(electrical?Kind::snapshot_visual_state:Kind::snapshot_visual,s.epoch);w.u32(static_cast<std::uint32_t>(base->size()));
    auto out=w.finish();out.insert(out.end(),base->begin(),base->end());out.insert(out.end(),visual->begin(),visual->end());
    return out;
}
inline std::optional<Snapshot> decode_visual_snapshot(std::span<const std::uint8_t> data){
    if(data.size()<33||data.size()>max_snapshot)return std::nullopt;
    if(data[4]==static_cast<std::uint8_t>(Kind::snapshot))return decode_snapshot(data);
    const bool electrical=data[4]==static_cast<std::uint8_t>(Kind::snapshot_visual_state);
    Reader r(data.first(17));auto epoch=r.header(electrical?Kind::snapshot_visual_state:Kind::snapshot_visual);const auto len=r.u32();
    if(!epoch||!r.done()||len<33||len>data.size()-17)return std::nullopt;
    auto base=decode_snapshot(data.subspan(17,len));
    if(!base||base->epoch!=*epoch||!decode_visual(data.subspan(17+len),base->scene,electrical))return std::nullopt;
    return base;
}

} // namespace cv::net
