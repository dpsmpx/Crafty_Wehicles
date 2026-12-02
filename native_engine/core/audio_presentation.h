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
class AudioPresentation {
    std::vector<AudioEquipment> equipment_;
    std::optional<net::Roster> roster_;
    std::optional<net::CargoProgress> cargo_;
public:
    void reset(){equipment_.clear();roster_.reset();cargo_.reset();}
    void reset_equipment(){equipment_.clear();}
    void equipment(std::vector<AudioEquipment> current,AudioFrame& out){
        if(current.size()>128){equipment_.clear();return;}
        std::sort(current.begin(),current.end(),[](const auto& a,const auto& b){return a.part<b.part;});
        for(std::size_t i=0;i<current.size();++i){
            auto& e=current[i];
            if(!e.part||!std::isfinite(e.position)||(i&&current[i-1].part==e.part)){equipment_.clear();return;}
        }
        for(auto& e:current){
            const auto prior=std::lower_bound(equipment_.begin(),equipment_.end(),e.part,[](const auto& a,PartId b){return a.part<b;});
            if(prior==equipment_.end()||prior->part!=e.part)continue;
            if(prior->cargo!=e.cargo)out.cues|=AudioFrame::coupling;
            // Measured displacement, not a requested target: a stalled
            // actuator does not play a start sound. Two thresholds limit chatter.
            const double delta=std::abs(e.position-prior->position);
            e.moving=e.movable&&prior->movable&&delta>(prior->moving?0.001:0.004);
            if(e.moving&&!prior->moving)out.cues|=AudioFrame::mechanism;
        }
        equipment_=std::move(current);
    }
    template<class Location> void roster(const net::Roster& current,PlayerId local,Location locate,AudioFrame& out){
        if(!roster_||roster_->epoch!=current.epoch||roster_->round!=current.round||roster_->competition!=current.competition){
            roster_=current;return;
        }
        const auto& previous=*roster_;
        if(current.tick<previous.tick)return;
        // A ready/countdown update may share the tick; identical counters are silent.
        for(const auto& m:current.members){
            auto old=std::find_if(previous.members.begin(),previous.members.end(),[&](const auto& x){return x.id==m.id;});
            if(old==previous.members.end())continue;
            if(m.id==local){
                if(m.activations>old->activations)out.cues|=AudioFrame::pulse;
                if(m.damage_events>old->damage_events)out.cues|=AudioFrame::impact;
                if(m.checkpoints>old->checkpoints||m.repairs>old->repairs)out.cues|=AudioFrame::goal;
                if(previous.phase==net::MatchPhase::running&&current.phase>=net::MatchPhase::first_wins){
                    const bool won=(m.team==1&&current.phase==net::MatchPhase::first_wins)||(m.team==2&&current.phase==net::MatchPhase::second_wins);
                    out.objective(0,0,true,won);
                }
            }else if(m.activations>old->activations){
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
