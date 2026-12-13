#pragma once
#include "lan_discovery.h"
#include "snapshot_pacing.h"
#include <sstream>
#include "link_telemetry.h"
#include "snapshot_delta.h"
#include "match_history.h"
#include "map_json.h"
#include "frame_json.h"
#include "highland_arena.h"
#include "capture_layout.h"
#include <random>
namespace cv::net {
inline std::optional<Bytes> hello(const frame::Design& d){
    auto json=frame::encode_json(d);if(!json||json->size()>max_snapshot)return std::nullopt;
    Writer w;w.header(Kind::hello,handshake_version);auto b=w.finish();
    b.insert(b.end(),json->begin(),json->end());return b;
}
inline std::optional<frame::Design> decode_hello(std::span<const std::uint8_t> bytes){
    if(bytes.size()<=13||bytes.size()>13+max_snapshot)return std::nullopt;
    Reader r(bytes.first(13));auto version=r.header(Kind::hello);
    if(!version||*version!=handshake_version||!r.done())return std::nullopt;
    frame::Design design;
    if(!frame::decode_json(std::string_view(reinterpret_cast<const char*>(bytes.data()+13),bytes.size()-13),design))return std::nullopt;
    return design;
}
struct ResumeToken {
    std::uint64_t first{},second{};
    bool valid()const{return first||second;}
    auto operator<=>(const ResumeToken&)const=default;
};
inline ResumeToken new_resume_token(){
    std::array<unsigned char,16> bytes{};
    if(RAND_bytes(bytes.data(),static_cast<int>(bytes.size()))!=1)return {};
    ResumeToken token{};
    for(unsigned i=0;i<8;++i){token.first=(token.first<<8)|bytes[i];token.second=(token.second<<8)|bytes[8+i];}
    return token;
}
inline std::optional<Bytes> resume_packet(std::uint64_t epoch,ResumeToken token){
    if(!epoch||!token.valid())return std::nullopt;
    Writer w;w.header(Kind::resume,epoch);w.u64(token.first);w.u64(token.second);return w.finish();
}
inline std::optional<std::pair<std::uint64_t,ResumeToken>> decode_resume(std::span<const std::uint8_t> data){
    if(data.size()!=29)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::resume);if(!epoch)return std::nullopt;
    ResumeToken token{r.u64(),r.u64()};
    if(!r.done()||!token.valid())return std::nullopt;
    return std::pair{*epoch,token};
}
struct Welcome {std::uint64_t epoch{},tick{};PlayerId player{};maps::Definition map;ResumeToken token{};};
inline std::optional<Bytes> welcome(std::uint64_t epoch,std::uint64_t tick,PlayerId player,std::string_view map,ResumeToken token){
    if(!epoch||!player||!token.valid()||map.size()>max_snapshot-16)return std::nullopt;
    Writer w;w.header(Kind::welcome,epoch);w.u64(tick);w.u32(player);w.u64(token.first);w.u64(token.second);auto b=w.finish();
    b.insert(b.end(),map.begin(),map.end());return b;
}
inline std::optional<Welcome> decode_welcome(std::span<const std::uint8_t> bytes){
    if(bytes.size()<=41||bytes.size()>25+max_snapshot)return std::nullopt;
    Reader r(bytes.first(41));auto epoch=r.header(Kind::welcome);if(!epoch)return std::nullopt;
    Welcome w;w.epoch=*epoch;w.tick=r.u64();w.player=r.u32();w.token={r.u64(),r.u64()};
    if(!r.done()||!w.player||w.player>1000000||!w.token.valid()||!maps::decode(std::string_view(reinterpret_cast<const char*>(bytes.data()+41),bytes.size()-41),w.map))return std::nullopt;
    return w;
}
// Revision announcements are tiny and reliable; full maps are pulled explicitly.
// Empty state is a bounded refusal (rate limit, pressure or invalid export).
struct LayoutMarker {std::uint64_t epoch{},revision{};};
inline Bytes layout_marker(Kind kind,LayoutMarker m){
    Writer w;w.header(kind,m.epoch);w.u64(m.revision);return w.finish();
}
inline std::optional<LayoutMarker> decode_layout_marker(Kind kind,std::span<const std::uint8_t> bytes){
    if(bytes.size()!=21)return std::nullopt;
    Reader r(bytes);auto epoch=r.header(kind);if(!epoch)return std::nullopt;
    const auto revision=r.u64();if(!r.done()||!revision)return std::nullopt;
    return LayoutMarker{*epoch,revision};
}
inline std::optional<Bytes> layout_state(LayoutMarker m,std::string_view json){
    if(!m.epoch||!m.revision||json.size()>max_snapshot-16)return std::nullopt;
    auto b=layout_marker(Kind::layout_state,m);b.insert(b.end(),json.begin(),json.end());return b;
}
} // namespace cv::net
