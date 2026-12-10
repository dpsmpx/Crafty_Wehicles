#pragma once
#include "replay_archive.h"
#include "render_match_markers.h"
namespace cv::replay {
// Vec3 is declared in cv::vehicle; arithmetic lives in cv::physics.
using physics::operator+;
using physics::operator-;
using physics::operator*;
using physics::norm;
// Replay uses the earlier sample's topology and discrete state until
// the next recorded timestamp. Unlike a live replica, a replay must not
// reveal a fracture, spawn, damage or switch state before it was recorded.
inline void blend_replay_scene(render::Scene& out,const render::Scene& before,const render::Scene& after,double alpha){
    out=before;
    const auto t=render::alpha_value(alpha);
    if(t<=0)return;
    if(t>=1){out=after;return;}
    auto next=after.instances.begin();
    for(auto& instance:out.instances){
        while(next!=after.instances.end()&&next->key<instance.key)++next;
        if(next==after.instances.end()||next->key!=instance.key||next->owner!=instance.owner||
           next->visual_id!=instance.visual_id)continue;
        const auto& shape=next->shape;
        if(shape.kind!=instance.shape.kind||norm(shape.half-instance.shape.half)>0.001||
           norm(shape.center-instance.shape.center)>5)continue;
        instance.shape.center=instance.shape.center+(shape.center-instance.shape.center)*t;
        instance.shape.axes=render::axes(render::interpolate(net::axes_rotation(instance.shape.axes),net::axes_rotation(shape.axes),t));
        if(!instance.visual_id.empty()){
            instance.visual_axes=render::axes(render::interpolate(net::axes_rotation(instance.visual_axes),net::axes_rotation(next->visual_axes),t));
            if(instance.motion_level>=0&&next->motion_level>=0){
                const auto pi=std::acos(-1.0);
                const auto from=render::model_angle(instance.motion_level),to=render::model_angle(next->motion_level);
                instance.motion_level=render::angle_level(std::remainder(from+std::remainder(to-from,2*pi)*t,2*pi));
            }
        }
    }
    // Link segments have no stable IDs in CRP1/2. Keep their recorded
    // endpoints rather than inventing correspondence after a link breaks.
}
inline render::OrbitCamera blend_replay_camera(const render::OrbitCamera& before,const render::OrbitCamera& after,double alpha){
    const auto t=render::alpha_value(alpha);
    if(t<=0)return before;
    if(t>=1)return after;
    auto camera=before;
    const auto turn=2*std::acos(-1.0);
    camera.target=before.target+(after.target-before.target)*t;
    camera.yaw=std::remainder(before.yaw+std::remainder(after.yaw-before.yaw,turn)*t,turn);
    camera.pitch=before.pitch+(after.pitch-before.pitch)*t;
    camera.distance=before.distance+(after.distance-before.distance)*t;
    camera.fov=before.fov+(after.fov-before.fov)*t;
    return camera;
}
// Pure presentation; never advances physics or sends a game command.
class Playback {
    Timeline timeline_;
    physics::Ground ground_;
    bool has_terrain_=false;
    std::size_t index_=std::numeric_limits<std::size_t>::max();
    std::optional<Sample> sample_,next_;
    render::Scene blended_;
    render::OrbitCamera presented_;
    std::uint64_t rendered_time_=std::numeric_limits<std::uint64_t>::max();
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
        if(direction>0&&count()&&time<timeline_.time_at(0))return timeline_.time_at(0);
        if(direction>0&&i+1<count())++i;
        else if(direction<0&&i&&timeline_.time_at(i)==time)--i;
        return timeline_.time_at(i);
    }
    bool select(std::uint64_t time,bool original,render::SpringStyle style,double yaw=0,double pitch=0,double zoom=1,double dx=0,double dz=0,bool detailed=false){
        time=std::min(time,duration());
        const auto i=timeline_.index_at(time);const bool changed=i!=index_;
        if(changed){
            if(next_&&i==index_+1)sample_=std::move(next_);
            else{
                auto decoded=timeline_.sample_at(i);if(!decoded)return false;
                sample_=std::move(decoded);
            }
            next_.reset();index_=i;
        }
        if(!sample_)return false;
        // Hold the earlier scene across larger recording gaps. Never
        // extrapolate, including after the last sample.
        const bool between=i+1<count()&&time>sample_->time_us&&
            timeline_.time_at(i+1)-sample_->time_us<=2*interval_us;
        double alpha=0;
        if(between){
            if(!next_){next_=timeline_.sample_at(i+1);if(!next_)return false;}
            alpha=double(time-sample_->time_us)/double(next_->time_us-sample_->time_us);
        }
        const auto visual_time=between?time:sample_->time_us;
        if(changed||visual_time!=rendered_time_||style!=style_||detailed!=detailed_){
            if(between){
                blend_replay_scene(blended_,sample_->scene,next_->scene,alpha);
                render::scene_batches_into(batches_,blended_,style,detailed);
                presented_=blend_replay_camera(sample_->camera,next_->camera,alpha);
            }else{
                render::scene_batches_into(batches_,sample_->scene,style,detailed);
                presented_=sample_->camera;
            }
            for(const auto& bar:sample_->details.targets)render::append_target_bar(batches_,bar);
            // Old frames have no viewer or cargo geometry; never infer either.
            if(has_terrain_){
                if(sample_->roster)render::append_match_markers(batches_,ground_,*sample_->roster,sample_->viewer);
                if(sample_->cargo_marker)render::append_cargo_marker(batches_,ground_,*sample_->cargo_marker);
                if(sample_->convoy){
                    const auto& d=*sample_->convoy;
                    if(d.flags&(ConvoyDetail::route|ConvoyDetail::recovery))render::append_convoy_station(batches_,ground_);
                    for(unsigned i=0;i<3;++i)if(d.casualties[i]){
                        const auto p=*d.casualties[i];render::append_convoy_recovery(batches_,ground_,{p.x,0,p.z},d.state(i)==1);
                    }
                    for(unsigned i=0;i<3;++i)if(d.waypoints[i]){
                        const auto p=*d.waypoints[i];render::append_convoy_waypoint(batches_,ground_,{p.x,1,p.z},i+1);
                    }
                    if(d.staging)render::append_convoy_staging(batches_,ground_);
                }
                if(sample_->local&&sample_->local->marker){
                    const auto& marker=*sample_->local->marker;render::append_cargo_marker(batches_,ground_,marker);
                    if(sample_->local->kind!=LocalKind::convoy){
                        const render::Vec3 point{marker.x,ground_.sample({marker.x,0,marker.z}).height+0.07,marker.z};
                        render::append_link(batches_,point,point+render::Vec3{0,1.5,0},0.04,{0.25,0.85,0.35});
                    }
                }
                if(sample_->ai){
                    const auto& ai=*sample_->ai;
                    if(ai.marker)render::append_cargo_marker(batches_,ground_,*ai.marker);
                    if(ai.mode==6)render::append_capture_markers(batches_,ground_,net::CaptureState{ai.first_score,ai.second_score,ai.occupancy},(ai.layout==ai_layout_highland||(ai.layout==ai_layout_legacy&&play::highland_capture_layout(ground_))));
                    if(ai.mode>=8&&ai.mode<=10)render::append_race_markers(batches_,ground_,ai.mode==8?net::Competition::race:net::Competition::slalom,ai.progress);
                    if(ai.mode==11)render::append_circuit_markers(batches_,ground_,ai.progress);
                    if(ai.mode==2||ai.mode==7)render::append_offline_service_markers(batches_,ai.mode==7);
                }
            }
            rendered_time_=visual_time;style_=style;detailed_=detailed;
        }
        if(!original&&original_)free_=presented_;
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
    // Recorded synthesized sound state. Continuous levels use the latest
    // sample only while fresh. Events are crossed once in (from,time].
    // A long rendering stall discards old cues rather than bursting them.
    std::uint64_t audio_between(std::int64_t from,std::uint64_t time)const{
        using U=std::uint64_t;
        constexpr U continuous=(127ull<<8)|(((1ull<<21)-1)<<29);
        constexpr U remote=((1ull<<14)-1)<<15;
        constexpr U equipment=((1ull<<12)-1)<<50;
        if(!count()||from<-1)return 0;
        time=std::min(time,duration());
        if(from>=0&&static_cast<U>(from)>time)return 0;
        const auto last=timeline_.index_at(time);
        if(timeline_.time_at(last)>time)return 0;
        U result=time-timeline_.time_at(last)<=2*interval_us?timeline_.audio_at(last)&continuous:0;
        if(time-(from<0?0:static_cast<U>(from))>250000)return result;
        const auto first=from<0?0:timeline_.index_at(static_cast<U>(from));
        for(std::size_t k=first;k<=last;++k){
            const auto stamp=timeline_.time_at(k);
            if(from>=0&&stamp<=static_cast<U>(from))continue;
            const auto sound=timeline_.audio_at(k);
            result|=sound&255ull;
            if(sound&play::AudioFrame::remote_pulse)result=(result&~remote)|(sound&remote);
            if((sound>>50)&3ull)result=(result&~equipment)|(sound&equipment);
        }
        return result;
    }
    // Offline audio includes exact recorded timestamps and one preceding
    // state, not the live dispatch coalescing or wall-clock stall policy.
    std::vector<std::uint64_t> audio_track(std::uint64_t start,std::uint64_t end)const{
        std::vector<std::uint64_t> rows;
        if(!count()||start>=end||end>duration()||end-start>120000000)return rows;
        for(auto i=timeline_.index_at(start);i<count();++i){
            const auto time=timeline_.time_at(i);
            if(time>=end)break;
            rows.push_back(time);rows.push_back(timeline_.audio_at(i));
        }
        return rows;
    }
    const Sample* context()const{return sample_?&*sample_:nullptr;}
    const render::Batches& batches()const{return batches_;}
    const render::OrbitCamera& camera()const{return original_?presented_:free_;}
};
}
