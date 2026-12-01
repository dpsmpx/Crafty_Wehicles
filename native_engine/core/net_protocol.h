#pragma once
#include "arena_scene.h"
#include <bit>
#include <span>
namespace cv::net {
using namespace cv::physics;
// Versioned little-endian wire format; the transport authenticates the
// peer and supplies its bound player ID, not the incoming packet.
inline constexpr std::uint32_t magic=0x31564e43u;
inline constexpr std::size_t max_snapshot=256*1024;
enum class Kind:std::uint8_t {input=1,snapshot=2,hello=3,welcome=4};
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
class Host {
    Arena arena_;
    std::uint64_t epoch_,tick_{};
    struct Peer {std::uint64_t sequence{},last_tick{};DriverInput input;};
    std::map<PlayerId,Peer> peers_;
public:
    explicit Host(Arena arena,std::uint64_t epoch):arena_(std::move(arena)),epoch_(epoch){}
    const Arena& arena()const{return arena_;}
    std::uint64_t tick()const{return tick_;}
    bool join(PlayerId peer,const frame::Design& d,Vec3 spawn){
        if(!epoch_||peers_.contains(peer)||!arena_.spawn(peer,d,spawn))return false;
        peers_.emplace(peer,Peer{});return true;
    }
    bool leave(PlayerId peer){if(!peers_.contains(peer)||!arena_.remove(peer))return false;peers_.erase(peer);return true;}
    bool receive(PlayerId peer,std::span<const std::uint8_t> data){
        auto it=peers_.find(peer);if(it==peers_.end())return false;
        auto i=decode_input(data);if(!i||i->epoch!=epoch_||i->sequence<=it->second.sequence||i->tick>tick_||tick_-i->tick>120)return false;
        // A new connection must receive a fresh externally bound peer ID.
        it->second={i->sequence,tick_,i->drive};return true;
    }
    std::optional<ArenaReport> step(){
        std::map<PlayerId,DriverInput> inputs;
        for(const auto& [id,p]:peers_)inputs[id]=p.sequence&&tick_-p.last_tick<=30?p.input:DriverInput{0,0,true};
        auto r=arena_.step(inputs);if(r)tick_=r->tick;return r;
    }
    std::optional<Bytes> snapshot()const{return encode(Snapshot{epoch_,tick_,render::capture(arena_)});}
};
// No client-supplied pose, damage or outcome fields exist. The client
// receives visual replicas; authoritative simulation stays on the host.
class Replica {
    std::uint64_t epoch_{};
    std::optional<Snapshot> previous_,current_;
public:
    explicit Replica(std::uint64_t epoch):epoch_(epoch){}
    bool receive(std::span<const std::uint8_t> data){
        auto s=decode_snapshot(data);if(!s||s->epoch!=epoch_||(current_&&s->tick<=current_->tick))return false;
        previous_=std::move(current_);current_=std::move(*s);return true;
    }
    const std::optional<Snapshot>& current()const{return current_;}
    render::Scene scene(double alpha=1)const{
        if(!current_)return {};
        auto out=current_->scene;if(!previous_)return out;
        const double t=render::alpha_value(alpha);
        // Interpolate position only; topology, rotation and damage always
        // use the newest complete snapshot. Never blend across owner changes.
        std::map<render::Key,const render::Instance*> old;
        for(const auto& i:previous_->scene.instances)old.emplace(i.key,&i);
        for(auto& i:out.instances){
            auto p=old.find(i.key);
            if(p!=old.end()&&p->second->owner==i.owner)i.shape.center=p->second->shape.center+(i.shape.center-p->second->shape.center)*t;
        }
        return out;
    }
};
}
