#include "audio_presentation.h"
#include <cstdlib>
using namespace cv;
using namespace cv::play;
static void check(bool v){if(!v)std::abort();}
int main(){
    AudioPresentation a;AudioFrame f;
    a.equipment({{1,0,0,true,false}},f);check(f.cues==0);
    a.equipment({{1,7,0.02,true,false}},f);check(f.cues==(AudioFrame::coupling|AudioFrame::mechanism));
    f={};a.equipment({{1,7,0.04,true,false}},f);check(f.cues==0);
    a.equipment({{1,7,0.04,true,false}},f);check(f.cues==0);
    a.equipment({{1,0,0.06,true,false}},f);check(f.cues==(AudioFrame::coupling|AudioFrame::mechanism));
    f={};a.reset_equipment();a.equipment({{1,9,3,true,false}},f);check(f.cues==0);
    a.equipment({{1,9,3,true,false},{1,0,0,false,false}},f);check(f.cues==0);
    auto left=audio_location({-10,0,0},{},0),right=audio_location({10,0,0},{},0);
    check(left.gain==75&&left.pan==0&&right.gain==75&&right.pan==100);
    check(audio_location({40,0,0},{},0).gain==0);
    auto locate=[&](auto id){return id==2?right:left;};
    net::Roster r;r.epoch=5;r.tick=100;r.round=1;r.competition=net::Competition::duel;r.phase=net::MatchPhase::running;
    net::MatchMember local;local.id=1;local.team=1;local.activations=4;
    net::MatchMember remote;remote.id=2;remote.team=2;remote.activations=10;
    r.members={local,remote};
    a.roster(r,1,locate,f);check(f.cues==0);
    ++r.tick;++r.members[0].activations;++r.members[1].activations;++r.members[0].damage_events;
    a.roster(r,1,locate,f);check(f.cues==(AudioFrame::pulse|AudioFrame::impact|AudioFrame::remote_pulse));
    check(f.remote_gain==75&&f.remote_pan==100&&((f.packed()>>15)&127)==75);
    f={};a.roster(r,1,locate,f);check(f.cues==0);
    auto stale=r;--stale.tick;stale.members[0].activations+=10;
    a.roster(stale,1,locate,f);check(f.cues==0);
    ++r.tick;r.phase=net::MatchPhase::first_wins;a.roster(r,1,locate,f);check(f.cues==AudioFrame::success);
    f={};a.reset();a.roster(r,1,locate,f);check(f.cues==0);
    net::CargoProgress cargo;cargo.epoch=5;cargo.tick=10;cargo.total=2;
    a.cargo(cargo,f);check(f.cues==0);
    ++cargo.tick;++cargo.completed;a.cargo(cargo,f);check(f.cues==AudioFrame::goal);
    f={};++cargo.tick;++cargo.completed;cargo.result=maps::Result::success;a.cargo(cargo,f);check(f.cues==(AudioFrame::goal|AudioFrame::success));
    f={};a.cargo(cargo,f);check(f.cues==0);
    net::Roster sandbox;sandbox.epoch=8;sandbox.tick=1;sandbox.players={1,2};sandbox.sounds={{1,10,10,10,10},{2,10,10,10,10}};
    a.reset();f={};a.roster(sandbox,1,locate,f);check(f.cues==0&&f.remote_equipment==0);
    ++sandbox.tick;++sandbox.sounds[0].impact;++sandbox.sounds[0].coupling;++sandbox.sounds[1].pulse;++sandbox.sounds[1].mechanism;
    a.roster(sandbox,1,locate,f);check(f.cues==(AudioFrame::impact|AudioFrame::coupling|AudioFrame::remote_pulse)&&f.remote_equipment==2);
    f={};a.roster(sandbox,1,locate,f);check(f.cues==0&&f.remote_equipment==0);
    a.reset();a.roster(sandbox,1,locate,f);check(f.cues==0&&f.remote_equipment==0);
    {
        AudioPresentation live,recorded;AudioFrame live_frame,recorded_frame;
        live.roster(sandbox,1,locate,live_frame);recorded.roster(sandbox,1,locate,recorded_frame);
        check(!live_frame.cues&&!recorded_frame.cues);
        auto next=sandbox;++next.tick;++next.sounds[0].pulse;++next.sounds[1].mechanism;
        live.roster(next,1,locate,live_frame);recorded.roster(next,1,locate,recorded_frame);
        check(live_frame.packed()==recorded_frame.packed()&&recorded_frame.cues==AudioFrame::pulse&&recorded_frame.remote_equipment==2);
        recorded.reset();recorded_frame={};recorded.roster(next,1,locate,recorded_frame);check(!recorded_frame.cues&&!recorded_frame.remote_equipment);
    }
    check(rolling_level(0)==0&&rolling_level(2)>0&&rolling_level(101)==0);
    rolling_source(f,2,left);check(f.rolling>0&&f.rolling_pan==0);
    rolling_source(f,1,right);check(f.rolling_pan==0);
    rolling_source(f,5,right);check(f.rolling_pan==100);
    a.remote_equipment(2,{{1,0,0,true,false}},right,f);check(f.remote_equipment==0);
    a.remote_equipment(2,{{1,9,0,true,false}},right,f);check(f.remote_equipment==1&&f.equipment_gain==75);
    check(((f.packed()>>50)&3u)==1&&((f.packed()>>43)&127u)==100);
    net::Snapshot before,after;before.epoch=after.epoch=9;before.tick=100;after.tick=106;
    render::Instance wheel;wheel.key={render::Kind::wheel,1,0,2};wheel.owner=3;wheel.shape.center={0,0,0};wheel.shape.half={1,1,1};
    before.scene.instances={wheel};wheel.shape.center={0.1,0.2,0};after.scene.instances={wheel};
    const auto speed=wheel_motion(before,after,2);check(speed&&std::abs(*speed-2)<0.001);
    check(!wheel_motion(before,after,1));
    after.scene.instances[0].owner=4;check(!wheel_motion(before,after,2));
    auto second=wheel;second.key.id=2;after.scene.instances.push_back(second);before.scene.instances.push_back(second);
    check(!wheel_motion(before,after,2)); // representative changed owner; no substitution
    before.scene.instances.pop_back();after.scene.instances.pop_back();
    after.scene.instances[0].owner=3;after.tick=130;check(!wheel_motion(before,after,2));
    after.tick=106;after.scene.instances[0].shape.center={10,0,0};check(!wheel_motion(before,after,2));
}
