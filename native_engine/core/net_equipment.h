#pragma once
#include "net_visual.h"
#include "map_definition.h"
#include "physics_ids.h"
namespace cv::net {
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
    Writer w;w.reserve(34);w.header(Kind::equipment,c.epoch);w.u64(c.sequence);w.u64(c.tick);w.u8(static_cast<std::uint8_t>(c.action));w.u32(c.part);return w.finish();
}
inline std::optional<EquipmentCommand> decode_equipment(std::span<const std::uint8_t> data){
    if(data.size()!=34)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::equipment);if(!epoch)return std::nullopt;
    EquipmentCommand c{*epoch,r.u64(),r.u64(),static_cast<EquipmentAction>(r.u8()),r.u32()};
    return r.done()&&valid(c)?std::optional<EquipmentCommand>(c):std::nullopt;
}
struct Receipt {std::uint64_t epoch{},sequence{};bool accepted{};};
inline Bytes encode_receipt(Receipt r){
    Writer w;w.reserve(22);w.header(Kind::receipt,r.epoch);w.u64(r.sequence);w.u8(r.accepted?1:0);return w.finish();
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
    Writer w;w.reserve(22);w.header(Kind::build_policy,p.epoch);w.u64(p.revision);w.u8(p.allowed?1:0);return w.finish();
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
    Writer w;w.reserve(29+p.placement.size());w.header(Kind::build_request,p.epoch);w.u64(p.revision);w.u64(p.serial);
    for(char x:p.placement)w.u8(static_cast<std::uint8_t>(x));
    return w.finish();
}
inline std::optional<BuildRequest> decode_build_request(std::span<const std::uint8_t> data){
    if(data.size()<30||data.size()>93)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::build_request);if(!epoch)return std::nullopt;
    BuildRequest p{*epoch,r.u64(),r.u64(),{}};
    p.placement.reserve(data.size()-29);
    for(std::size_t i=29;i<data.size();++i)p.placement.push_back(static_cast<char>(r.u8()));
    return r.done()&&valid(p)?std::optional<BuildRequest>(std::move(p)):std::nullopt;
}
inline Bytes encode_build_receipt(Receipt p){
    Writer w;w.reserve(22);w.header(Kind::build_receipt,p.epoch);w.u64(p.sequence);w.u8(p.accepted?1:0);return w.finish();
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
    Writer w;w.reserve(25+m.entries.size()*18);w.header(Kind::modules,m.epoch);w.u64(m.tick);w.u32(static_cast<std::uint32_t>(m.entries.size()));
    for(const auto& e:m.entries){w.u32(e.part);w.u8(static_cast<std::uint8_t>(e.kind));w.u8(e.flags);w.u32(e.cargo);w.f32(e.position);w.f32(e.target);}
    return w.finish();
}
inline std::optional<Modules> decode_modules(std::span<const std::uint8_t> data){
    if(data.size()<25||data.size()>25+128*18)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::modules);if(!epoch)return std::nullopt;
    Modules out{*epoch,r.u64(),{}};const auto count=r.u32();
    if(count>128||data.size()!=25+std::size_t(count)*18)return std::nullopt;
    out.entries.reserve(count);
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
    Writer w;w.reserve(46);w.header(Kind::cargo_progress,p.epoch);w.u64(p.tick);w.u64(p.elapsed_ticks);w.u64(p.hold_ticks);
    w.u32(p.completed);w.u32(p.total);w.u8(static_cast<std::uint8_t>(p.result));return w.finish();
}
inline std::optional<CargoProgress> decode_cargo_progress(std::span<const std::uint8_t> data){
    if(data.size()!=46)return std::nullopt;
    Reader r(data);auto epoch=r.header(Kind::cargo_progress);if(!epoch)return std::nullopt;
    CargoProgress p{*epoch,r.u64(),r.u64(),r.u64(),r.u32(),r.u32(),static_cast<maps::Result>(r.u8())};
    return r.done()&&valid(p)?std::optional<CargoProgress>(p):std::nullopt;
}

} // namespace cv::net
