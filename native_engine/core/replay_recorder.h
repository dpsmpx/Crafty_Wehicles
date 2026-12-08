#pragma once
#include "replay_archive.h"

namespace cv::replay {
// GL-owner policy: at most one automatic fragment per observed competitive
// round in a room session. Busy storage is never overwritten; a later frame
// may start the current round once the previous archive is acknowledged.
class LanRoundCapture {
    std::optional<std::uint32_t> attempted_;
public:
    bool eligible(bool enabled,bool ready,bool running,bool busy,std::uint32_t round)const{
        return enabled&&ready&&running&&!busy&&attempted_!=round;
    }
    void mark(std::uint32_t round){attempted_=round;}
    bool matches(std::uint32_t round)const{return attempted_==round;}
    void reset(){attempted_.reset();}
};
// One bounded recording at a time. Never discard an unsaved nonempty
// archive merely because another run starts. GL owner only.
class Recorder {
    Timeline timeline_;
    Bytes ground_;
    std::uint64_t serial_=0,tick_=0;
    bool automatic_=false;
public:
    bool active()const{return timeline_.state()==Timeline::State::recording;}
    bool pending()const{return !active()&&timeline_.count()!=0;}
    bool automatic()const{return automatic_;}
    std::uint64_t serial()const{return serial_;}
    bool start(std::uint64_t now,bool automatic,const physics::Ground& ground={}){
        if(active()||pending()||serial_==UINT64_MAX)return false;
        auto data=encode_ground(ground);if(!data)return false;
        ground_=std::move(*data);timeline_=Timeline(archive_limit-ground_.size()-16);
        ++serial_;tick_=0;automatic_=automatic;timeline_.start(now);return true;
    }
    void stop(){timeline_.stop();}
    Timeline::Append observe(std::uint64_t now,unsigned ticks,const render::Scene& scene,const render::OrbitCamera& camera,std::uint64_t audio,const net::Roster* roster=nullptr,const net::CargoProgress* cargo=nullptr,std::optional<std::uint32_t> viewer=std::nullopt,std::optional<render::CargoMarker> marker=std::nullopt,std::optional<LocalObjective> local=std::nullopt,std::optional<AiMatch> ai=std::nullopt,std::optional<ConvoyDetail> convoy=std::nullopt,const ReplayDetails& details={}){
        if(!active())return Timeline::Append::ignored;
        tick_+=ticks;return timeline_.observe(now,tick_,scene,camera,audio,roster,cargo,viewer,marker,local,ai,convoy,details);
    }
    // CRJ1 is a private recovery chunk, not a public replay format.
    // Header: magic, first frame index, frame count, terrain byte count.
    // Only the first chunk carries terrain; existing CRF frame bytes follow.
    std::optional<Bytes> checkpoint(std::uint64_t serial,std::size_t first)const{
        if(serial!=serial_||(!active()&&!pending())||first>=timeline_.count()||ground_.empty())return std::nullopt;
        constexpr std::size_t limit=1024u*1024u;
        net::Writer header;header.u32(0x314a5243u);header.u32(static_cast<std::uint32_t>(first));
        header.u32(0);header.u32(first==0?static_cast<std::uint32_t>(ground_.size()):0u);
        auto out=header.finish();
        if(first==0)out.insert(out.end(),ground_.begin(),ground_.end());
        const auto count=timeline_.append_checkpoint(out,first,limit);
        if(!count)return std::nullopt;
        for(unsigned k=0;k<4;++k)out[8+k]=static_cast<std::uint8_t>(count>>(8*k));
        return out;
    }
    std::optional<Bytes> archive(std::uint64_t serial)const{
        return serial==serial_&&pending()?pack_archive(timeline_,ground_):std::nullopt;
    }
    bool acknowledge(std::uint64_t serial){
        if(serial!=serial_||!pending())return false;
        timeline_=Timeline{};ground_.clear();automatic_=false;return true;
    }
    std::string status()const{
        const char* state=active()?"REC":pending()?(timeline_.state()==Timeline::State::limit?"LIMIT":timeline_.state()==Timeline::State::invalid?"INVALID":"READY"):"IDLE";
        return std::string("REPLAY1\t")+state+"\t"+std::to_string(serial_)+"\t"+std::to_string(timeline_.count())+"\t"+
            std::to_string(timeline_.duration())+"\t"+std::to_string(timeline_.bytes()+(ground_.empty()?0:ground_.size()+16))+"\t"+std::to_string(timeline_.missed())+"\t"+std::to_string(automatic_);
    }
};
}
