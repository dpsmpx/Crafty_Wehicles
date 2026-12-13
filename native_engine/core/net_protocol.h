#pragma once
#include "arena_scene.h"
#include <bit>
#include <span>
#include "coop_cargo.h"
namespace cv::net {
using namespace cv::physics;
// Versioned little-endian wire format; the transport authenticates the
// peer and supplies its bound player ID, not the incoming packet.
inline constexpr std::uint32_t magic=0x31564e43u;
inline constexpr std::size_t max_snapshot=256*1024;
enum class Kind:std::uint8_t {input=1,snapshot=2,hello=3,welcome=4,equipment=5,receipt=6,modules=7,cargo_progress=8,roster=9,ping=10,pong=11,state_bundle=12,resync=13,resume=14,lobby_vote=15,match_history=16,draft_hello=17,draft_proposal=18,draft_state=19,draft_merge=20,draft_patch=21,draft_patch_merge=22,snapshot_visual=23,snapshot_visual_state=24,build_policy=25,build_request=26,build_receipt=27,layout_revision=28,layout_request=29,layout_state=30};
using Bytes=std::vector<std::uint8_t>;
class Writer {
    Bytes out_;
public:
    void u8(std::uint8_t x){out_.push_back(x);}
    void u32(std::uint32_t x){for(unsigned i=0;i<4;++i)u8(static_cast<std::uint8_t>(x>>(8*i)));}
    void u64(std::uint64_t x){for(unsigned i=0;i<8;++i)u8(static_cast<std::uint8_t>(x>>(8*i)));}
    void f32(double x){u32(std::bit_cast<std::uint32_t>(static_cast<float>(x)));}
    void vec(Vec3 x){f32(x.x);f32(x.y);f32(x.z);}
    void header(Kind kind,std::uint64_t epoch){u32(magic);u8(static_cast<std::uint8_t>(kind));u64(epoch);}
    Bytes finish(){return std::move(out_);}
};
class Reader {
    std::span<const std::uint8_t> in_;std::size_t pos_=0;bool ok_=true;
public:
    explicit Reader(std::span<const std::uint8_t> in):in_(in){}
    std::uint8_t u8(){if(pos_>=in_.size()){ok_=false;return 0;}return in_[pos_++];}
    std::uint32_t u32(){std::uint32_t x=0;for(unsigned i=0;i<4;++i)x|=std::uint32_t(u8())<<(i*8);return x;}
    std::uint64_t u64(){std::uint64_t x=0;for(unsigned i=0;i<8;++i)x|=std::uint64_t(u8())<<(i*8);return x;}
    double f32(){auto x=std::bit_cast<float>(u32());if(!std::isfinite(x))ok_=false;return x;}
    Vec3 vec(){return {f32(),f32(),f32()};}
    std::optional<std::uint64_t> header(Kind k){
        if(u32()!=magic||u8()!=static_cast<std::uint8_t>(k))return std::nullopt;
        auto e=u64();if(!ok_||!e)return std::nullopt;return e;
    }
    bool good()const{return ok_;}
    bool done()const{return ok_&&pos_==in_.size();}
};
struct Input {
    std::uint64_t epoch{},sequence{},tick{};
    DriverInput drive;
};
inline bool valid(const Input& i){
    return i.epoch&&i.sequence&&std::isfinite(i.drive.throttle)&&std::abs(i.drive.throttle)<=1&&std::isfinite(i.drive.steer)&&std::abs(i.drive.steer)<=1;
}
inline std::optional<Bytes> encode(const Input& i){
    if(!valid(i))return std::nullopt;
    Writer w;w.header(Kind::input,i.epoch);w.u64(i.sequence);w.u64(i.tick);
    w.f32(i.drive.throttle);w.f32(i.drive.steer);w.u8(i.drive.brake?1:0);return w.finish();
}
inline std::optional<Input> decode_input(std::span<const std::uint8_t> data){
    if(data.size()!=38)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::input);if(!epoch)return std::nullopt;
    Input i;i.epoch=*epoch;i.sequence=r.u64();i.tick=r.u64();
    i.drive.throttle=r.f32();i.drive.steer=r.f32();auto brake=r.u8();i.drive.brake=brake!=0;
    if(brake>1||!r.done()||!valid(i))return std::nullopt;
    return i;
}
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
    std::set<render::Key> keys;
    for(const auto& i:s.scene.instances)if(!valid(i)||!keys.insert(i.key).second)return false;
    for(const auto* links:{&s.scene.ropes,&s.scene.springs})
        for(const auto& l:*links)if(!bounded(l.a,10000)||!bounded(l.b,10000))return false;
    return true;
}
inline std::optional<Bytes> encode(const Snapshot& s){
    if(!valid(s))return std::nullopt;
    Writer w;w.header(Kind::snapshot,s.epoch);w.u64(s.tick);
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
    std::map<render::Key,Vec3> hubs;
    for(const auto& instance:scene.instances)if(instance.key.kind==render::Kind::wheel)hubs.emplace(instance.key,instance.shape.center);
    std::set<render::Key> seen;
    for(const auto& wheel:scene.wheel_mounts){
        auto it=hubs.find(wheel.key);
        if(it==hubs.end()||!seen.insert(wheel.key).second||
           !bounded(wheel.attachment,10000)||!bounded(wheel.mount,10000)||!bounded(wheel.hub,10000)||
           std::abs(norm(wheel.attachment-wheel.mount)-0.5)>0.005||
           norm(wheel.hub-wheel.mount)>1.81||norm(wheel.hub-it->second)>0.005)return false;
    }
    return true;
}
inline std::optional<Bytes> encode_visual(const render::Scene& scene,bool electrical=false){
    if(scene.instances.size()>2048||scene.actuator_rods.size()>256||!valid_wheel_mounts(scene))return std::nullopt;
    net::Writer w;w.u32(static_cast<std::uint32_t>(scene.instances.size()));
    for(const auto& i:scene.instances){
        if(!valid_visual(i)||(!electrical&&has_state(i)))return std::nullopt;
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
            std::string id;id.reserve(size);
            for(unsigned k=0;k<size;++k)id.push_back(static_cast<char>(r.u8()));
            if(!r.good())return false;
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
    Writer w;w.header(electrical?Kind::snapshot_visual_state:Kind::snapshot_visual,s.epoch);w.u32(static_cast<std::uint32_t>(base->size()));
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
enum class EquipmentAction:std::uint8_t {
    attach,release,reel_in,reel_out,reel_stop,grip_close,grip_open,mechanism_min,mechanism_mid,mechanism_max,mechanism_hold,shift_up,shift_down,pulse_fire,pulse_reload,service
};
struct EquipmentCommand {std::uint64_t epoch{},sequence{},tick{};EquipmentAction action{};PartId part{};};
inline bool valid(const EquipmentCommand& c){
    const auto action=static_cast<unsigned>(c.action);
    if(!c.epoch||!c.sequence||action>static_cast<unsigned>(EquipmentAction::service))return false;
    const bool shift=c.action==EquipmentAction::shift_up||c.action==EquipmentAction::shift_down;
    const bool pulse=c.action==EquipmentAction::pulse_fire||c.action==EquipmentAction::pulse_reload;
    return (shift||c.action==EquipmentAction::service)?c.part==0:pulse?c.part>=1&&c.part<=4:c.part>0&&c.part<=100000000;
}
inline std::optional<Bytes> encode(const EquipmentCommand& c){
    if(!valid(c))return std::nullopt;
    Writer w;w.header(Kind::equipment,c.epoch);w.u64(c.sequence);w.u64(c.tick);w.u8(static_cast<std::uint8_t>(c.action));w.u32(c.part);return w.finish();
}
inline std::optional<EquipmentCommand> decode_equipment(std::span<const std::uint8_t> data){
    if(data.size()!=34)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::equipment);if(!epoch)return std::nullopt;
    EquipmentCommand c{*epoch,r.u64(),r.u64(),static_cast<EquipmentAction>(r.u8()),r.u32()};
    return r.done()&&valid(c)?std::optional<EquipmentCommand>(c):std::nullopt;
}
struct Receipt {std::uint64_t epoch{},sequence{};bool accepted{};};
inline Bytes encode_receipt(Receipt r){
    Writer w;w.header(Kind::receipt,r.epoch);w.u64(r.sequence);w.u8(r.accepted?1:0);return w.finish();
}
inline std::optional<Receipt> decode_receipt(std::span<const std::uint8_t> data){
    if(data.size()!=22)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::receipt);if(!epoch)return std::nullopt;
    Receipt out{*epoch,r.u64(),false};const auto flag=r.u8();out.accepted=flag!=0;
    return r.done()&&out.sequence&&flag<=1?std::optional<Receipt>(out):std::nullopt;
}
// Separate serial space from equipment and drive input. Permission revision
// prevents queued requests from crossing a revoke/re-enable boundary.
struct BuildPolicy {std::uint64_t epoch{},revision{};bool allowed{};};
inline Bytes encode_build_policy(BuildPolicy p){
    Writer w;w.header(Kind::build_policy,p.epoch);w.u64(p.revision);w.u8(p.allowed?1:0);return w.finish();
}
inline std::optional<BuildPolicy> decode_build_policy(std::span<const std::uint8_t> data){
    if(data.size()!=22)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::build_policy);if(!epoch)return std::nullopt;
    const auto revision=r.u64();const auto allowed=r.u8();
    if(!r.done()||!revision||allowed>1)return std::nullopt;
    return BuildPolicy{*epoch,revision,allowed!=0};
}
struct BuildRequest {std::uint64_t epoch{},revision{},serial{};std::string placement;};
inline bool valid(const BuildRequest& p){
    return p.epoch&&p.revision&&p.serial&&!p.placement.empty()&&p.placement.size()<=64&&
        std::all_of(p.placement.begin(),p.placement.end(),[](char x){return (x>='a'&&x<='z')||(x>='0'&&x<='9')||x=='_'||x==':';});
}
inline std::optional<Bytes> encode_build_request(const BuildRequest& p){
    if(!valid(p))return std::nullopt;
    Writer w;w.header(Kind::build_request,p.epoch);w.u64(p.revision);w.u64(p.serial);
    for(char x:p.placement)w.u8(static_cast<std::uint8_t>(x));
    return w.finish();
}
inline std::optional<BuildRequest> decode_build_request(std::span<const std::uint8_t> data){
    if(data.size()<30||data.size()>93)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::build_request);if(!epoch)return std::nullopt;
    BuildRequest p{*epoch,r.u64(),r.u64(),{}};
    for(std::size_t i=29;i<data.size();++i)p.placement.push_back(static_cast<char>(r.u8()));
    return r.done()&&valid(p)?std::optional<BuildRequest>(std::move(p)):std::nullopt;
}
inline Bytes encode_build_receipt(Receipt p){
    Writer w;w.header(Kind::build_receipt,p.epoch);w.u64(p.sequence);w.u8(p.accepted?1:0);return w.finish();
}
inline std::optional<Receipt> decode_build_receipt(std::span<const std::uint8_t> data){
    if(data.size()!=22)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::build_receipt);if(!epoch)return std::nullopt;
    const auto serial=r.u64();const auto accepted=r.u8();
    if(!r.done()||!serial||accepted>1)return std::nullopt;
    return Receipt{*epoch,serial,accepted!=0};
}
enum class ModuleKind:std::uint8_t {winch,gripper,servo,piston};
struct ModuleState {
    PartId part{};ModuleKind kind{};std::uint8_t flags{};BodyId cargo{};double position{},target{};
};
struct Modules {std::uint64_t epoch{},tick{};std::vector<ModuleState> entries;};
inline bool valid(const Modules& m){
    if(!m.epoch||m.entries.size()>128)return false;
    std::set<PartId> seen;
    for(const auto& e:m.entries){
        if(!e.part||e.part>100000000||!seen.insert(e.part).second||static_cast<unsigned>(e.kind)>3||e.flags>3||
           e.cargo>1000000||!std::isfinite(e.position)||!std::isfinite(e.target)||std::abs(e.position)>10000||std::abs(e.target)>10000)return false;
    }
    return true;
}
inline std::optional<Bytes> encode(const Modules& m){
    if(!valid(m))return std::nullopt;
    Writer w;w.header(Kind::modules,m.epoch);w.u64(m.tick);w.u32(static_cast<std::uint32_t>(m.entries.size()));
    for(const auto& e:m.entries){w.u32(e.part);w.u8(static_cast<std::uint8_t>(e.kind));w.u8(e.flags);w.u32(e.cargo);w.f32(e.position);w.f32(e.target);}
    return w.finish();
}
inline std::optional<Modules> decode_modules(std::span<const std::uint8_t> data){
    if(data.size()<25||data.size()>25+128*18)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::modules);if(!epoch)return std::nullopt;
    Modules out{*epoch,r.u64(),{}};const auto count=r.u32();
    if(count>128||data.size()!=25+std::size_t(count)*18)return std::nullopt;
    for(unsigned i=0;i<count;++i)out.entries.push_back({r.u32(),static_cast<ModuleKind>(r.u8()),r.u8(),r.u32(),r.f32(),r.f32()});
    return r.done()&&valid(out)?std::optional<Modules>(std::move(out)):std::nullopt;
}
struct CargoProgress {
    std::uint64_t epoch{},tick{},elapsed_ticks{},hold_ticks{};
    std::uint32_t completed{},total{};
    maps::Result result=maps::Result::running;
};
inline bool valid(const CargoProgress& p){
    return p.epoch&&p.total>0&&p.total<=64&&p.completed<=p.total&&p.elapsed_ticks<=p.tick&&
        p.hold_ticks<=p.elapsed_ticks&&static_cast<unsigned>(p.result)<=static_cast<unsigned>(maps::Result::failed)&&
        ((p.completed==p.total)==(p.result==maps::Result::success))&&
        (p.result==maps::Result::running||p.hold_ticks==0);
}
inline std::optional<Bytes> encode(const CargoProgress& p){
    if(!valid(p))return std::nullopt;
    Writer w;w.header(Kind::cargo_progress,p.epoch);w.u64(p.tick);w.u64(p.elapsed_ticks);w.u64(p.hold_ticks);
    w.u32(p.completed);w.u32(p.total);w.u8(static_cast<std::uint8_t>(p.result));return w.finish();
}
inline std::optional<CargoProgress> decode_cargo_progress(std::span<const std::uint8_t> data){
    if(data.size()!=46)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::cargo_progress);if(!epoch)return std::nullopt;
    CargoProgress p{*epoch,r.u64(),r.u64(),r.u64(),r.u32(),r.u32(),static_cast<maps::Result>(r.u8())};
    return r.done()&&valid(p)?std::optional<CargoProgress>(p):std::nullopt;
}
enum class Competition:std::uint8_t {none,duel,teams,service_duel,race,capture,slalom,highland_capture};
enum class MatchPhase:std::uint8_t {none,waiting,running,first_wins,second_wins,draw};
inline bool is_capture(Competition mode){return mode==Competition::capture||mode==Competition::highland_capture;}
inline unsigned match_capacity(Competition mode){return (mode==Competition::teams||is_capture(mode))?4u:mode==Competition::none?0u:2u;}
inline const char* competition_name(Competition mode){
    switch(mode){case Competition::duel:return "duel";case Competition::teams:return "teams 2x2";case Competition::service_duel:return "service duel";case Competition::race:return "sprint race";case Competition::capture:return "capture 2x2";case Competition::highland_capture:return "Highland capture 2x2";case Competition::slalom:return "slalom race";default:return "sandbox";}
}
struct MatchMember {
    PlayerId id{};unsigned team{},credits{},repairs{};bool alive{};
    std::uint32_t activations{},hits{},damage_events{};
    unsigned checkpoints{};std::uint32_t finish_tick{};
};
inline constexpr unsigned race_countdown_ticks=360;
inline constexpr unsigned race_checkpoints=3;
inline constexpr unsigned slalom_checkpoints=5;
struct RaceGate {double x,z,half_width;};
inline constexpr std::array<RaceGate,race_checkpoints> sprint_gates{{{0,-8,14},{0,7,14},{0,23,14}}};
inline constexpr std::array<RaceGate,slalom_checkpoints> slalom_gates{{{-10,-13,6},{10,-4,6},{-10,5,6},{10,14,6},{0,25,10}}};
inline bool is_race(Competition mode){return mode==Competition::race||mode==Competition::slalom;}
inline unsigned gate_count(Competition mode){return mode==Competition::slalom?slalom_checkpoints:race_checkpoints;}
inline RaceGate race_gate(Competition mode,unsigned index){return mode==Competition::slalom?slalom_gates.at(index):sprint_gates.at(index);}
// Score only a forward crossing of the rendered gate plane; interpolate
// the crossing point so fast vehicles cannot tunnel through a thin gate.
inline void race_observe(MatchMember& m,Vec3 previous,Vec3 center,std::uint64_t elapsed,Competition mode=Competition::race){
    if(!is_race(mode)||!m.alive||m.checkpoints>=gate_count(mode)||!finite(previous)||!finite(center)||!elapsed||elapsed>21600)return;
    const auto gate=race_gate(mode,m.checkpoints);
    if(previous.z>=gate.z||center.z<gate.z)return;
    const double fraction=(gate.z-previous.z)/(center.z-previous.z);
    const auto crossing=previous+(center-previous)*fraction;
    if(std::abs(crossing.x-gate.x)<=gate.half_width&&std::abs(crossing.y-1)<=3){
        ++m.checkpoints;if(m.checkpoints==gate_count(mode))m.finish_tick=static_cast<std::uint32_t>(elapsed);
    }
}
inline MatchPhase race_outcome(const MatchMember& a,const MatchMember& b,std::uint64_t elapsed,std::uint64_t limit=21600){
    if(a.finish_tick||b.finish_tick){
        if(a.finish_tick==b.finish_tick)return MatchPhase::draw;
        return !b.finish_tick||(a.finish_tick&&a.finish_tick<b.finish_tick)?MatchPhase::first_wins:MatchPhase::second_wins;
    }
    if(!a.alive&&!b.alive)return MatchPhase::draw;
    if(!a.alive)return MatchPhase::second_wins;
    if(!b.alive)return MatchPhase::first_wins;
    if(elapsed<limit)return MatchPhase::running;
    return a.checkpoints==b.checkpoints?MatchPhase::draw:a.checkpoints>b.checkpoints?MatchPhase::first_wins:MatchPhase::second_wins;
}
inline constexpr std::uint32_t capture_target=3600;
inline constexpr double capture_radius=6.0;
inline constexpr std::array<double,3> capture_x{0,-20,20};
inline constexpr unsigned capture_mask_limit=(1u<<(2*capture_x.size()))-1;
inline const char* capture_zone_name(unsigned zone){return zone==0?"Center":zone==1?"West":"East";}
struct CaptureState {
    std::uint32_t first{},second{};
    unsigned occupancy{}; // two bits per zone: 0 empty, 1 team 1, 2 team 2, 3 contested
    bool operator==(const CaptureState&)const=default;
    unsigned zone(unsigned index)const{return index<capture_x.size()?(occupancy>>(2*index))&3u:0u;}
    void step(unsigned mask){
        occupancy=mask&capture_mask_limit;
        if(first>=capture_target||second>=capture_target)return;
        std::uint32_t a=0,b=0;
        for(unsigned i=0;i<capture_x.size();++i){if(zone(i)==1)++a;else if(zone(i)==2)++b;}
        first=std::min(capture_target,first+a);second=std::min(capture_target,second+b);
    }
};
inline bool inside_capture(Vec3 center,unsigned zone=0){
    return zone<capture_x.size()&&finite(center)&&std::abs(center.y-1)<=3&&std::hypot(center.x-capture_x[zone],center.z)<=capture_radius;
}
inline const char* capture_occupancy_name(unsigned mask){return mask==1?"team 1":mask==2?"team 2":mask==3?"contested":"empty";}
inline MatchPhase capture_outcome(const CaptureState& score,unsigned first_alive,unsigned second_alive,std::uint64_t elapsed,std::uint64_t limit=21600){
    if(!first_alive&&!second_alive)return MatchPhase::draw;
    if(!first_alive)return MatchPhase::second_wins;
    if(!second_alive)return MatchPhase::first_wins;
    if(score.first>=capture_target&&score.second>=capture_target)return MatchPhase::draw;
    if(score.first>=capture_target)return MatchPhase::first_wins;
    if(score.second>=capture_target)return MatchPhase::second_wins;
    if(elapsed<limit)return MatchPhase::running;
    return score.first==score.second?MatchPhase::draw:score.first>score.second?MatchPhase::first_wins:MatchPhase::second_wins;
}
// Cumulative authoritative presentation counters, separate from match scores.
struct SoundEvents {
    PlayerId id{};
    std::uint32_t pulse{},impact{},coupling{},mechanism{};
    bool operator==(const SoundEvents&)const=default;
};
struct Roster {
    std::uint64_t epoch{},tick{};
    unsigned capacity{};
    bool cooperative{};
    std::vector<PlayerId> players;
    std::vector<PlayerId> detached{};
    Competition competition=Competition::none;
    MatchPhase phase=MatchPhase::none;
    std::uint64_t elapsed{};
    std::vector<MatchMember> members{};
    std::uint32_t round{};
    std::vector<PlayerId> ready{};
    CaptureState capture{};
    unsigned countdown{}; // remaining server ticks, only in race waiting phase
    std::vector<SoundEvents> sounds{}; // live publication only; never recorded in history
};
inline bool valid(const Roster& r){
    if(!r.epoch||r.capacity<1||r.capacity>8||r.players.size()>r.capacity||r.detached.size()>r.players.size()||
       static_cast<unsigned>(r.competition)>7||static_cast<unsigned>(r.phase)>5||r.elapsed>r.tick||r.elapsed>21600)return false;
    if(r.countdown&&(!is_race(r.competition)||r.phase!=MatchPhase::waiting||r.countdown>race_countdown_ticks||
        r.players.size()!=r.capacity||r.ready!=r.players||!r.detached.empty()))return false;
    if(is_capture(r.competition)){
        if(r.capture.first>capture_target||r.capture.second>capture_target||r.capture.occupancy>capture_mask_limit||
           r.capture.first>2*r.elapsed||r.capture.second>2*r.elapsed||
           std::uint64_t(r.capture.first)+r.capture.second>capture_x.size()*r.elapsed||
           (r.phase==MatchPhase::waiting&&r.capture!=CaptureState{}))return false;
    }else if(r.capture!=CaptureState{})return false;
    PlayerId previous=0;
    for(auto id:r.players){if(id<=previous||id>1000000)return false;previous=id;}
    previous=0;
    for(auto id:r.detached){if(id<=previous||!std::binary_search(r.players.begin(),r.players.end(),id))return false;previous=id;}
    previous=0;
    for(auto id:r.ready){if(id<=previous||!std::binary_search(r.players.begin(),r.players.end(),id)||std::binary_search(r.detached.begin(),r.detached.end(),id))return false;previous=id;}
    if(!r.sounds.empty()){
        if(r.sounds.size()!=r.players.size())return false;
        for(std::size_t i=0;i<r.sounds.size();++i)if(r.sounds[i].id!=r.players[i])return false;
    }
    if(r.competition==Competition::none)return r.phase==MatchPhase::none&&r.members.empty()&&!r.elapsed&&!r.round&&r.ready.empty();
    if(r.cooperative||r.capacity!=match_capacity(r.competition)||r.phase==MatchPhase::none||!r.round||(r.phase==MatchPhase::running&&!r.ready.empty()))return false;
    if(r.phase==MatchPhase::waiting)return r.members.empty()&&!r.elapsed;
    if(r.members.size()!=r.capacity)return false;
    std::set<PlayerId> ids;unsigned alive1=0,alive2=0;
    for(std::size_t slot=0;slot<r.members.size();++slot){
        const auto& m=r.members[slot];
        if(!m.id||m.id>1000000||!ids.insert(m.id).second||m.team!=slot%2+1||m.credits>100||m.repairs>100||
           (r.competition!=Competition::service_duel&&(m.credits||m.repairs))||
           (r.competition==Competition::service_duel&&m.repairs>100-m.credits))return false;
        if(is_race(r.competition)){
            if(m.checkpoints>gate_count(r.competition)||(m.checkpoints==gate_count(r.competition))!=(m.finish_tick!=0)||(m.finish_tick&&(m.finish_tick!=r.elapsed||!m.alive))||m.checkpoints>r.elapsed||m.activations||m.hits)return false;
        }else if(m.checkpoints||m.finish_tick)return false;
        if(m.alive){if(m.team==1)++alive1;else ++alive2;}
    }
    for(auto id:r.players)if(!ids.contains(id))return false;
    if(is_capture(r.competition))return r.phase==capture_outcome(r.capture,alive1,alive2,r.elapsed);
    if(is_race(r.competition))return r.phase==race_outcome(r.members[0],r.members[1],r.elapsed);
    if(r.phase==MatchPhase::running)return alive1&&alive2&&r.elapsed<21600;
    if(r.phase==MatchPhase::first_wins)return alive1>alive2;
    if(r.phase==MatchPhase::second_wins)return alive2>alive1;
    return alive1==alive2;
}
inline std::optional<Bytes> encode(const Roster& r){
    if(!valid(r))return std::nullopt;
    Writer w;w.header(Kind::roster,r.epoch);w.u64(r.tick);w.u8(static_cast<std::uint8_t>(r.capacity));
    w.u8(r.cooperative?1:0);w.u8(static_cast<std::uint8_t>(r.players.size()));
    w.u8(static_cast<std::uint8_t>(r.detached.size()));w.u8(static_cast<std::uint8_t>(r.competition));
    w.u8(static_cast<std::uint8_t>(r.phase));w.u64(r.elapsed);w.u8(static_cast<std::uint8_t>(r.members.size()));w.u32(r.round);w.u8(static_cast<std::uint8_t>(r.ready.size()));
    for(auto id:r.players)w.u32(id);
    for(auto id:r.detached)w.u32(id);
    for(auto id:r.ready)w.u32(id);
    for(const auto& m:r.members){w.u32(m.id);w.u8(static_cast<std::uint8_t>(m.team));w.u8(static_cast<std::uint8_t>(m.credits));w.u8(static_cast<std::uint8_t>(m.repairs));w.u8(m.alive?1:0);w.u32(m.activations);w.u32(m.hits);w.u32(m.damage_events);if(is_race(r.competition)){w.u8(static_cast<std::uint8_t>(m.checkpoints));w.u32(m.finish_tick);}}
    if(is_race(r.competition))w.u32(r.countdown);
    if(is_capture(r.competition)){w.u32(r.capture.first);w.u32(r.capture.second);w.u8(static_cast<std::uint8_t>(r.capture.occupancy));}
    if(!r.sounds.empty()){
        w.u8(static_cast<std::uint8_t>(r.sounds.size()));
        for(const auto& s:r.sounds){w.u32(s.id);w.u32(s.pulse);w.u32(s.impact);w.u32(s.coupling);w.u32(s.mechanism);}
    }
    return w.finish();
}
inline std::optional<Roster> decode_roster(std::span<const std::uint8_t> data){
    if(data.size()<41||data.size()>378)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::roster);if(!epoch)return std::nullopt;
    Roster out;out.epoch=*epoch;out.tick=r.u64();out.capacity=r.u8();const auto mode=r.u8(),count=r.u8(),detached=r.u8();
    out.competition=static_cast<Competition>(r.u8());out.phase=static_cast<MatchPhase>(r.u8());out.elapsed=r.u64();const auto members=r.u8();out.round=r.u32();const auto ready=r.u8();
    const auto base=41+std::size_t(count+detached+ready)*4+std::size_t(members)*(is_race(out.competition)?25u:20u)+(is_capture(out.competition)?9u:0u)+(is_race(out.competition)?4u:0u);
    if(mode>1||count>8||detached>count||ready>count||members>4||(data.size()!=base&&(!count||data.size()!=base+1+std::size_t(count)*20)))return std::nullopt;
    out.cooperative=mode!=0;
    for(unsigned i=0;i<count;++i)out.players.push_back(r.u32());
    for(unsigned i=0;i<detached;++i)out.detached.push_back(r.u32());
    for(unsigned i=0;i<ready;++i)out.ready.push_back(r.u32());
    for(unsigned i=0;i<members;++i){
        MatchMember m{r.u32(),r.u8(),r.u8(),r.u8(),false};const auto alive=r.u8();if(alive>1)return std::nullopt;
        m.alive=alive!=0;m.activations=r.u32();m.hits=r.u32();m.damage_events=r.u32();if(is_race(out.competition)){m.checkpoints=r.u8();m.finish_tick=r.u32();}out.members.push_back(m);
    }
    if(is_race(out.competition))out.countdown=r.u32();
    if(is_capture(out.competition)){out.capture.first=r.u32();out.capture.second=r.u32();out.capture.occupancy=r.u8();}
    if(data.size()!=base){
        if(r.u8()!=count)return std::nullopt;
        for(unsigned i=0;i<count;++i)out.sounds.push_back({r.u32(),r.u32(),r.u32(),r.u32(),r.u32()});
    }
    return r.done()&&valid(out)?std::optional<Roster>(std::move(out)):std::nullopt;
}
inline bool advances(const Roster& before,const Roster& after){
    if(before.capacity!=after.capacity||before.cooperative!=after.cooperative||before.competition!=after.competition)return false;
    if(after.round!=before.round)return before.round<UINT32_MAX&&after.round==before.round+1&&before.phase>=MatchPhase::first_wins&&after.phase==MatchPhase::waiting;
    if(after.elapsed<before.elapsed||after.phase<before.phase)return false;
    for(const auto& s:after.sounds){
        const auto old=std::find_if(before.sounds.begin(),before.sounds.end(),[&](const auto& a){return a.id==s.id;});
        if(old!=before.sounds.end()&&(s.pulse<old->pulse||s.impact<old->impact||s.coupling<old->coupling||s.mechanism<old->mechanism))return false;
    }
    if(is_capture(before.competition)){
        if(after.capture.first<before.capture.first||after.capture.second<before.capture.second||
           after.capture.first-before.capture.first>2*(after.elapsed-before.elapsed)||
           after.capture.second-before.capture.second>2*(after.elapsed-before.elapsed)||
           std::uint64_t(after.capture.first-before.capture.first)+(after.capture.second-before.capture.second)>capture_x.size()*(after.elapsed-before.elapsed))return false;
        if(before.phase>=MatchPhase::first_wins&&after.capture!=before.capture)return false;
    }
    if(before.phase>=MatchPhase::first_wins&&
       (after.phase!=before.phase||after.elapsed!=before.elapsed))return false;
    if(!before.members.empty()){
        if(before.members.size()!=after.members.size())return false;
        for(std::size_t i=0;i<before.members.size();++i){
            const auto& a=before.members[i];const auto& b=after.members[i];
            if(a.id!=b.id||a.team!=b.team||b.credits>a.credits||b.repairs<a.repairs||b.activations<a.activations||b.hits<a.hits||b.damage_events<a.damage_events||(!a.alive&&b.alive)||b.checkpoints<a.checkpoints||(a.finish_tick&&a.finish_tick!=b.finish_tick))return false;
            if(is_race(before.competition)&&b.checkpoints-a.checkpoints>after.elapsed-before.elapsed)return false;
            if(before.phase>=MatchPhase::first_wins&&(a.credits!=b.credits||a.repairs!=b.repairs||a.alive!=b.alive||a.activations!=b.activations||a.hits!=b.hits||a.damage_events!=b.damage_events||a.checkpoints!=b.checkpoints||a.finish_tick!=b.finish_tick))return false;
        }
    }
    return true;
}
struct LobbyVote {std::uint64_t epoch{},serial{};std::uint32_t round{};bool rematch{},ready{};};
inline std::optional<Bytes> encode_vote(const LobbyVote& v){
    if(!v.epoch||!v.serial||!v.round)return std::nullopt;
    Writer w;w.header(Kind::lobby_vote,v.epoch);w.u64(v.serial);w.u32(v.round);w.u8(v.rematch?1:0);w.u8(v.ready?1:0);return w.finish();
}
inline std::optional<LobbyVote> decode_vote(std::span<const std::uint8_t> data){
    if(data.size()!=27)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::lobby_vote);if(!epoch)return std::nullopt;
    LobbyVote v{*epoch,r.u64(),r.u32(),false,false};const auto rematch=r.u8(),ready=r.u8();
    if(!r.done()||!v.serial||!v.round||rematch>1||ready>1)return std::nullopt;
    v.rematch=rematch!=0;v.ready=ready!=0;return v;
}
inline Vec3 service_station(unsigned team){return {0,1,team==1?-12.0:12.0};}
struct ServiceAccount {
    unsigned credits{},repairs{};
    bool repair(Arena& arena,PlayerId peer,unsigned team){
        if(!credits||team<1||team>2)return false;
        const double restored=arena.service(peer,service_station(team),std::min(25.0,double(credits)));
        if(restored<=0)return false;
        credits-=std::min(credits,static_cast<unsigned>(std::ceil(restored)));++repairs;return true;
    }
};
struct Echo {std::uint64_t epoch{},serial{};};
inline std::optional<Bytes> encode_echo(Kind kind,Echo e){
    if((kind!=Kind::ping&&kind!=Kind::pong)||!e.epoch||!e.serial)return std::nullopt;
    Writer w;w.header(kind,e.epoch);w.u64(e.serial);return w.finish();
}
inline std::optional<Echo> decode_echo(Kind kind,std::span<const std::uint8_t> data){
    if((kind!=Kind::ping&&kind!=Kind::pong)||data.size()!=21)return std::nullopt;
    Reader r(data);auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    Echo out{*epoch,r.u64()};return r.done()&&out.serial?std::optional<Echo>(out):std::nullopt;
}
class Host {
    Arena arena_;
    std::uint64_t epoch_,tick_{};
    struct Peer {
        std::uint64_t sequence{},last_tick{},source_tick{},drive_tick{},equipment_window{},equipment_tick{};
        DriverInput input;bool has_drive=false;
        unsigned equipment_count{},equipment_this_tick{},team{};
        ServiceAccount service{};
        std::uint32_t activations{},hits{},damage_events{};
        SoundEvents sound{};
        struct Equipment {BodyId cargo{};double position{};bool movable{},moving{};};
        std::map<PartId,Equipment> sound_equipment;
    };
    std::map<PlayerId,Peer> peers_;
    static void add_sound(std::uint32_t& dst,std::size_t amount){dst+=static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX-dst,amount));}
    static void sample_equipment(Peer& peer,const Vehicle& v){
        std::map<PartId,Peer::Equipment> current;
        for(auto id:v.winch_ids())if(auto w=v.winch_state(id))current.emplace(id,Peer::Equipment{w->cargo,w->length,w->attached,false});
        for(auto id:v.gripper_ids())if(auto g=v.grip_state(id))current.emplace(id,Peer::Equipment{g->cargo,0,false,false});
        for(const auto& a:v.mechanism_states())current.emplace(a.part,Peer::Equipment{0,a.position,true,false});
        if(current.size()>128){peer.sound_equipment.clear();return;}
        for(auto& [id,e]:current){
            auto old=peer.sound_equipment.find(id);if(old==peer.sound_equipment.end())continue;
            if(e.cargo!=old->second.cargo)add_sound(peer.sound.coupling,1);
            e.moving=e.movable&&old->second.movable&&std::abs(e.position-old->second.position)>(old->second.moving?0.001:0.004);
            if(e.moving&&!old->second.moving)add_sound(peer.sound.mechanism,1);
        }
        peer.sound_equipment=std::move(current);
    }
    Competition competition_=Competition::none;
    bool active_=true;
    std::uint64_t round_tick_{};
public:
    explicit Host(Arena arena,std::uint64_t epoch):arena_(std::move(arena)),epoch_(epoch){}
    const Arena& arena()const{return arena_;}
    std::string sandbox_command(PlayerId player,std::string_view action,std::string_view payload,PlayerId operator_id=0,bool dedicated=false){
        if(action=="lan_sandbox_spawn"){
            const auto scene=render::capture(arena_);
            const auto kind=payload.substr(0,payload.find(':'));
            const bool bridge=kind=="bridge_short"||kind=="bridge_long";
            if(scene.instances.size()>=2036||(bridge&&scene.ropes.size()>242))return "Sandbox object limit reached";
        }
        return arena_.sandbox_command(player,action,payload,operator_id,dedicated);
    }
    std::string sandbox_cleanup(std::string_view action){return arena_.sandbox_cleanup(action);}
#ifdef CV_NETWORK_TEST_HOOKS
    bool test_place(PlayerId id,Vec3 center,Vec3 velocity={}){return arena_.test_place(id,center,velocity);}
#endif
    std::uint64_t tick()const{return tick_;}
    bool join(PlayerId peer,const frame::Design& d,Vec3 spawn,bool reverse_heading=false){
        if(!epoch_||peers_.contains(peer)||!arena_.spawn(peer,d,spawn,reverse_heading))return false;
        Peer state{};if(competition_==Competition::service_duel)state.service.credits=100;
        sample_equipment(state,*arena_.vehicle(peer));peers_.emplace(peer,std::move(state));return true;
    }
    void set_competition(Competition mode){competition_=mode;active_=mode==Competition::none;}
    void active(bool enabled){active_=enabled;if(enabled)round_tick_=tick_+1;}
    bool reset_world(Arena fresh){
        if(fresh.vehicles().size()!=peers_.size())return false;
        for(const auto& [id,p]:peers_)if(!fresh.vehicle(id)||!fresh.set_team(id,p.team))return false;
        arena_=std::move(fresh);active_=false;round_tick_=tick_+1;
        for(auto& [id,p]:peers_){(void)id;const auto sequence=p.sequence;const auto team=p.team;p=Peer{};p.sequence=sequence;p.team=team;
            if(competition_==Competition::service_duel)p.service.credits=100;
            sample_equipment(p,*arena_.vehicle(id));
        }
        return true;
    }
    static constexpr std::uint64_t drive_view_limit=36;
    bool stop_peer(PlayerId peer,bool reset_sequence=false){
        auto it=peers_.find(peer);if(it==peers_.end())return false;
        it->second.has_drive=false;it->second.input={0,0,true};if(reset_sequence){it->second.sequence=0;it->second.source_tick=0;it->second.drive_tick=0;}return true;
    }
    bool team(PlayerId peer,unsigned team){if(!arena_.set_team(peer,team))return false;peers_.at(peer).team=team;return true;}
    std::vector<SoundEvents> sounds()const{
        std::vector<SoundEvents> out;out.reserve(peers_.size());
        for(const auto& [id,p]:peers_){auto s=p.sound;s.id=id;out.push_back(s);}return out;
    }
    std::optional<MatchMember> member(PlayerId peer)const{
        auto it=peers_.find(peer);const auto* v=arena_.vehicle(peer);if(it==peers_.end()||!v)return std::nullopt;
        const auto& p=it->second;return MatchMember{peer,p.team,p.service.credits,p.service.repairs,v->cab_operational(),p.activations,p.hits,p.damage_events};
    }
    bool leave(PlayerId peer){if(!peers_.contains(peer)||!arena_.remove(peer))return false;peers_.erase(peer);return true;}
    bool receive(PlayerId peer,std::span<const std::uint8_t> data){
        auto it=peers_.find(peer);if(it==peers_.end())return false;
        auto i=decode_input(data);if(!i||i->epoch!=epoch_||i->sequence<=it->second.sequence||i->tick>tick_||tick_-i->tick>120)return false;
        // Sequence belongs to the currently bound connection; resume resets it on the server.
        auto& p=it->second;
        if(i->tick<p.source_tick)return false;
        p.sequence=i->sequence;p.source_tick=i->tick;p.drive_tick=i->tick;p.last_tick=tick_;p.input=i->drive;
        p.has_drive=active_&&i->tick>=round_tick_&&tick_-i->tick<=drive_view_limit;
        return true;
    }
    // An engaged optional restricts new manual attachments to the current
    // contract body. Zero means attachment forbidden; nullopt is free play.
    std::optional<Receipt> receive_equipment(PlayerId peer,std::span<const std::uint8_t> data,
        std::optional<BodyId> pickup_target={},std::uint64_t pickup_since=0){
        auto it=peers_.find(peer);auto c=decode_equipment(data);
        if(it==peers_.end()||!c||c->epoch!=epoch_||c->sequence<=it->second.sequence||c->tick>tick_||tick_-c->tick>120)return std::nullopt;
        // A command that is well-formed but impossible consumes its
        // sequence and receives a negative receipt without disconnect.
        auto& p=it->second;
        if(c->tick<p.source_tick)return std::nullopt;
        p.sequence=c->sequence;p.source_tick=c->tick;
        if(tick_-p.equipment_window>=120){p.equipment_window=tick_;p.equipment_count=0;}
        if(p.equipment_tick!=tick_){p.equipment_tick=tick_;p.equipment_this_tick=0;}
        if(p.equipment_count>=30||p.equipment_this_tick>=4)return Receipt{epoch_,c->sequence,false};
        ++p.equipment_count;++p.equipment_this_tick;
        bool ok=false;
        if(!active_||c->tick<round_tick_||tick_-c->tick>drive_view_limit)return Receipt{epoch_,c->sequence,false};
        using A=EquipmentAction;
        const bool pickup=c->action==A::attach||c->action==A::grip_close;
        if(pickup&&pickup_target&&(!*pickup_target||c->tick<pickup_since))return Receipt{epoch_,c->sequence,false};
        switch(c->action){
            case A::attach:ok=arena_.winch_attach(peer,c->part,pickup_target.value_or(0));break;
            case A::release:ok=arena_.winch_release(peer,c->part);break;
            case A::reel_in:case A::reel_out:case A::reel_stop:{
                auto state=arena_.vehicle(peer)->winch_state(c->part);
                if(state&&state->attached){
                    const double target=c->action==A::reel_stop?state->length:state->target+(c->action==A::reel_in?-1:1);
                    ok=arena_.winch_target(peer,c->part,std::clamp(target,0.6,8.0));
                }break;
            }
            case A::grip_close:ok=arena_.grip_close(peer,c->part,pickup_target.value_or(0));break;
            case A::grip_open:ok=arena_.grip_open(peer,c->part);break;
            case A::mechanism_min:case A::mechanism_mid:case A::mechanism_max:
                ok=arena_.mechanism_fraction(peer,c->part,c->action==A::mechanism_min?0:c->action==A::mechanism_mid?0.5:1);break;
            case A::mechanism_hold:ok=arena_.mechanism_hold(peer,c->part);break;
            case A::shift_up:case A::shift_down:ok=arena_.shift(peer,c->action==A::shift_up?1:-1);break;
            case A::pulse_fire:ok=competition_!=Competition::none&&!is_race(competition_)&&arena_.fire_group(peer,c->part);break;
            case A::pulse_reload:ok=competition_!=Competition::none&&!is_race(competition_)&&arena_.reload_group(peer,c->part);break;
            case A::service:ok=competition_==Competition::service_duel&&p.service.repair(arena_,peer,p.team);break;
        }
        return Receipt{epoch_,c->sequence,ok};
    }
    std::optional<Bytes> modules(PlayerId peer)const{
        const auto* v=arena_.vehicle(peer);if(!v||!peers_.contains(peer))return std::nullopt;
        Modules m{epoch_,tick_,{}};
        for(auto id:v->winch_ids())if(auto w=v->winch_state(id))
            m.entries.push_back({id,ModuleKind::winch,static_cast<std::uint8_t>(w->attached),w->cargo,w->length,w->target});
        for(auto id:v->gripper_ids())if(auto g=v->grip_state(id))
            m.entries.push_back({id,ModuleKind::gripper,static_cast<std::uint8_t>((g->attached?1:0)|(g->queued?2:0)),g->cargo,0,0});
        for(const auto& a:v->mechanism_states())
            m.entries.push_back({a.part,a.kind==JointKind::hinge?ModuleKind::servo:ModuleKind::piston,static_cast<std::uint8_t>(a.automatic?2:0),0,a.position,a.target});
        return encode(m);
    }
    std::optional<DriverInput> effective_drive(PlayerId peer)const{
        auto it=peers_.find(peer);if(it==peers_.end())return std::nullopt;
        const auto& p=it->second;
        return active_&&p.has_drive&&tick_-p.last_tick<=30&&tick_-p.drive_tick<=drive_view_limit?p.input:DriverInput{0,0,true};
    }
    std::optional<ArenaReport> step(){
        std::map<PlayerId,DriverInput> inputs;
        for(const auto& [id,p]:peers_)inputs[id]=active_&&p.has_drive&&tick_-p.last_tick<=30&&tick_-p.drive_tick<=drive_view_limit?p.input:DriverInput{0,0,true};
        auto r=arena_.step(inputs);if(!r)return std::nullopt;
        r->tick=++tick_;
        for(const auto& [id,report]:r->vehicles){
            auto& p=peers_.at(id);
            if(active_){add_sound(p.sound.pulse,report.pulse_activations);add_sound(p.sound.impact,report.damage_events);}
            if(tick_%6==0&&active_)if(const auto* v=arena_.vehicle(id))sample_equipment(p,*v);
        }
        if(active_&&competition_!=Competition::none){
            const auto add=[](std::uint32_t& dst,std::size_t amount){dst+=static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX-dst,amount));};
            for(const auto& [id,report]:r->vehicles){auto& p=peers_.at(id);add(p.activations,report.pulse_activations);add(p.hits,report.pulse_hits);add(p.damage_events,report.damage_events);}
        }
        return r;
    }
    std::optional<Bytes> snapshot(bool detailed=false)const{
        Snapshot s{epoch_,tick_,render::capture(arena_)};
        return detailed?encode_visual_snapshot(std::move(s)):encode(s);
    }
};
// No client-supplied pose, damage or outcome fields exist. The client
// receives visual replicas; authoritative simulation stays on the host.
// Convert orthonormal column axes to a rotation. Use the dominant
// diagonal branch near 180 degrees to avoid division by a tiny trace.
inline Quat axes_rotation(const std::array<Vec3,3>& a){
    const double m00=a[0].x,m01=a[1].x,m02=a[2].x;
    const double m10=a[0].y,m11=a[1].y,m12=a[2].y;
    const double m20=a[0].z,m21=a[1].z,m22=a[2].z;
    const double trace=m00+m11+m22;Quat q;
    if(trace>0){
        const double k=2*std::sqrt(1+trace);
        q={k/4,(m21-m12)/k,(m02-m20)/k,(m10-m01)/k};
    }else if(m00>=m11&&m00>=m22){
        const double k=2*std::sqrt(1+m00-m11-m22);
        q={(m21-m12)/k,k/4,(m01+m10)/k,(m02+m20)/k};
    }else if(m11>=m22){
        const double k=2*std::sqrt(1+m11-m00-m22);
        q={(m02-m20)/k,(m01+m10)/k,k/4,(m12+m21)/k};
    }else{
        const double k=2*std::sqrt(1+m22-m00-m11);
        q={(m10-m01)/k,(m02+m20)/k,(m12+m21)/k,k/4};
    }
    return normalized(q).value_or(Quat{});
}
class Replica {
    std::uint64_t epoch_{};
    std::optional<Snapshot> previous_,current_;
public:
    explicit Replica(std::uint64_t epoch):epoch_(epoch){}
    bool receive(std::span<const std::uint8_t> data,bool reset_history=false,std::optional<std::uint64_t> expected_tick={}){
        auto s=decode_visual_snapshot(data);if(!s||s->epoch!=epoch_||(expected_tick&&s->tick!=*expected_tick)||(current_&&s->tick<=current_->tick))return false;
        if(reset_history)previous_.reset();else previous_=std::move(current_);current_=std::move(*s);return true;
    }
    const std::optional<Snapshot>& current()const{return current_;}
    const std::optional<Snapshot>& previous()const{return previous_;}
    std::uint64_t interval_ticks()const{return previous_&&current_?current_->tick-previous_->tick:0;}
    // Bounded visual lead from authoritative motion, never a new physics
    // state. Restrict to a stable cab; no prediction across topology gaps.
    Vec3 motion_lead(PlayerId player,PartId cab,double seconds)const{
        if(!previous_||!current_||!player||!cab||interval_ticks()==0||interval_ticks()>12||
           !std::isfinite(seconds)||seconds<=0)return {};
        const render::Instance* before=nullptr;const render::Instance* after=nullptr;
        for(const auto& i:current_->scene.instances)if(i.key.player==player&&i.key.kind==render::Kind::part&&i.key.id==cab){
            after=&i;break;
        }
        if(!after)return {};
        for(const auto& i:previous_->scene.instances)if(i.key==after->key&&i.owner==after->owner){before=&i;break;}
        if(!before||before->shape.kind!=after->shape.kind||norm(before->shape.half-after->shape.half)>0.001)return {};
        const auto displacement=after->shape.center-before->shape.center;
        if(norm(displacement)>5)return {};
        const auto velocity=displacement*(120.0/double(interval_ticks()));
        if(norm(velocity)>100)return {};
        auto lead=velocity*std::min(seconds,0.05);
        const auto distance=norm(lead);if(distance>0.75)lead=lead*(0.75/distance);
        return lead;
    }
    void scene_into(render::Scene& out,double alpha=1,unsigned blend_gap=12)const{
        if(!current_){render::clear_scene(out);return;}
        out=current_->scene;
        if(!previous_||interval_ticks()>std::min(24u,blend_gap))return;
        const double t=render::alpha_value(alpha);
        if(t>=1)return;
        // Decoders sort snapshots by stable Key. Walk both sorted
        // sequences once, without allocating a per-frame lookup tree.
        // Topology and damage still use the newest snapshot.
        const auto& old=previous_->scene.instances;
        auto p=old.begin();
        for(auto& i:out.instances){
            while(p!=old.end()&&p->key<i.key)++p;
            if(p==old.end()||p->key!=i.key||p->owner!=i.owner)continue;
            const auto& prior=p->shape;
            if(prior.kind!=i.shape.kind||norm(prior.half-i.shape.half)>0.001||norm(prior.center-i.shape.center)>5)continue;
            i.shape.center=prior.center+(i.shape.center-prior.center)*t;
            i.shape.axes=render::axes(render::interpolate(axes_rotation(prior.axes),axes_rotation(i.shape.axes),t));
            if(!i.visual_id.empty()&&i.visual_id==p->visual_id){
                i.visual_axes=render::axes(render::interpolate(axes_rotation(p->visual_axes),axes_rotation(i.visual_axes),t));
                if(i.motion_level>=0&&p->motion_level>=0){
                    const auto pi=std::acos(-1.0);
                    const auto before=render::model_angle(p->motion_level);
                    const auto after=render::model_angle(i.motion_level);
                    i.motion_level=render::angle_level(std::remainder(before+std::remainder(after-before,2*pi)*t,2*pi));
                }
            }
        }
        render::blend_wheel_mounts(out,previous_->scene,1-t);
    }
    render::Scene scene(double alpha=1,unsigned blend_gap=12)const{
        render::Scene out;scene_into(out,alpha,blend_gap);return out;
    }
};
}
