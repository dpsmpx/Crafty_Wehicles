// This TU intentionally includes only lightweight protocol modules.
#include "net_wire.h"
#include "stream_frames.h"
#include "snapshot_delta.h"
#include "match_history.h"
#include <cstdlib>
#include <limits>
namespace n=cv::net;
static void check(bool ok){if(!ok)std::abort();}
int main(){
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
