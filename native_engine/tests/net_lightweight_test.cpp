// This TU intentionally includes only lightweight protocol modules.
#include "net_wire.h"
#include "stream_frames.h"
#include "snapshot_delta.h"
#include "match_history.h"
#include <cstdlib>
#include <limits>
namespace n=cv::net;
static void check(bool ok){if(!ok)std::abort();}
// Previous wire construction as an independent byte-for-byte reference.
static std::optional<n::Bytes> reference_delta(const n::Baseline& base,std::span<const std::uint8_t> target){
    if(target.size()!=base.bytes.size()||target.size()<33||target.size()>n::max_snapshot)return std::nullopt;
    const auto blocks=(target.size()+15)/16;
    n::Bytes bitmap((blocks+7)/8,0),changes;
    if(28+bitmap.size()>=target.size())return std::nullopt;
    for(std::size_t i=0;i<blocks;++i){
        const auto start=i*16,count=std::min(std::size_t(16),target.size()-start);
        const auto part=target.subspan(start,count);
        if(std::equal(part.begin(),part.end(),base.bytes.begin()+static_cast<std::ptrdiff_t>(start)))continue;
        bitmap[i/8]|=static_cast<std::uint8_t>(1u<<(i%8));
        changes.insert(changes.end(),part.begin(),part.end());
    }
    if(28+bitmap.size()+changes.size()>=target.size())return std::nullopt;
    n::Writer w;w.u64(base.tick);w.u64(base.digest);w.u64(n::snapshot_digest(target));w.u32(static_cast<std::uint32_t>(target.size()));
    auto out=w.finish();out.insert(out.end(),bitmap.begin(),bitmap.end());out.insert(out.end(),changes.begin(),changes.end());return out;
}
static void delta_regression(){
    for(const auto size:{std::size_t(32),std::size_t(33),std::size_t(47),std::size_t(128),std::size_t(129),std::size_t(257),n::max_snapshot}){
        n::Baseline base{120,0,n::Bytes(size,7)};base.digest=n::snapshot_digest(base.bytes);
        for(unsigned stride:{1u,2u,7u,19u,1024u}){
            auto target=base.bytes;
            for(std::size_t i=0;i<target.size();i+=stride)target[i]^=31;
            const auto delta=n::make_delta(base,target);
            check(delta==reference_delta(base,target));
            if(delta)check(n::apply_delta(&base,*delta).bytes==target);
        }
        check(n::make_delta(base,base.bytes)==reference_delta(base,base.bytes));
        auto tail=base.bytes;tail.back()^=1;
        const auto delta=n::make_delta(base,tail);
        check(delta==reference_delta(base,tail));
        if(delta)check(n::apply_delta(&base,*delta).bytes==tail);
    }
    n::Bytes raw{1,2,3,4};
    n::Reader r(raw);check(r.u8()==1);
    auto part=r.take(2);check(part.size()==2&&part[0]==2&&part[1]==3&&r.good());
    check(r.take(0).empty()&&r.good());
    check(r.take(2).empty()&&!r.good()&&!r.done());
    check(r.take(1).empty()&&!r.good());
    n::Reader exact(raw);check(exact.take(raw.size()).size()==raw.size()&&exact.done());
}
static void frame_regression(){
    n::FrameWriter writer;n::FrameReader reader;
    const n::Bytes old(200,7),next(100,8),control{9};
    check(writer.push(old,n::QueueClass::snapshot));
    check(writer.push(control)&&writer.push(next,n::QueueClass::snapshot));
    check(writer.replaced()==1&&writer.reused_buffers()==0);
    check(writer.push(old,n::QueueClass::snapshot)&&writer.reused_buffers()==1&&writer.replaced()==2);
    const auto drain=[&](){
        while(writer.pending()){
            const auto part=writer.front();check(reader.feed(part)&&writer.consume(part.size()));
        }
    };
    drain();check(reader.pop()==control&&reader.pop()==old&&!reader.pop());
    // An input view can alias the queued entry until serialization finishes.
    check(writer.push(next,n::QueueClass::input));
    const auto view=writer.front().subspan(4);
    check(writer.push(view,n::QueueClass::input));
    drain();check(reader.pop()==next&&!reader.pop());
    check(writer.push(old,n::QueueClass::snapshot));
    check(reader.feed(writer.front().first(3))&&writer.consume(3));
    check(writer.push(next,n::QueueClass::snapshot)&&writer.push(control,n::QueueClass::snapshot));
    drain();check(reader.pop()==old&&reader.pop()==control&&!reader.pop());
    const auto reuses=writer.reused_buffers();
    writer.release();check(writer.push(next,n::QueueClass::input)&&writer.reused_buffers()==reuses);
    writer.release();reader.release();
    // Reliable frames never seed the reuse cache; oversized retired
    // replaceable groups do not increase its per-writer allocation budget.
    check(writer.push(old));drain();check(reader.pop()==old);
    check(writer.push(next,n::QueueClass::input)&&writer.reused_buffers()==reuses);
    writer.release();
    const n::Bytes large(n::max_frame,17);
    check(writer.push(large,n::QueueClass::snapshot));drain();check(reader.pop()==large);
    check(writer.push(next,n::QueueClass::input)&&writer.reused_buffers()==reuses);
    writer.release();
    check(writer.push(large)&&writer.push(large)&&writer.pending()==n::max_pending);
    drain();check(reader.available()==0&&reader.pop()==large&&reader.pop()==large&&reader.available()==n::max_pending);
    // Exercise compacting an occupied reader before filling the budget.
    check(writer.push(large)&&writer.push(large));drain();check(reader.pop()==large);
    check(writer.push(large));drain();check(reader.pop()==large&&reader.pop()==large&&!reader.pop());
}
int main(){
    delta_regression();
    frame_regression();
    const n::Input input{7,9,11,{0.25,-0.5,true}};
    const auto bytes=n::encode(input);check(bytes&&bytes->size()==38);
    check((*bytes)[0]==0x43&&(*bytes)[1]==0x4e&&(*bytes)[2]==0x56&&(*bytes)[3]==0x31);
    const auto decoded=n::decode_input(*bytes);
    check(decoded&&decoded->epoch==7&&decoded->sequence==9&&decoded->tick==11&&decoded->drive.throttle==0.25&&decoded->drive.steer==-0.5&&decoded->drive.brake);
    auto invalid=input;invalid.drive.throttle=std::numeric_limits<double>::quiet_NaN();check(!n::encode(invalid));
    auto trailing=*bytes;trailing.push_back(0);check(!n::decode_input(trailing));
    n::Writer writer;writer.header(n::Kind::ping,5);writer.u64(17);
    const auto echo=writer.finish();auto ping=n::decode_echo(n::Kind::ping,echo);check(ping&&ping->epoch==5&&ping->serial==17);
    check(!n::decode_echo(n::Kind::pong,echo));
    check(n::match_capacity(n::Competition::teams)==4&&n::is_race(n::Competition::slalom));
    check(n::valid_history(1,{})&&!n::valid_history(0,{}));
    n::Bytes framed{static_cast<std::uint8_t>(bytes->size()),0,0,0};framed.insert(framed.end(),bytes->begin(),bytes->end());
    n::FrameReader reader;check(reader.feed(framed));
    check(n::snapshot_digest(*bytes)!=n::snapshot_digest(trailing));
    const auto resync=n::encode_resync(7,12);check(resync&&n::decode_resync(*resync)&&n::decode_resync(*resync)->serial==12);
}
