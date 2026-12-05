#pragma once
#include "audio_frame.h"
#include "net_protocol.h"
namespace cv::play {
using namespace cv::physics;
// Presentation-only state. Samples are bounded and first observations are
// silent, so joins, reconnects, mode switches and settings resets cannot replay history.
struct AudioEquipment {
    PartId part{};
    BodyId cargo{};
    double position{};
    bool movable{},moving{};
};
struct AudioLocation {unsigned gain{},pan=50;};
inline AudioLocation audio_location(Vec3 source,Vec3 listener,double yaw){
    if(!finite(source)||!finite(listener)||!std::isfinite(yaw))return {};
    const auto d=source-listener;
    const double distance=norm(d);
    if(!std::isfinite(distance)||distance>=40)return {};
    const double side=distance>1e-6?dot(d,Vec3{std::cos(yaw),0,-std::sin(yaw)})/distance:0;
    return {static_cast<unsigned>(std::clamp((1-distance/40)*100,0.0,100.0)),
            static_cast<unsigned>(std::clamp(50+50*side,0.0,100.0))};
}
// A speed proxy, not measured engine RPM. Only horizontally moving
// wheels/vehicles generate a rolling loop. Reject teleports and stale gaps.
inline unsigned rolling_level(double speed){
    if(!std::isfinite(speed)||speed<0.35||speed>100)return 0;
    return static_cast<unsigned>(std::clamp(15+speed*5,0.0,100.0));
}
inline void rolling_source(AudioFrame& out,double speed,AudioLocation at){
    const auto level=rolling_level(speed);
    if(!level||!at.gain)return;
    if(level*at.gain>out.rolling*out.rolling_gain){
        out.rolling=level;out.rolling_gain=at.gain;out.rolling_pan=at.pan;
    }
}
inline std::optional<double> wheel_motion(const net::Snapshot& before,const net::Snapshot& after,PlayerId player){
    if(before.epoch!=after.epoch||after.tick<=before.tick||after.tick-before.tick>24||!player)return std::nullopt;
    // One deterministic representative per player, two bounded linear
    // scans rather than a nested search through every wheel.
    const render::Instance* current=nullptr;
    for(const auto& i:after.scene.instances)if(i.key.player==player&&i.key.kind==render::Kind::wheel&&(!current||i.key<current->key))current=&i;
    if(!current)return std::nullopt;
    for(const auto& prior:before.scene.instances){
        if(prior.key!=current->key)continue;
        if(prior.owner!=current->owner||prior.shape.kind!=current->shape.kind||norm(prior.shape.half-current->shape.half)>0.001)return std::nullopt;
        auto displacement=current->shape.center-prior.shape.center;
        if(!finite(displacement)||norm(displacement)>5)return std::nullopt;
        displacement.y=0;
        const double speed=norm(displacement)*120/double(after.tick-before.tick);
        if(std::isfinite(speed)&&speed<=100)return speed;
        return std::nullopt;
    }
    return std::nullopt;
}
class AudioPresentation {
    std::vector<AudioEquipment> equipment_;
    std::map<PlayerId,std::vector<AudioEquipment>> remote_equipment_;
    std::optional<net::Roster> roster_;
    std::optional<net::CargoProgress> cargo_;
public:
    void reset(){equipment_.clear();remote_equipment_.clear();roster_.reset();cargo_.reset();}
    void reset_equipment(){equipment_.clear();remote_equipment_.clear();}
    static void equipment_delta(std::vector<AudioEquipment>& baseline,std::vector<AudioEquipment> current,AudioFrame& out){
        if(current.size()>128){baseline.clear();return;}
        std::sort(current.begin(),current.end(),[](const auto& a,const auto& b){return a.part<b.part;});
        for(std::size_t i=0;i<current.size();++i){
            auto& e=current[i];
            if(!e.part||!std::isfinite(e.position)||(i&&current[i-1].part==e.part)){baseline.clear();return;}
        }
        for(auto& e:current){
            const auto prior=std::lower_bound(baseline.begin(),baseline.end(),e.part,[](const auto& a,PartId b){return a.part<b;});
            if(prior==baseline.end()||prior->part!=e.part)continue;
            if(prior->cargo!=e.cargo)out.cues|=AudioFrame::coupling;
            // Measured displacement, not a requested target: a stalled
            // actuator does not play a start sound. Two thresholds limit chatter.
            const double delta=std::abs(e.position-prior->position);
            e.moving=e.movable&&prior->movable&&delta>(prior->moving?0.001:0.004);
            if(e.moving&&!prior->moving)out.cues|=AudioFrame::mechanism;
        }
        baseline=std::move(current);
    }
    void equipment(std::vector<AudioEquipment> current,AudioFrame& out){equipment_delta(equipment_,std::move(current),out);}
    void remote_equipment(PlayerId id,std::vector<AudioEquipment> current,AudioLocation at,AudioFrame& out){
        if(!id||(!remote_equipment_.contains(id)&&remote_equipment_.size()>=8))return;
        AudioFrame delta;equipment_delta(remote_equipment_[id],std::move(current),delta);
        if(at.gain>out.equipment_gain&&(delta.cues&(AudioFrame::coupling|AudioFrame::mechanism))){
            out.remote_equipment=(delta.cues&AudioFrame::coupling)?1u:2u;
            out.equipment_gain=at.gain;out.equipment_pan=at.pan;
        }
    }
    template<class Location> void roster(const net::Roster& current,PlayerId local,Location locate,AudioFrame& out){
        if(!roster_||roster_->epoch!=current.epoch||roster_->round!=current.round||roster_->competition!=current.competition){
            roster_=current;return;
        }
        const auto& previous=*roster_;
        if(current.tick<previous.tick)return;
        // A ready/countdown update may share the tick; identical counters are silent.
        for(const auto& s:current.sounds){
            const auto old=std::find_if(previous.sounds.begin(),previous.sounds.end(),[&](const auto& x){return x.id==s.id;});
            if(old==previous.sounds.end())continue;
            if(s.id==local){
                if(s.pulse>old->pulse)out.cues|=AudioFrame::pulse;
                if(s.impact>old->impact)out.cues|=AudioFrame::impact;
                if(s.coupling>old->coupling)out.cues|=AudioFrame::coupling;
                if(s.mechanism>old->mechanism)out.cues|=AudioFrame::mechanism;
            }else{
                const auto at=locate(s.id);
                if(s.pulse>old->pulse&&at.gain>out.remote_gain){out.cues|=AudioFrame::remote_pulse;out.remote_gain=at.gain;out.remote_pan=at.pan;}
                if(at.gain>out.equipment_gain&&(s.coupling>old->coupling||s.mechanism>old->mechanism)){
                    out.remote_equipment=s.coupling>old->coupling?1u:2u;out.equipment_gain=at.gain;out.equipment_pan=at.pan;
                }
            }
        }
        for(const auto& m:current.members){
            auto old=std::find_if(previous.members.begin(),previous.members.end(),[&](const auto& x){return x.id==m.id;});
            if(old==previous.members.end())continue;
            if(m.id==local){
                if(current.sounds.empty()&&m.activations>old->activations)out.cues|=AudioFrame::pulse;
                if(current.sounds.empty()&&m.damage_events>old->damage_events)out.cues|=AudioFrame::impact;
                if(m.checkpoints>old->checkpoints||m.repairs>old->repairs)out.cues|=AudioFrame::goal;
                if(previous.phase==net::MatchPhase::running&&current.phase>=net::MatchPhase::first_wins){
                    const bool won=(m.team==1&&current.phase==net::MatchPhase::first_wins)||(m.team==2&&current.phase==net::MatchPhase::second_wins);
                    out.objective(0,0,true,won);
                }
            }else if(current.sounds.empty()&&m.activations>old->activations){
                const auto at=locate(m.id);
                if(at.gain>out.remote_gain){out.cues|=AudioFrame::remote_pulse;out.remote_gain=at.gain;out.remote_pan=at.pan;}
            }
        }
        if(net::is_race(current.competition)&&previous.phase==net::MatchPhase::waiting&&current.phase==net::MatchPhase::running)out.cues|=AudioFrame::goal;
        roster_=current;
    }
    void cargo(const net::CargoProgress& current,AudioFrame& out){
        if(!cargo_||cargo_->epoch!=current.epoch){cargo_=current;return;}
        if(current.tick<cargo_->tick)return;
        out.objective(cargo_->completed,current.completed,cargo_->result==maps::Result::running&&current.result!=maps::Result::running,current.result==maps::Result::success);
        cargo_=current;
    }
};
}
