#pragma once
#include "replay_archive.h"
#include "render_links.h"
namespace cv::replay {
// Pure presentation; never advances physics or sends a game command.
class Playback {
    Timeline timeline_;
    physics::Ground ground_;
    bool has_terrain_=false;
    std::size_t index_=std::numeric_limits<std::size_t>::max();
    std::optional<Sample> sample_;
    render::Batches batches_;
    render::SpringStyle style_=render::SpringStyle::simple;
    render::OrbitCamera free_;
    bool original_=true,detailed_=false;
public:
    explicit Playback(Timeline timeline):timeline_(std::move(timeline)){}
    explicit Playback(Archive archive):timeline_(std::move(archive.timeline)),ground_(std::move(archive.ground)),has_terrain_(archive.has_terrain){}
    const physics::Ground& ground()const{return ground_;}
    bool has_terrain()const{return has_terrain_;}
    std::uint64_t duration()const{return timeline_.duration();}
    std::size_t count()const{return timeline_.count();}
    std::uint64_t step(std::uint64_t time,int direction)const{
        auto i=timeline_.index_at(time);
        if(direction>0&&i+1<count())++i;
        else if(direction<0&&i&&timeline_.time_at(i)==time)--i;
        return timeline_.time_at(i);
    }
    bool select(std::uint64_t time,bool original,render::SpringStyle style,double yaw=0,double pitch=0,double zoom=1,double dx=0,double dz=0,bool detailed=false){
        auto i=timeline_.index_at(std::min(time,duration()));const bool changed=i!=index_;
        if(changed){auto next=timeline_.sample_at(i);if(!next)return false;sample_=std::move(next);index_=i;}
        if(!sample_)return false;
        if(changed||style!=style_||detailed!=detailed_){
            render::scene_batches_into(batches_,sample_->scene,style,detailed);style_=style;detailed_=detailed;
        }
        if(!original&&original_)free_=sample_->camera;
        original_=original;
        if(!original_){
            free_.orbit(yaw,pitch);free_.zoom(zoom);
            if(std::isfinite(dx)&&std::isfinite(dz)){
                free_.target.x=std::clamp(free_.target.x+std::clamp(dx,-10.0,10.0),-10000.0,10000.0);
                free_.target.z=std::clamp(free_.target.z+std::clamp(dz,-10.0,10.0),-10000.0,10000.0);
            }
        }
        return true;
    }
    const render::Batches& batches()const{return batches_;}
    const render::OrbitCamera& camera()const{return original_?sample_->camera:free_;}
};
}
