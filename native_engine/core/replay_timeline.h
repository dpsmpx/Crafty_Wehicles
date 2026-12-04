#pragma once
#include "net_protocol.h"
#include "render_camera.h"
#include "audio_frame.h"
#include <limits>

namespace cv::replay {
// Independent local envelope. The embedded scene uses the existing validated
// value codec, with a fixed local epoch; no network identities or credentials.
inline constexpr std::uint32_t frame_magic=0x31465243u; // CRF1
inline constexpr std::uint32_t frame_visual_magic=0x32465243u; // CRF2
inline constexpr std::uint32_t archive_magic=0x31505243u; // CRP1
inline constexpr std::uint64_t interval_us=50000, duration_limit_us=1800ull*1000000;
inline constexpr std::size_t archive_limit=32u*1024u*1024u, frame_limit=net::max_snapshot+64u+2048u*74u+256u*24u+8u;
inline constexpr std::size_t count_limit=36001;
using net::Bytes;
inline std::uint32_t crc32(std::span<const std::uint8_t> bytes){
    std::uint32_t crc=0xffffffffu;
    for(auto byte:bytes){
        crc^=byte;
        for(unsigned n=0;n<8;++n)crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));
    }
    return ~crc;
}
inline bool valid_camera(const render::OrbitCamera& c){
    return net::bounded(c.target,10000)&&std::isfinite(c.yaw)&&std::abs(c.yaw)<=3.142&&
        std::isfinite(c.pitch)&&std::abs(c.pitch)<=1.451&&std::isfinite(c.distance)&&c.distance>=2&&c.distance<=80&&
        std::isfinite(c.fov)&&c.fov>0.01&&c.fov<3.13;
}
struct Sample {
    std::uint64_t time_us{},tick{},audio{};
    render::OrbitCamera camera;
    render::Scene scene;
};
// CRF2 appends bounded render-only metadata after the unchanged network
// snapshot. Record stable catalog strings, never arbitrary remote meshes.
// Canonical key ordering is shared by encoder and the snapshot decoder.
inline bool has_visual(const render::Instance& i){
    return !i.visual_id.empty()||i.grip_closed||i.visual_health!=1.0;
}
inline bool valid_visual(const render::Instance& i){
    if(!std::isfinite(i.visual_health)||i.visual_health<0||i.visual_health>1||i.visual_id.size()>32)return false;
    if(i.visual_id.empty())return !i.grip_closed&&(!has_visual(i)||i.key.kind==render::Kind::beam);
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
inline std::optional<Bytes> encode_visual(const render::Scene& scene){
    if(scene.instances.size()>2048||scene.actuator_rods.size()>256)return std::nullopt;
    net::Writer w;w.u32(static_cast<std::uint32_t>(scene.instances.size()));
    for(const auto& i:scene.instances){
        if(!valid_visual(i))return std::nullopt;
        w.u8(static_cast<std::uint8_t>(i.visual_id.size()));
        for(char ch:i.visual_id)w.u8(static_cast<std::uint8_t>(ch));
        if(!i.visual_id.empty())for(auto axis:i.visual_axes)w.vec(axis);
        w.f32(i.visual_health);w.u8(i.grip_closed?1:0);
    }
    w.u32(static_cast<std::uint32_t>(scene.actuator_rods.size()));
    for(const auto& rod:scene.actuator_rods){
        if(!net::bounded(rod.a,10000)||!net::bounded(rod.b,10000))return std::nullopt;
        w.vec(rod.a);w.vec(rod.b);
    }
    return w.finish();
}
inline bool decode_visual(std::span<const std::uint8_t> bytes,render::Scene& scene){
    net::Reader r(bytes);
    if(r.u32()!=scene.instances.size()||!r.good())return false;
    for(auto& i:scene.instances){
        const auto size=r.u8();if(size>32||!r.good())return false;
        if(size){
            std::string id;id.reserve(size);
            for(unsigned k=0;k<size;++k)id.push_back(static_cast<char>(r.u8()));
            const auto* spec=domain::find_spec(id);if(!spec||!r.good())return false;
            i.visual_id=spec->id; // canonical static catalog lifetime
            for(auto& axis:i.visual_axes)axis=r.vec();
        }
        i.visual_health=r.f32();const auto grip=r.u8();i.grip_closed=grip==1;
        if(!r.good()||grip>1||!valid_visual(i))return false;
    }
    const auto rods=r.u32();if(rods>256||!r.good())return false;
    scene.actuator_rods.reserve(rods);
    for(unsigned k=0;k<rods;++k){
        render::Segment rod{r.vec(),r.vec()};
        if(!r.good()||!net::bounded(rod.a,10000)||!net::bounded(rod.b,10000))return false;
        scene.actuator_rods.push_back(rod);
    }
    return r.done();
}
inline std::optional<Bytes> encode_sample(const Sample& sample){
    if(sample.time_us>duration_limit_us||!valid_camera(sample.camera)||(sample.audio>>62)!=0)return std::nullopt;
    net::Snapshot snapshot{1,sample.tick,sample.scene};
    const bool visual=!snapshot.scene.actuator_rods.empty()||
        std::any_of(snapshot.scene.instances.begin(),snapshot.scene.instances.end(),has_visual);
    if(visual)render::sort_scene(snapshot.scene);
    auto scene=net::encode(snapshot);if(!scene)return std::nullopt;
    auto extension=visual?encode_visual(snapshot.scene):std::optional<Bytes>(Bytes{});
    if(!extension)return std::nullopt;
    net::Writer w;w.u32(visual?frame_visual_magic:frame_magic);w.u64(sample.time_us);w.u64(sample.audio);
    w.vec(sample.camera.target);w.f32(sample.camera.yaw);w.f32(sample.camera.pitch);w.f32(sample.camera.distance);w.f32(sample.camera.fov);
    w.u32(static_cast<std::uint32_t>(scene->size()));
    auto out=w.finish();out.insert(out.end(),scene->begin(),scene->end());
    out.insert(out.end(),extension->begin(),extension->end());
    if(out.size()+4>frame_limit)return std::nullopt;
    net::Writer checksum;checksum.u32(crc32(out));auto tail=checksum.finish();out.insert(out.end(),tail.begin(),tail.end());
    return out;
}
inline std::optional<Sample> decode_sample(std::span<const std::uint8_t> bytes){
    constexpr std::size_t header=52,tail=4;
    if(bytes.size()<header+33+tail||bytes.size()>frame_limit)return std::nullopt;
    net::Reader r(bytes.first(header));
    const auto magic=r.u32();
    if(magic!=frame_magic&&magic!=frame_visual_magic)return std::nullopt;
    Sample sample;sample.time_us=r.u64();sample.audio=r.u64();sample.camera.target=r.vec();
    sample.camera.yaw=r.f32();sample.camera.pitch=r.f32();sample.camera.distance=r.f32();sample.camera.fov=r.f32();
    const auto size=r.u32();
    if(!r.done()||sample.time_us>duration_limit_us||(sample.audio>>62)!=0||!valid_camera(sample.camera)||
        size>net::max_snapshot||bytes.size()<header+std::size_t(size)+tail||
        (magic==frame_magic&&bytes.size()!=header+std::size_t(size)+tail))return std::nullopt;
    net::Reader checksum(bytes.last(tail));if(checksum.u32()!=crc32(bytes.first(bytes.size()-tail)))return std::nullopt;
    auto scene=net::decode_snapshot(bytes.subspan(header,size));
    if(!scene||scene->epoch!=1)return std::nullopt;
    if(magic==frame_visual_magic&&!decode_visual(bytes.subspan(header+size,bytes.size()-header-size-tail),scene->scene))return std::nullopt;
    sample.tick=scene->tick;sample.scene=std::move(scene->scene);return sample;
}
// Bounded capture window. Sample actual presented scenes, not repeated input.
// If the producer misses an interval, retain the real timestamp; never invent
// intermediate snapshots. Multiple audio cues coalesce until next capture.
class Timeline {
public:
    enum class State {idle,recording,complete,limit,invalid};
    enum class Append {ignored,stored,stopped};
private:
    struct Entry {std::uint64_t time,tick;Bytes bytes;};
    std::vector<Entry> entries_;
    std::size_t bytes_=12,limit_=archive_limit;
    std::uint64_t origin_=0,last_seen_=0,audio_=0,missed_=0;
    State state_=State::idle;
public:
    explicit Timeline(std::size_t limit=archive_limit):limit_(std::min(limit,archive_limit)){}
    void start(std::uint64_t now){
        entries_.clear();bytes_=12;origin_=last_seen_=now;audio_=missed_=0;state_=State::recording;
    }
    void stop(){if(state_==State::recording)state_=State::complete;}
    State state()const{return state_;}
    std::size_t count()const{return entries_.size();}
    std::size_t bytes()const{return bytes_;}
    std::uint64_t missed()const{return missed_;}
    std::uint64_t duration()const{return entries_.empty()?0:entries_.back().time;}
    Append observe(std::uint64_t now,std::uint64_t tick,const render::Scene& scene,const render::OrbitCamera& camera,std::uint64_t audio){
        if(state_!=State::recording)return Append::ignored;
        if(now<last_seen_||(!entries_.empty()&&tick<entries_.back().tick)||(audio>>62)!=0){state_=State::invalid;return Append::stopped;}
        last_seen_=now;audio_=(audio&~255ull)|((audio_|audio)&255ull);
        const auto time=now-origin_;
        if(time>duration_limit_us){state_=State::limit;return Append::stopped;}
        if(!entries_.empty()&&time-entries_.back().time<interval_us)return Append::ignored;
        auto encoded=encode_sample({time,tick,audio_,camera,scene});
        if(!encoded){state_=State::invalid;return Append::stopped;}
        if(entries_.size()>=count_limit||bytes_>limit_||encoded->size()+4>limit_-bytes_){state_=State::limit;return Append::stopped;}
        if(!entries_.empty())missed_+=(time-entries_.back().time)/interval_us-1;
        bytes_+=encoded->size()+4;entries_.push_back({time,tick,std::move(*encoded)});audio_=0;return Append::stored;
    }
    std::size_t index_at(std::uint64_t time)const{
        if(entries_.empty())return 0;
        auto it=std::upper_bound(entries_.begin(),entries_.end(),time,[](auto t,const Entry& e){return t<e.time;});
        if(it!=entries_.begin())--it;
        return static_cast<std::size_t>(it-entries_.begin());
    }
    std::uint64_t time_at(std::size_t i)const{return entries_.empty()?0:entries_[std::min(i,entries_.size()-1)].time;}
    std::optional<Sample> sample_at(std::size_t i)const{return i<entries_.size()?decode_sample(entries_[i].bytes):std::nullopt;}
    std::optional<Sample> at(std::uint64_t time)const{return sample_at(index_at(time));}
    std::optional<Bytes> finish()const{
        if(state_==State::recording||entries_.empty()||bytes_>limit_)return std::nullopt;
        net::Writer header;header.u32(archive_magic);header.u32(static_cast<std::uint32_t>(entries_.size()));
        auto out=header.finish();out.reserve(bytes_);
        for(const auto& entry:entries_){
            net::Writer size;size.u32(static_cast<std::uint32_t>(entry.bytes.size()));auto n=size.finish();
            out.insert(out.end(),n.begin(),n.end());out.insert(out.end(),entry.bytes.begin(),entry.bytes.end());
        }
        net::Writer checksum;checksum.u32(crc32(out));auto tail=checksum.finish();out.insert(out.end(),tail.begin(),tail.end());
        return out;
    }
    static std::optional<Timeline> decode(std::span<const std::uint8_t> bytes){
        if(bytes.size()<12||bytes.size()>archive_limit)return std::nullopt;
        net::Reader head(bytes.first(8)),checksum(bytes.last(4));
        if(head.u32()!=archive_magic)return std::nullopt;
        const auto count=head.u32();
        if(count==0||count>count_limit||count>(bytes.size()-12)/93||checksum.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
        Timeline result;std::size_t pos=8;const auto end=bytes.size()-4;
        for(std::uint32_t n=0;n<count;++n){
            if(pos>end||end-pos<4)return std::nullopt;
            net::Reader size(bytes.subspan(pos,4));const auto length=size.u32();pos+=4;
            if(length>frame_limit||length>end-pos)return std::nullopt;
            auto data=bytes.subspan(pos,length);auto sample=decode_sample(data);
            if(!sample||(!result.entries_.empty()&&(sample->time_us<=result.entries_.back().time||
               sample->time_us-result.entries_.back().time<interval_us||sample->tick<result.entries_.back().tick)))return std::nullopt;
            if(!result.entries_.empty())result.missed_+=(sample->time_us-result.entries_.back().time)/interval_us-1;
            result.entries_.push_back({sample->time_us,sample->tick,Bytes(data.begin(),data.end())});pos+=length;
        }
        if(pos!=end)return std::nullopt;
        result.bytes_=bytes.size();result.state_=State::complete;return result;
    }
};
}
