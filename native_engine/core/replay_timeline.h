#pragma once
#include "net_protocol.h"
#include "render_camera.h"
#include "audio_frame.h"
#include "render_convoy_markers.h"
#include "render_training_markers.h"
#include <limits>

namespace cv::replay {
// Independent local envelope. The embedded scene uses the existing validated
// value codec, with a fixed local epoch; no network identities or credentials.
inline constexpr std::uint32_t frame_magic=0x31465243u; // CRF1
inline constexpr std::uint32_t frame_visual_magic=0x32465243u; // CRF2
inline constexpr std::uint32_t frame_state_magic=0x33465243u; // CRF3
inline constexpr std::uint32_t frame_context_magic=0x34465243u; // CRF4
inline constexpr std::uint32_t frame_perspective_magic=0x35465243u; // CRF5
inline constexpr std::uint32_t frame_local_magic=0x36465243u; // CRF6
inline constexpr std::uint32_t frame_convoy_magic=0x38465243u; // CRF8
inline constexpr std::uint32_t frame_detail_magic=0x39465243u; // CRF9
inline constexpr std::uint32_t frame_ai_layout_magic=0x41465243u; // CRFA: explicit offline arena layout
inline constexpr std::uint32_t archive_magic=0x31505243u; // CRP1
inline constexpr std::uint64_t interval_us=50000, duration_limit_us=1800ull*1000000;
// WMS1: eight-byte header plus two uint32 IDs and three float3 endpoints
// per wheel. Keep the existing 32 MiB total archive limit.
inline constexpr std::size_t wheel_mount_frame_limit=8u+2048u*44u;
inline constexpr std::size_t archive_limit=32u*1024u*1024u, scene_frame_limit=net::max_snapshot+64u+2048u*75u+256u*24u+8u+wheel_mount_frame_limit, legacy_frame_limit=scene_frame_limit+512u, frame_limit=scene_frame_limit+1024u;
inline constexpr std::size_t count_limit=36001;
using net::Bytes;
// Same IEEE CRC32 wire value as the original bitwise implementation.
// Compile-time table avoids eight polynomial steps for every archive byte.
inline constexpr auto crc32_table=[]{
    std::array<std::uint32_t,256> table{};
    for(std::uint32_t i=0;i<256;++i){
        auto value=i;
        for(unsigned bit=0;bit<8;++bit)value=(value>>1)^(0xedb88320u&(0u-(value&1u)));
        table[i]=value;
    }
    return table;
}();
inline std::uint32_t crc32(std::span<const std::uint8_t> bytes){
    std::uint32_t crc=0xffffffffu;
    for(auto byte:bytes)crc=(crc>>8)^crc32_table[(crc^byte)&255u];
    return ~crc;
}
// Append little-endian fields directly to an already owned output buffer.
inline void append_replay_u32(Bytes& out,std::uint32_t value){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<std::uint8_t>(value>>(8*i)));
}
inline void append_replay_crc(Bytes& out,std::size_t start=0){
    const auto checksum=crc32(std::span<const std::uint8_t>(out).subspan(start));
    append_replay_u32(out,checksum);
}
inline bool valid_camera(const render::OrbitCamera& c){
    return net::bounded(c.target,10000)&&std::isfinite(c.yaw)&&std::abs(c.yaw)<=3.142&&
        std::isfinite(c.pitch)&&std::abs(c.pitch)<=1.451&&std::isfinite(c.distance)&&c.distance>=2&&c.distance<=80&&
        std::isfinite(c.fov)&&c.fov>0.01&&c.fov<3.13;
}
enum class LocalKind:std::uint32_t {engineering,freight,training,combined,convoy};
struct LocalObjective {
    LocalKind kind{};maps::Result result{};std::uint32_t completed{},total{};
    std::uint64_t elapsed_ticks{},score{};maps::Medal medal{};
    std::optional<render::CargoMarker> marker{};
};
inline bool valid_local(const LocalObjective& o){
    return static_cast<unsigned>(o.kind)<=4&&static_cast<unsigned>(o.result)<=3&&static_cast<unsigned>(o.medal)<=3&&
        o.total>0&&o.total<=(o.kind==LocalKind::training?32u:o.kind==LocalKind::combined?96u:64u)&&o.completed<=o.total&&
        o.elapsed_ticks<=86400ull*120&&o.score<=320000&&
        (o.result!=maps::Result::success||o.completed==o.total)&&
        (o.medal==maps::Medal::none||o.result==maps::Result::success)&&
        (!o.marker||(o.kind!=LocalKind::training&&o.result==maps::Result::running&&o.completed<o.total&&render::valid_cargo_marker(*o.marker)));
}
// MatchMode and MatchResult ordinals are fixed here independently of LAN.
inline constexpr std::uint32_t ai_layout_standard=1,ai_layout_highland=2;
inline bool ai_layout_mode(std::uint32_t mode){return mode==0||mode==1||mode==6;}
struct AiMatch {
    std::uint32_t mode{},result{},ticks{},friendly{},enemy{},progress{},opponent_progress{},gates{},finish{},opponent_finish{},countdown{};
    std::uint32_t first_score{},second_score{},occupancy{},done{},total{},credits{},services{};
    std::optional<render::CargoMarker> marker{};
    std::uint32_t layout=ai_layout_standard;
};
inline bool valid_ai(const AiMatch& a){
    if((a.layout!=ai_layout_standard&&a.layout!=ai_layout_highland)||(a.layout==ai_layout_highland&&!ai_layout_mode(a.mode)))return false;
    if(a.mode>11||a.result>3||a.ticks>72000||a.friendly>4||a.enemy>4||a.credits>10000||a.services>1000000||a.countdown>360)return false;
    const unsigned gates=a.mode==8?3u:a.mode==9||a.mode==10?5u:a.mode==11?12u:0u;
    if((gates&&a.ticks>21600)||a.gates!=gates||a.progress>gates||a.opponent_progress>gates||a.finish>a.ticks||a.opponent_finish>a.ticks)return false;
    if(!gates&&(a.finish||a.opponent_finish||a.countdown))return false;
    if(gates&&((a.progress==gates)!=(a.finish!=0)||(a.opponent_progress==gates)!=(a.opponent_finish!=0)))return false;
    if(a.mode==6){
        if(a.first_score>net::capture_target||a.second_score>net::capture_target||a.occupancy>net::capture_mask_limit)return false;
    }else if(a.first_score||a.second_score||a.occupancy)return false;
    const bool objectives=a.mode==3||a.mode==4;
    if((a.total>0)!=objectives||a.total>68||a.done>a.total)return false;
    return !a.marker||(objectives&&a.result==0&&render::valid_cargo_marker(*a.marker));
}
struct ConvoyPoint {double x{},z{};};
struct ConvoyDetail {
    enum Flag:std::uint32_t {route=1,recovery=2,supply=4,supplied=8,maintenance=16,pending=32,repair_gate=64,relay=128,overhaul=256,funded=512};
    std::uint32_t flags{},selected{},credits{},services{},switches{},service{},staging{},relay_vehicle{},cargo_owner{},states{};
    std::array<std::optional<ConvoyPoint>,3> waypoints{},casualties{};
    unsigned state(unsigned index)const{return (states>>(4*index))&15u;}
};
inline bool valid_convoy(const ConvoyDetail& d,const LocalObjective& o){
    using C=ConvoyDetail;
    if(o.kind!=LocalKind::convoy||d.flags>1023||d.selected<1||d.selected>3||d.credits>10000||d.services>1000000||d.switches>1000000||d.service>3||d.staging>3||d.relay_vehicle>3||d.cargo_owner>3||d.states>0xfffu)return false;
    if((d.service&&d.service==d.selected)||(d.staging&&d.staging==d.selected)||(d.service&&d.service==d.staging))return false;
    if((d.flags&C::supplied)&&!(d.flags&C::supply))return false;
    if((d.flags&(C::pending|C::overhaul|C::funded))&&!(d.flags&C::maintenance))return false;
    if((d.flags&C::repair_gate)&&(!(d.flags&C::pending)||o.marker))return false;
    if(d.relay_vehicle&&!(d.flags&C::relay))return false;
    for(unsigned i=0;i<3;++i){
        if(d.state(i)>13)return false;
        const auto id=i+1;
        if(d.waypoints[i]){
            const auto p=*d.waypoints[i];
            if(!std::isfinite(p.x)||!std::isfinite(p.z)||std::abs(p.x)>28||std::abs(p.z)>28||id==d.selected||id==d.service||id==d.staging)return false;
        }
        if(d.casualties[i]){
            const auto p=*d.casualties[i];
            if(!(d.flags&C::route)||(d.flags&C::recovery)||d.state(i)>1||!std::isfinite(p.x)||!std::isfinite(p.z)||std::abs(p.x)>10000||std::abs(p.z)>10000)return false;
        }
    }
    return true;
}
struct ConvoyCondition {
    std::array<double,3> integrity{};
    double maintenance_damage{};
    std::uint32_t overhaul_price{};
};
struct ReplayDetails {
    std::vector<render::TargetBar> targets;
    std::optional<ConvoyCondition> condition;
    bool empty()const{return targets.empty()&&!condition;}
};
struct Sample {
    std::uint64_t time_us{},tick{},audio{};
    render::OrbitCamera camera;
    render::Scene scene;
    std::optional<net::Roster> roster{};
    std::optional<net::CargoProgress> cargo{};
    std::optional<std::uint32_t> viewer{};
    std::optional<render::CargoMarker> cargo_marker{};
    std::optional<LocalObjective> local{};
    std::optional<AiMatch> ai{};
    std::optional<ConvoyDetail> convoy{};
    ReplayDetails details{};
};
inline bool valid_details(const Sample& s){
    const auto& d=s.details;if(d.empty())return true;
    if(!s.local||!valid_local(*s.local)||s.roster||s.cargo||s.ai||d.targets.size()>render::target_bar_limit)return false;
    if(!d.targets.empty()){
        if(s.local->kind!=LocalKind::training&&s.local->kind!=LocalKind::combined)return false;
        if(d.targets.size()>s.local->total-s.local->completed||!std::all_of(d.targets.begin(),d.targets.end(),render::valid_target_bar))return false;
    }
    if(d.condition){
        if(!s.convoy||s.local->kind!=LocalKind::convoy)return false;
        const auto& c=*d.condition;
        if(!std::all_of(c.integrity.begin(),c.integrity.end(),[](double x){return std::isfinite(x)&&x>=0&&x<=1;}))return false;
        if(!std::isfinite(c.maintenance_damage)||c.maintenance_damage<0||c.maintenance_damage>10000000||c.overhaul_price>10000)return false;
        if(!(s.convoy->flags&ConvoyDetail::maintenance)&&c.maintenance_damage!=0)return false;
        if(c.overhaul_price&&(!(s.convoy->flags&ConvoyDetail::overhaul)||!(s.convoy->flags&ConvoyDetail::pending)))return false;
    }
    return true;
}
inline bool valid_perspective(const Sample& sample){
    if(sample.viewer&&(!sample.roster||!*sample.viewer||!std::binary_search(sample.roster->players.begin(),sample.roster->players.end(),*sample.viewer)))return false;
    return !sample.cargo_marker||(sample.cargo&&sample.cargo->result==maps::Result::running&&sample.cargo->completed<sample.cargo->total&&render::valid_cargo_marker(*sample.cargo_marker));
}
// CRF2 appends bounded render-only metadata after the unchanged network
// snapshot. Record stable catalog strings, never arbitrary remote meshes.
// Canonical key ordering is shared by encoder and the snapshot decoder.
using net::has_visual;
using net::encode_visual;
using net::decode_visual;
inline std::optional<Bytes> encode_scene_sample(const Sample& sample){
    if(sample.time_us>duration_limit_us||!valid_camera(sample.camera)||(sample.audio>>62)!=0)return std::nullopt;
    net::Snapshot snapshot{1,sample.tick,sample.scene};
    const bool electrical=net::has_state(snapshot.scene);
    const bool visual=electrical||!snapshot.scene.actuator_rods.empty()||!snapshot.scene.wheel_mounts.empty()||
        std::any_of(snapshot.scene.instances.begin(),snapshot.scene.instances.end(),has_visual);
    if(visual)render::sort_scene(snapshot.scene);
    auto scene=net::encode(snapshot);if(!scene)return std::nullopt;
    auto extension=visual?encode_visual(snapshot.scene,electrical):std::optional<Bytes>(Bytes{});
    if(!extension)return std::nullopt;
    net::Writer w;w.u32(electrical?frame_state_magic:visual?frame_visual_magic:frame_magic);w.u64(sample.time_us);w.u64(sample.audio);
    w.vec(sample.camera.target);w.f32(sample.camera.yaw);w.f32(sample.camera.pitch);w.f32(sample.camera.distance);w.f32(sample.camera.fov);
    w.u32(static_cast<std::uint32_t>(scene->size()));
    auto out=w.finish();
    const auto total=out.size()+scene->size()+extension->size()+4;
    if(total>scene_frame_limit)return std::nullopt;
    out.reserve(total);out.insert(out.end(),scene->begin(),scene->end());
    out.insert(out.end(),extension->begin(),extension->end());
    append_replay_crc(out);
    return out;
}
inline std::optional<Sample> decode_scene_sample(std::span<const std::uint8_t> bytes){
    constexpr std::size_t header=52,tail=4;
    if(bytes.size()<header+33+tail||bytes.size()>scene_frame_limit)return std::nullopt;
    net::Reader r(bytes.first(header));
    const auto magic=r.u32();
    if(magic!=frame_magic&&magic!=frame_visual_magic&&magic!=frame_state_magic)return std::nullopt;
    Sample sample;sample.time_us=r.u64();sample.audio=r.u64();sample.camera.target=r.vec();
    sample.camera.yaw=r.f32();sample.camera.pitch=r.f32();sample.camera.distance=r.f32();sample.camera.fov=r.f32();
    const auto size=r.u32();
    if(!r.done()||sample.time_us>duration_limit_us||(sample.audio>>62)!=0||!valid_camera(sample.camera)||
        size>net::max_snapshot||bytes.size()<header+std::size_t(size)+tail||
        (magic==frame_magic&&bytes.size()!=header+std::size_t(size)+tail))return std::nullopt;
    net::Reader checksum(bytes.last(tail));if(checksum.u32()!=crc32(bytes.first(bytes.size()-tail)))return std::nullopt;
    auto scene=net::decode_snapshot(bytes.subspan(header,size));
    if(!scene||scene->epoch!=1)return std::nullopt;
    if(magic!=frame_magic&&!decode_visual(bytes.subspan(header+size,bytes.size()-header-size-tail),scene->scene,magic==frame_state_magic))return std::nullopt;
    sample.tick=scene->tick;sample.scene=std::move(scene->scene);return sample;
}
// CRF4 wraps one legacy scene frame and validated presentation-only context.
// Local epoch is fixed; sound counters, addresses, tokens and credentials are excluded.
inline std::optional<Bytes> encode_base_sample(const Sample& sample){
    auto base=encode_scene_sample(sample);if(!base)return std::nullopt;
    if(!valid_perspective(sample)||(sample.convoy&&(!sample.local||!valid_convoy(*sample.convoy,*sample.local))))return std::nullopt;
    if(sample.ai){
        if(sample.local||sample.roster||sample.cargo||sample.viewer||sample.cargo_marker||!valid_ai(*sample.ai))return std::nullopt;
        const auto& a=*sample.ai;net::Writer w;w.u32(frame_ai_layout_magic);w.u32(static_cast<std::uint32_t>(base->size()));
        for(const auto value:{a.mode,a.result,a.ticks,a.friendly,a.enemy,a.progress,a.opponent_progress,a.gates,a.finish,a.opponent_finish,a.countdown,a.first_score,a.second_score,a.occupancy,a.done,a.total,a.credits,a.services})w.u32(value);
        w.u32(a.marker?1u:0u);const auto m=a.marker.value_or(render::CargoMarker{});w.f32(m.x);w.f32(m.z);w.f32(m.radius);
        w.u32(a.layout);
        auto out=w.finish();const auto total=out.size()+base->size()+4;if(total>frame_limit)return std::nullopt;
        out.reserve(total);out.insert(out.end(),base->begin(),base->end());
        append_replay_crc(out);return out;
    }
    if(sample.local){
        if(sample.roster||sample.cargo||sample.viewer||sample.cargo_marker||!valid_local(*sample.local))return std::nullopt;
        const auto& o=*sample.local;net::Writer w;w.u32(sample.convoy?frame_convoy_magic:frame_local_magic);w.u32(static_cast<std::uint32_t>(base->size()));
        w.u32(static_cast<std::uint32_t>(o.kind));w.u32(static_cast<std::uint32_t>(o.result));w.u32(o.completed);w.u32(o.total);
        w.u64(o.elapsed_ticks);w.u64(o.score);w.u32(static_cast<std::uint32_t>(o.medal));w.u32(o.marker?1u:0u);
        const auto m=o.marker.value_or(render::CargoMarker{});w.f32(m.x);w.f32(m.z);w.f32(m.radius);
        if(sample.convoy){
            const auto& d=*sample.convoy;
            for(const auto value:{d.flags,d.selected,d.credits,d.services,d.switches,d.service,d.staging,d.relay_vehicle,d.cargo_owner,d.states})w.u32(value);
            for(const auto* points:{&d.waypoints,&d.casualties})for(const auto& point:*points){
                w.u32(point?1u:0u);const auto p=point.value_or(ConvoyPoint{});w.f32(p.x);w.f32(p.z);
            }
        }
        auto out=w.finish();const auto total=out.size()+base->size()+4;if(total>frame_limit)return std::nullopt;
        out.reserve(total);out.insert(out.end(),base->begin(),base->end());
        append_replay_crc(out);return out;
    }
    if(!sample.roster&&!sample.cargo)return base;
    const bool extended=sample.viewer.has_value()||sample.cargo_marker.has_value();
    Bytes roster,cargo;
    if(sample.roster){auto r=*sample.roster;r.epoch=1;r.sounds.clear();auto b=net::encode(r);if(!b)return std::nullopt;roster=std::move(*b);}
    if(sample.cargo){auto c=*sample.cargo;c.epoch=1;auto b=net::encode(c);if(!b)return std::nullopt;cargo=std::move(*b);}
    net::Writer w;w.u32(extended?frame_perspective_magic:frame_context_magic);w.u32(static_cast<std::uint32_t>(base->size()));w.u32(static_cast<std::uint32_t>(roster.size()));w.u32(static_cast<std::uint32_t>(cargo.size()));
    if(extended){
        w.u32(sample.viewer.value_or(0));w.u32(sample.cargo_marker?1u:0u);
        const auto marker=sample.cargo_marker.value_or(render::CargoMarker{});w.f32(marker.x);w.f32(marker.z);w.f32(marker.radius);
    }
    auto out=w.finish();const auto total=out.size()+base->size()+roster.size()+cargo.size()+4;
    if(total>frame_limit)return std::nullopt;
    out.reserve(total);out.insert(out.end(),base->begin(),base->end());out.insert(out.end(),roster.begin(),roster.end());out.insert(out.end(),cargo.begin(),cargo.end());
    append_replay_crc(out);return out;
}
inline std::optional<Sample> decode_base_sample(std::span<const std::uint8_t> bytes){
    if(bytes.size()<4||bytes.size()>frame_limit)return std::nullopt;
    net::Reader magic(bytes.first(4));const auto kind=magic.u32();
    if(kind==frame_ai_layout_magic){
        constexpr std::size_t ai_header=100;
        if(bytes.size()<ai_header+4)return std::nullopt;
        net::Reader h(bytes.first(ai_header));h.u32();const auto size=h.u32();AiMatch a;
        for(auto* value:{&a.mode,&a.result,&a.ticks,&a.friendly,&a.enemy,&a.progress,&a.opponent_progress,&a.gates,&a.finish,&a.opponent_finish,&a.countdown,&a.first_score,&a.second_score,&a.occupancy,&a.done,&a.total,&a.credits,&a.services})*value=h.u32();
        const auto present=h.u32();const render::CargoMarker m{h.f32(),h.f32(),h.f32()};
        a.layout=h.u32();
        if(!h.done()||present>1||(!present&&(m.x!=0||m.z!=0||m.radius!=0))||size>scene_frame_limit||ai_header+4ull+size!=bytes.size())return std::nullopt;
        if(present)a.marker=m;
        if(!valid_ai(a))return std::nullopt;
        net::Reader crc(bytes.last(4));if(crc.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
        auto sample=decode_scene_sample(bytes.subspan(ai_header,size));if(!sample)return std::nullopt;
        sample->ai=a;return sample;
    }
    if(kind==frame_local_magic||kind==frame_convoy_magic){
        const std::size_t local_header=kind==frame_convoy_magic?172u:60u;
        if(bytes.size()<local_header+4)return std::nullopt;
        net::Reader h(bytes.first(local_header));h.u32();const auto size=h.u32();
        LocalObjective o;o.kind=static_cast<LocalKind>(h.u32());o.result=static_cast<maps::Result>(h.u32());o.completed=h.u32();o.total=h.u32();
        o.elapsed_ticks=h.u64();o.score=h.u64();o.medal=static_cast<maps::Medal>(h.u32());const auto present=h.u32();
        const render::CargoMarker m{h.f32(),h.f32(),h.f32()};
        std::optional<ConvoyDetail> detail;
        if(kind==frame_convoy_magic){
            ConvoyDetail d;
            for(auto* value:{&d.flags,&d.selected,&d.credits,&d.services,&d.switches,&d.service,&d.staging,&d.relay_vehicle,&d.cargo_owner,&d.states})*value=h.u32();
            for(auto* points:{&d.waypoints,&d.casualties})for(auto& point:*points){
                const auto has=h.u32();const ConvoyPoint p{h.f32(),h.f32()};
                if(has>1||(!has&&(p.x!=0||p.z!=0)))return std::nullopt;
                if(has)point=p;
            }
            detail=d;
        }
        if(!h.done()||present>1||(!present&&(m.x!=0||m.z!=0||m.radius!=0))||size>scene_frame_limit||local_header+4ull+size!=bytes.size())return std::nullopt;
        if(present)o.marker=m;
        if(!valid_local(o)||(detail&&!valid_convoy(*detail,o)))return std::nullopt;
        net::Reader crc(bytes.last(4));if(crc.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
        auto sample=decode_scene_sample(bytes.subspan(local_header,size));if(!sample)return std::nullopt;
        sample->local=o;sample->convoy=detail;return sample;
    }
    if(kind!=frame_context_magic&&kind!=frame_perspective_magic)return decode_scene_sample(bytes);
    const std::size_t header_size=kind==frame_perspective_magic?36u:16u;
    if(bytes.size()<header_size+4)return std::nullopt;
    net::Reader header(bytes.first(header_size));header.u32();const auto base=header.u32(),roster=header.u32(),cargo=header.u32();
    std::optional<std::uint32_t> viewer;std::optional<render::CargoMarker> marker;
    if(kind==frame_perspective_magic){
        const auto id=header.u32(),present=header.u32();const render::CargoMarker value{header.f32(),header.f32(),header.f32()};
        if(present>1||(!present&&(value.x!=0||value.z!=0||value.radius!=0))||(!id&&!present))return std::nullopt;
        if(id)viewer=id;
        if(present)marker=value;
    }
    if(!header.done()||base>scene_frame_limit||roster>378||(cargo!=0&&cargo!=46)||(!roster&&!cargo)||header_size+4ull+base+roster+cargo!=bytes.size())return std::nullopt;
    net::Reader crc(bytes.last(4));if(crc.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
    auto result=decode_scene_sample(bytes.subspan(header_size,base));if(!result)return std::nullopt;
    if(roster){auto r=net::decode_roster(bytes.subspan(header_size+base,roster));if(!r||r->epoch!=1||!r->sounds.empty())return std::nullopt;result->roster=std::move(*r);}
    if(cargo){auto c=net::decode_cargo_progress(bytes.subspan(header_size+base+roster,cargo));if(!c||c->epoch!=1)return std::nullopt;result->cargo=std::move(*c);}
    result->viewer=viewer;result->cargo_marker=marker;
    if(!valid_perspective(*result))return std::nullopt;
    return result;
}
// CRF9 is a single, nonrecursive envelope around a CRF6 or CRF8 frame.
inline std::optional<Bytes> encode_sample(const Sample& sample){
    if(!valid_details(sample))return std::nullopt;
    auto inner=encode_base_sample(sample);if(!inner||inner->size()>legacy_frame_limit)return std::nullopt;
    if(sample.details.empty())return inner;
    const auto& d=sample.details;net::Writer w;w.u32(frame_detail_magic);w.u32(static_cast<std::uint32_t>(inner->size()));
    w.u32(static_cast<std::uint32_t>(d.targets.size()));w.u32(d.condition?1u:0u);
    for(const auto& bar:d.targets){w.vec(bar.left);w.f32(bar.health);}
    if(d.condition){for(double value:d.condition->integrity)w.f32(value);w.f32(d.condition->maintenance_damage);w.u32(d.condition->overhaul_price);}
    auto out=w.finish();const auto total=out.size()+inner->size()+4;if(total>frame_limit)return std::nullopt;
    out.reserve(total);out.insert(out.end(),inner->begin(),inner->end());
    append_replay_crc(out);return out;
}
inline std::optional<Sample> decode_sample(std::span<const std::uint8_t> bytes){
    if(bytes.size()<4||bytes.size()>frame_limit)return std::nullopt;
    net::Reader magic(bytes.first(4));if(magic.u32()!=frame_detail_magic){
        if(bytes.size()>legacy_frame_limit)return std::nullopt;
        return decode_base_sample(bytes);
    }
    if(bytes.size()<20)return std::nullopt;
    net::Reader head(bytes.first(16));head.u32();const auto size=head.u32(),count=head.u32(),condition=head.u32();
    if(count>render::target_bar_limit||condition>1||(!count&&!condition)||size<4||size>legacy_frame_limit)return std::nullopt;
    const std::size_t offset=16u+16u*count+20u*condition;
    if(offset+4ull+size!=bytes.size())return std::nullopt;
    net::Reader crc(bytes.last(4));if(crc.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
    auto inner=bytes.subspan(offset,size);net::Reader inner_magic(inner.first(4));const auto kind=inner_magic.u32();
    if(kind!=frame_local_magic&&kind!=frame_convoy_magic)return std::nullopt;
    auto sample=decode_base_sample(inner);if(!sample)return std::nullopt;
    net::Reader r(bytes.subspan(16,offset-16));sample->details.targets.reserve(count);
    for(unsigned i=0;i<count;++i)sample->details.targets.push_back({r.vec(),r.f32()});
    if(condition){ConvoyCondition c;for(auto& value:c.integrity)value=r.f32();c.maintenance_damage=r.f32();c.overhaul_price=r.u32();sample->details.condition=c;}
    if(!r.done()||!valid_details(*sample))return std::nullopt;
    return sample;
}
// Bounded capture window. Sample actual presented scenes, not repeated input.
// If the producer misses an interval, retain the real timestamp; never invent
// intermediate snapshots. Multiple audio cues coalesce until next capture.
class Timeline {
public:
    enum class State {idle,recording,complete,limit,invalid};
    enum class Append {ignored,stored,stopped};
private:
    struct Entry {std::uint64_t time,tick,audio;Bytes bytes;};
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
    Append observe(std::uint64_t now,std::uint64_t tick,const render::Scene& scene,const render::OrbitCamera& camera,std::uint64_t audio,const net::Roster* roster=nullptr,const net::CargoProgress* cargo=nullptr,std::optional<std::uint32_t> viewer=std::nullopt,std::optional<render::CargoMarker> marker=std::nullopt,std::optional<LocalObjective> local=std::nullopt,std::optional<AiMatch> ai=std::nullopt,std::optional<ConvoyDetail> convoy=std::nullopt,const ReplayDetails& details={}){
        if(state_!=State::recording)return Append::ignored;
        if(now<last_seen_||(!entries_.empty()&&tick<entries_.back().tick)||(audio>>62)!=0){state_=State::invalid;return Append::stopped;}
        last_seen_=now;
        // Continuous levels follow the latest observation; one-shot spatial
        // metadata follows the loudest pending event until the next sample.
        constexpr std::uint64_t remote_mask=0x3fffull<<15,equipment_mask=0xfffull<<50;
        const auto previous_audio=audio_;
        audio_=(audio&~255ull)|((previous_audio|audio)&255ull);
        if((previous_audio&play::AudioFrame::remote_pulse)&&(!(audio&play::AudioFrame::remote_pulse)||((previous_audio>>15)&127ull)>((audio>>15)&127ull)))
            audio_=(audio_&~remote_mask)|(previous_audio&remote_mask);
        if(((previous_audio>>50)&3ull)&&(!((audio>>50)&3ull)||((previous_audio>>52)&31ull)>((audio>>52)&31ull)))
            audio_=(audio_&~equipment_mask)|(previous_audio&equipment_mask);
        const auto time=now-origin_;
        if(time>duration_limit_us){state_=State::limit;return Append::stopped;}
        if(!entries_.empty()&&time-entries_.back().time<interval_us)return Append::ignored;
        auto encoded=encode_sample({time,tick,audio_,camera,scene,roster?std::optional<net::Roster>(*roster):std::nullopt,cargo?std::optional<net::CargoProgress>(*cargo):std::nullopt,viewer,marker,local,ai,convoy,details});
        if(!encoded){state_=State::invalid;return Append::stopped;}
        if(entries_.size()>=count_limit||bytes_>limit_||encoded->size()+4>limit_-bytes_){state_=State::limit;return Append::stopped;}
        if(!entries_.empty())missed_+=(time-entries_.back().time)/interval_us-1;
        bytes_+=encoded->size()+4;entries_.push_back({time,tick,audio_,std::move(*encoded)});audio_=0;return Append::stored;
    }
    std::size_t index_at(std::uint64_t time)const{
        if(entries_.empty())return 0;
        auto it=std::upper_bound(entries_.begin(),entries_.end(),time,[](auto t,const Entry& e){return t<e.time;});
        if(it!=entries_.begin())--it;
        return static_cast<std::size_t>(it-entries_.begin());
    }
    std::uint64_t time_at(std::size_t i)const{return entries_.empty()?0:entries_[std::min(i,entries_.size()-1)].time;}
    std::uint64_t audio_at(std::size_t i)const{return i<entries_.size()?entries_[i].audio:0;}
    std::optional<Sample> sample_at(std::size_t i)const{return i<entries_.size()?decode_sample(entries_[i].bytes):std::nullopt;}
    std::optional<Sample> at(std::uint64_t time)const{return sample_at(index_at(time));}
    // Copy only newly captured complete frames, bounded independently
    // of total recording size. The caller owns the returned bytes.
    std::size_t append_checkpoint(Bytes& out,std::size_t first,std::size_t limit)const{
        if(first>=entries_.size()||out.size()>limit)return 0;
        std::size_t count=0;
        for(std::size_t i=first;i<entries_.size();++i){
            const auto& frame=entries_[i].bytes;
            if(frame.size()+4>limit-out.size())break;
            append_replay_u32(out,static_cast<std::uint32_t>(frame.size()));
            out.insert(out.end(),frame.begin(),frame.end());++count;
        }
        return count;
    }
    bool can_finish()const{return state_!=State::recording&&!entries_.empty()&&bytes_<=limit_;}
    // Append a complete CRP1 envelope to a caller's output. Its checksum
    // excludes any existing prefix. On rejection leave the prefix untouched.
    bool append_archive(Bytes& out,std::size_t limit=archive_limit)const{
        if(!can_finish()||out.size()>limit||bytes_>limit-out.size())return false;
        const auto start=out.size();out.reserve(start+bytes_);
        append_replay_u32(out,archive_magic);append_replay_u32(out,static_cast<std::uint32_t>(entries_.size()));
        for(const auto& entry:entries_){
            append_replay_u32(out,static_cast<std::uint32_t>(entry.bytes.size()));
            out.insert(out.end(),entry.bytes.begin(),entry.bytes.end());
        }
        append_replay_crc(out,start);return true;
    }
    std::optional<Bytes> finish()const{
        Bytes out;if(!append_archive(out))return std::nullopt;return out;
    }
    static std::optional<Timeline> decode(std::span<const std::uint8_t> bytes){
        if(bytes.size()<12||bytes.size()>archive_limit)return std::nullopt;
        net::Reader head(bytes.first(8)),checksum(bytes.last(4));
        if(head.u32()!=archive_magic)return std::nullopt;
        const auto count=head.u32();
        if(count==0||count>count_limit||count>(bytes.size()-12)/93||checksum.u32()!=crc32(bytes.first(bytes.size()-4)))return std::nullopt;
        Timeline result;result.entries_.reserve(count);std::size_t pos=8;const auto end=bytes.size()-4;
        for(std::uint32_t n=0;n<count;++n){
            if(pos>end||end-pos<4)return std::nullopt;
            net::Reader size(bytes.subspan(pos,4));const auto length=size.u32();pos+=4;
            if(length>frame_limit||length>end-pos)return std::nullopt;
            auto data=bytes.subspan(pos,length);auto sample=decode_sample(data);
            if(!sample||(!result.entries_.empty()&&(sample->time_us<=result.entries_.back().time||
               sample->time_us-result.entries_.back().time<interval_us||sample->tick<result.entries_.back().tick)))return std::nullopt;
            if(!result.entries_.empty())result.missed_+=(sample->time_us-result.entries_.back().time)/interval_us-1;
            result.entries_.push_back({sample->time_us,sample->tick,sample->audio,Bytes(data.begin(),data.end())});pos+=length;
        }
        if(pos!=end)return std::nullopt;
        result.bytes_=bytes.size();result.state_=State::complete;return result;
    }
};
}
