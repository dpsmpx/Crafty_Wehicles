#pragma once
#include "physics_math.h"
#include "driver_input.h"
#include <bit>
#include <span>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <optional>
#include <utility>
#include <cmath>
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
    void reserve(std::size_t count){out_.reserve(count);}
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
    // Borrow only within the lifetime of the input packet. Invalid lengths
    // fail closed; no temporary allocation or unaligned integer access.
    std::span<const std::uint8_t> take(std::size_t count){
        if(!ok_||count>in_.size()-pos_){ok_=false;return {};}
        const auto result=in_.subspan(pos_,count);pos_+=count;return result;
    }
    std::size_t remaining()const{return ok_?in_.size()-pos_:0;}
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
    Writer w;w.reserve(38);w.header(Kind::input,i.epoch);w.u64(i.sequence);w.u64(i.tick);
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

} // namespace cv::net
