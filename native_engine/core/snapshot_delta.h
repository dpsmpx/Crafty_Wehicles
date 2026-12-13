#pragma once
#include "net_roster.h"
#include <array>
#include <algorithm>
#include <map>
namespace cv::net {
// Fixed 16-byte changed blocks against an independently retained full
// baseline. No dependency on an earlier replaceable delta.
inline constexpr std::size_t delta_block=16;
inline std::uint64_t snapshot_digest(std::span<const std::uint8_t> data){
    std::uint64_t h=14695981039346656037ull;
    for(auto byte:data){h^=byte;h*=1099511628211ull;}return h;
}
struct Baseline {std::uint64_t tick{},digest{};Bytes bytes;};
inline std::optional<Bytes> make_delta(const Baseline& base,std::span<const std::uint8_t> target,std::optional<std::uint64_t> target_digest={}){
    if(target.size()!=base.bytes.size()||target.size()<33||target.size()>max_snapshot)return std::nullopt;
    const auto blocks=(target.size()+delta_block-1)/delta_block;
    // At most 2048 bytes of bitmap scratch for a 256 KiB snapshot.
    // Count changed bytes before allocating the exact output; copy each
    // changed block only once. Keep the original strict full fallback.
    std::array<std::uint8_t,((max_snapshot+delta_block-1)/delta_block+7)/8> bitmap{};
    const auto bitmap_size=(blocks+7)/8;
    if(28+bitmap_size>=target.size())return std::nullopt;
    const auto budget=target.size()-28-bitmap_size;
    std::size_t changed=0;
    for(std::size_t i=0;i<blocks;++i){
        const auto start=i*delta_block,count=std::min(delta_block,target.size()-start);
        auto part=target.subspan(start,count);
        if(std::equal(part.begin(),part.end(),base.bytes.begin()+static_cast<std::ptrdiff_t>(start)))continue;
        bitmap[i/8]|=static_cast<std::uint8_t>(1u<<(i%8));
        if(count>=budget-changed)return std::nullopt;
        changed+=count;
    }
    Writer w;w.reserve(28+bitmap_size+changed);
    w.u64(base.tick);w.u64(base.digest);w.u64(target_digest?*target_digest:snapshot_digest(target));w.u32(static_cast<std::uint32_t>(target.size()));
    auto out=w.finish();
    out.insert(out.end(),bitmap.begin(),bitmap.begin()+static_cast<std::ptrdiff_t>(bitmap_size));
    for(std::size_t i=0;i<blocks;++i)if(bitmap[i/8]&(1u<<(i%8))){
        const auto start=i*delta_block,count=std::min(delta_block,target.size()-start);
        auto part=target.subspan(start,count);
        out.insert(out.end(),part.begin(),part.end());
    }
    return out;
}
// One cache per authoritative publication. A baseline tick identifies a
// unique snapshot within the room; digest also distinguishes other fixtures.
// Failed delta encodings are cached as well, avoiding repeated full fallbacks.
class PublicationDeltas {
    std::span<const std::uint8_t> target_;
    std::uint64_t digest_;
    std::map<std::pair<std::uint64_t,std::uint64_t>,std::optional<Bytes>> entries_;
    std::uint64_t builds_{},reuses_{};
public:
    explicit PublicationDeltas(std::span<const std::uint8_t> target)
        :target_(target),digest_(snapshot_digest(target)){}
    const Bytes* get(const Baseline& base){
        auto [it,inserted]=entries_.try_emplace(std::pair{base.tick,base.digest});
        if(inserted){it->second=make_delta(base,target_,digest_);++builds_;}
        else{++reuses_;}
        return it->second?&*it->second:nullptr;
    }
    std::uint64_t digest()const{return digest_;}
    std::uint64_t builds()const{return builds_;}
    std::uint64_t reuses()const{return reuses_;}
};
// Use the common host clock, rather than a different one-second phase for
// each join. Congested peers catch up when their reliable queue drains.
inline bool periodic_keyframe_due(std::uint64_t tick,std::uint64_t baseline_tick){
    return tick/120>baseline_tick/120;
}
enum class DeltaStatus {applied,missing_base,invalid};
struct DeltaResult {DeltaStatus status=DeltaStatus::invalid;Bytes bytes;};
inline DeltaResult apply_delta(const Baseline* base,std::span<const std::uint8_t> data){
    if(data.size()<28||data.size()>max_snapshot)return {};
    Reader r(data.first(28));const auto tick=r.u64(),digest=r.u64(),target_digest=r.u64();const auto size=r.u32();
    if(!r.done()||size<33||size>max_snapshot)return {};
    const auto blocks=(std::size_t(size)+delta_block-1)/delta_block,bitmap_size=(blocks+7)/8;
    if(data.size()<28+bitmap_size)return {};
    const auto bitmap=data.subspan(28,bitmap_size);
    if(blocks%8&&(bitmap.back()>> (blocks%8)))return {};
    std::size_t expected=28+bitmap_size;
    for(std::size_t i=0;i<blocks;++i)if(bitmap[i/8]&(1u<<(i%8)))expected+=std::min(delta_block,std::size_t(size)-i*delta_block);
    if(expected!=data.size())return {};
    if(!base||base->tick!=tick||base->digest!=digest||base->bytes.size()!=size)return {DeltaStatus::missing_base,{}};
    Bytes out=base->bytes;std::size_t cursor=28+bitmap_size;
    for(std::size_t i=0;i<blocks;++i)if(bitmap[i/8]&(1u<<(i%8))){
        const auto start=i*delta_block,count=std::min(delta_block,out.size()-start);
        std::copy_n(data.begin()+static_cast<std::ptrdiff_t>(cursor),count,out.begin()+static_cast<std::ptrdiff_t>(start));cursor+=count;
    }
    if(snapshot_digest(out)!=target_digest)return {DeltaStatus::missing_base,{}};
    return {DeltaStatus::applied,std::move(out)};
}
enum class StateEncoding:std::uint8_t {keyframe,full,delta};
struct StateBundle {
    std::uint64_t epoch{},tick{};
    StateEncoding encoding{};
    std::span<const std::uint8_t> world,modules,roster,cargo;
};
inline std::optional<Bytes> encode_bundle(const StateBundle& b){
    if(!b.epoch||static_cast<unsigned>(b.encoding)>2||b.world.empty()||b.modules.empty()||b.roster.empty())return std::nullopt;
    std::size_t size=38;
    for(auto part:{b.world,b.modules,b.roster,b.cargo}){if(part.size()>max_snapshot-size)return std::nullopt;size+=part.size();}
    Writer w;w.reserve(size);w.header(Kind::state_bundle,b.epoch);w.u64(b.tick);w.u8(static_cast<std::uint8_t>(b.encoding));
    for(auto part:{b.world,b.modules,b.roster,b.cargo})w.u32(static_cast<std::uint32_t>(part.size()));
    auto out=w.finish();
    for(auto part:{b.world,b.modules,b.roster,b.cargo})out.insert(out.end(),part.begin(),part.end());
    return out;
}
inline std::optional<StateBundle> decode_bundle(std::span<const std::uint8_t> data){
    if(data.size()<38||data.size()>max_snapshot)return std::nullopt;
    Reader r(data.first(38));auto epoch=r.header(Kind::state_bundle);if(!epoch)return std::nullopt;
    StateBundle b;b.epoch=*epoch;b.tick=r.u64();b.encoding=static_cast<StateEncoding>(r.u8());
    if(static_cast<unsigned>(b.encoding)>2)return std::nullopt;
    std::array<std::uint32_t,4> lengths{};for(auto& length:lengths)length=r.u32();
    if(!r.done()||!lengths[0]||!lengths[1]||!lengths[2])return std::nullopt;
    std::size_t pos=38;std::array<std::span<const std::uint8_t>*,4> parts{&b.world,&b.modules,&b.roster,&b.cargo};
    for(std::size_t i=0;i<parts.size();++i){
        if(lengths[i]>data.size()-pos)return std::nullopt;
        *parts[i]=data.subspan(pos,lengths[i]);pos+=lengths[i];
    }
    return pos==data.size()?std::optional<StateBundle>(b):std::nullopt;
}
inline std::optional<Bytes> encode_resync(std::uint64_t epoch,std::uint64_t serial){
    if(!epoch||!serial)return std::nullopt;
    Writer w;w.reserve(21);w.header(Kind::resync,epoch);w.u64(serial);return w.finish();
}
inline std::optional<Echo> decode_resync(std::span<const std::uint8_t> data){
    if(data.size()!=21)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::resync);if(!epoch)return std::nullopt;
    Echo out{*epoch,r.u64()};return r.done()&&out.serial?std::optional<Echo>(out):std::nullopt;
}
}
