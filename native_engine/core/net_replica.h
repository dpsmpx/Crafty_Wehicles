#pragma once
#include "net_visual.h"
#include "player_id.h"
#include "physics_ids.h"
namespace cv::net {
// No client-supplied pose, damage or outcome fields exist. The client
// receives visual replicas; authoritative simulation stays on the host.
// Convert orthonormal column axes to a rotation. Use the dominant
// diagonal branch near 180 degrees to avoid division by a tiny trace.
inline Quat axes_rotation(const std::array<Vec3,3>& a){
    const double m00=a[0].x,m01=a[1].x,m02=a[2].x;
    const double m10=a[0].y,m11=a[1].y,m12=a[2].y;
    const double m20=a[0].z,m21=a[1].z,m22=a[2].z;
    const double trace=m00+m11+m22;Quat q;
    if(trace>0){
        const double k=2*std::sqrt(1+trace);
        q={k/4,(m21-m12)/k,(m02-m20)/k,(m10-m01)/k};
    }else if(m00>=m11&&m00>=m22){
        const double k=2*std::sqrt(1+m00-m11-m22);
        q={(m21-m12)/k,k/4,(m01+m10)/k,(m02+m20)/k};
    }else if(m11>=m22){
        const double k=2*std::sqrt(1+m11-m00-m22);
        q={(m02-m20)/k,(m01+m10)/k,k/4,(m12+m21)/k};
    }else{
        const double k=2*std::sqrt(1+m22-m00-m11);
        q={(m10-m01)/k,(m02+m20)/k,(m12+m21)/k,k/4};
    }
    return normalized(q).value_or(Quat{});
}
class Replica {
    std::uint64_t epoch_{};
    std::optional<Snapshot> previous_,current_;
public:
    explicit Replica(std::uint64_t epoch):epoch_(epoch){}
    bool receive(std::span<const std::uint8_t> data,bool reset_history=false,std::optional<std::uint64_t> expected_tick={}){
        auto s=decode_visual_snapshot(data);if(!s||s->epoch!=epoch_||(expected_tick&&s->tick!=*expected_tick)||(current_&&s->tick<=current_->tick))return false;
        if(reset_history)previous_.reset();else previous_=std::move(current_);current_=std::move(*s);return true;
    }
    const std::optional<Snapshot>& current()const{return current_;}
    const std::optional<Snapshot>& previous()const{return previous_;}
    std::uint64_t interval_ticks()const{return previous_&&current_?current_->tick-previous_->tick:0;}
    // Bounded visual lead from authoritative motion, never a new physics
    // state. Restrict to a stable cab; no prediction across topology gaps.
    Vec3 motion_lead(PlayerId player,PartId cab,double seconds)const{
        if(!previous_||!current_||!player||!cab||interval_ticks()==0||interval_ticks()>12||
           !std::isfinite(seconds)||seconds<=0)return {};
        const render::Instance* before=nullptr;const render::Instance* after=nullptr;
        for(const auto& i:current_->scene.instances)if(i.key.player==player&&i.key.kind==render::Kind::part&&i.key.id==cab){
            after=&i;break;
        }
        if(!after)return {};
        for(const auto& i:previous_->scene.instances)if(i.key==after->key&&i.owner==after->owner){before=&i;break;}
        if(!before||before->shape.kind!=after->shape.kind||norm(before->shape.half-after->shape.half)>0.001)return {};
        const auto displacement=after->shape.center-before->shape.center;
        if(norm(displacement)>5)return {};
        const auto velocity=displacement*(120.0/double(interval_ticks()));
        if(norm(velocity)>100)return {};
        auto lead=velocity*std::min(seconds,0.05);
        const auto distance=norm(lead);if(distance>0.75)lead=lead*(0.75/distance);
        return lead;
    }
    void scene_into(render::Scene& out,double alpha=1,unsigned blend_gap=12)const{
        if(!current_){render::clear_scene(out);return;}
        out=current_->scene;
        if(!previous_||interval_ticks()>std::min(24u,blend_gap))return;
        const double t=render::alpha_value(alpha);
        if(t>=1)return;
        // Decoders sort snapshots by stable Key. Walk both sorted
        // sequences once, without allocating a per-frame lookup tree.
        // Topology and damage still use the newest snapshot.
        render::blend_wheel_mounts(out,previous_->scene,1-t);
        const auto& old=previous_->scene.instances;
        auto p=old.begin();
        for(auto& i:out.instances){
            while(p!=old.end()&&p->key<i.key)++p;
            if(p==old.end()||!render::blendable_instance(i,*p))continue;
            const auto& prior=p->shape;
            i.shape.center=prior.center+(i.shape.center-prior.center)*t;
            i.shape.axes=render::axes(render::interpolate(axes_rotation(prior.axes),axes_rotation(i.shape.axes),t));
            if(!i.visual_id.empty()&&i.visual_id==p->visual_id){
                i.visual_axes=render::axes(render::interpolate(axes_rotation(p->visual_axes),axes_rotation(i.visual_axes),t));
                if(i.motion_level>=0&&p->motion_level>=0){
                    const auto pi=std::acos(-1.0);
                    const auto before=render::model_angle(p->motion_level);
                    const auto after=render::model_angle(i.motion_level);
                    i.motion_level=render::angle_level(std::remainder(before+std::remainder(after-before,2*pi)*t,2*pi));
                }
            }
        }
    }
    render::Scene scene(double alpha=1,unsigned blend_gap=12)const{
        render::Scene out;scene_into(out,alpha,blend_gap);return out;
    }
};
} // namespace cv::net
