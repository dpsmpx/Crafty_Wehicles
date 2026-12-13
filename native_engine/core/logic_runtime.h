#pragma once
#include "energy_runtime.h"
namespace cv::runtime {
inline double signal(double value){return std::isfinite(value)?std::clamp(value,0.0,1.0):0.0;}
struct SignalResult{double value{},state{};};
inline SignalResult evaluate(std::string_view op,double a,double b,double threshold,double previous){
    a=signal(a);b=signal(b);threshold=signal(threshold);previous=signal(previous);
    const bool x=a>=0.5,y=b>=0.5;
    if(op=="and")return {double(x&&y),previous};
    if(op=="or")return {double(x||y),previous};
    if(op=="not")return {double(!x),previous};
    if(op=="xor")return {double(x!=y),previous};
    if(op=="nand")return {double(!(x&&y)),previous};
    if(op=="nor")return {double(!(x||y)),previous};
    if(op=="compare")return {double(a>=threshold),previous};
    if(op=="add")return {std::min(1.0,a+b),previous};
    if(op=="subtract")return {std::max(0.0,a-b),previous};
    if(op=="multiply")return {a*b,previous};
    if(op=="min")return {std::min(a,b),previous};
    if(op=="max")return {std::max(a,b),previous};
    if(op=="constant")return {threshold,previous};
    if(op=="latch"){const double s=y?0.0:(x?1.0:previous);return {s,s};}
    if(op=="edge")return {double(x&&previous<0.5),double(x)};
    return {0,previous};
}
struct LogicNode{
    Id id{};const Spec* spec{};
    unsigned a{},b{},out{};
    double threshold=0.5,age=0,state=0;
    bool energized=false;
    double actuator_range=1;
    bool bipolar=false;
};
struct DriveCommand{double throttle{};bool brake{};};
// Sensor values supplied by the future physics adapter are normalized [0,1].
// Charge is sampled directly from the actual electrical component.
using SensorFrame=std::map<Id,double>;
class Logic {
    std::vector<LogicNode> nodes_;
    // Immutable indices after creation; safe across value copies.
    std::vector<std::size_t> relays_,cabs_;
    const LogicNode* node(Id id)const{
        const auto it=std::lower_bound(nodes_.begin(),nodes_.end(),id,
            [](const LogicNode& n,Id key){return n.id<key;});
        return it!=nodes_.end()&&it->id==id?&*it:nullptr;
    }
    std::array<double,17> channels_{},manual_{};
    bool enabled_=true,drive_enabled_=false;
public:
    static std::optional<Logic> create(const Blueprint& input){
        Blueprint b;if(domain::replace(b,input)!=domain::Fault::none)return std::nullopt;
        Logic r;
        for(const auto& part:b.parts){
            if(!part.settings.contains("logic"))continue;
            LogicNode n;
            n.id=part.id;n.spec=domain::find_spec(part.kind);
            n.a=static_cast<unsigned>(number(part.settings,"logic","a",0));
            n.b=static_cast<unsigned>(number(part.settings,"logic","b",0));
            n.out=static_cast<unsigned>(number(part.settings,"logic","out",0));
            n.threshold=number(part.settings,"logic","threshold",0.5);
            n.actuator_range=n.spec->actuator_range*number(part.settings,"actuator_config","range",100)/100;
            n.bipolar=boolean(part.settings,"actuator_config","bipolar",false);
            if(n.spec->id=="switch")r.relays_.push_back(r.nodes_.size());
            if(n.spec->id=="cab")r.cabs_.push_back(r.nodes_.size());
            r.nodes_.push_back(n);
        }
        return r;
    }
    void set_enabled(bool enabled){enabled_=enabled;if(!enabled){channels_.fill(0);for(auto& n:nodes_){n.energized=false;n.age=0;n.state=0;}}}
    void set_drive_enabled(bool enabled){drive_enabled_=enabled;}
    bool enabled()const{return enabled_;}
    bool drive_enabled()const{return drive_enabled_;}
    double manual(unsigned channel)const{return channel>0&&channel<manual_.size()?manual_[channel]:0;}
    double read(unsigned channel)const{return channel>0&&channel<channels_.size()?channels_[channel]:0;}
    bool set_manual(unsigned channel,double value){
        if(channel==0||channel>=manual_.size()||!std::isfinite(value)||value<0||value>1)return false;
        manual_[channel]=value;return true;
    }
    bool toggle_manual(unsigned channel){
        if(channel==0||channel>=manual_.size())return false;
        manual_[channel]=manual_[channel]>=0.5?0:1;return true;
    }
    // Relay contacts are evaluated before Energy::begin, using old channels.
    bool apply_relays(Energy& e)const{
        if(e.in_tick())return false;
        for(auto i:relays_){
            const auto& n=nodes_[i];
            if(e.alive(n.id)&&!e.set_relay(n.id,enabled_&&n.a>0?std::optional<bool>(read(n.a)>=0.5):std::nullopt))return false;
        }
        return true;
    }
    bool tick(Energy& e,const SensorFrame& sensors={}){
        if(!e.in_tick())return false;
        const double dt=e.step_seconds();
        std::array<double,17> next{};
        for(auto& n:nodes_){
            const auto op=n.spec->logic;
            if(!enabled_||op.empty()||n.out==0||!e.alive(n.id)||e.consume(n.id,n.spec->draw*dt)<0.99){
                n.energized=false;n.age=0;n.state=0;continue;
            }
            const double a=read(n.a),b=read(n.b);
            double value=0;
            if(op=="input")value=manual_[n.a];
            else if(op=="charge")value=e.circuit_storage_ratio(n.id);
            else if(op=="distance"||op=="speed"||op=="tilt"||op=="position"){
                auto s=sensors.find(n.id);if(s!=sensors.end())value=signal(s->second);
            }else if(op=="timer"){
                const double limit=std::max(0.1,n.threshold*10);
                n.age=a>=0.5?std::min(limit,n.age+dt):0;
                value=double(n.age+1e-12>=limit);
            }else{
                const double prior=n.energized?n.state:(op=="edge"?a:0);
                auto result=evaluate(op,a,b,n.threshold,prior);
                n.state=result.state;value=result.value;
            }
            n.energized=true;
            next[n.out]=std::max(next[n.out],signal(value));
        }
        channels_=next;return true;
    }
    std::optional<double> actuator_target(Id id,const Energy& e)const{
        if(!enabled_||!e.alive(id))return std::nullopt;
        if(const auto* n=node(id);n&&!n->spec->actuator.empty()&&n->a>0)
            return n->actuator_range*(n->bipolar?2*read(n->a)-1:read(n->a));
        return std::nullopt;
    }
    bool lamp_enabled(Id id)const{
        if(!enabled_)return true;
        if(const auto* n=node(id);n&&n->spec->id=="lamp")return n->a==0||read(n->a)>=0.5;
        return true;
    }
    DriveCommand drive_command(double throttle,bool brake,const Energy& e)const{
        throttle=std::isfinite(throttle)?std::clamp(throttle,-1.0,1.0):0;
        if(enabled_)for(auto i:cabs_){
            const auto& n=nodes_[i];if(!e.alive(n.id))continue;
            if(n.b>0&&read(n.b)>=0.5)brake=true;
            if(drive_enabled_&&n.a>0&&std::abs(throttle)<0.01&&!brake)throttle=read(n.a);
        }
        return {brake?0:throttle,brake};
    }
};
} // namespace cv::runtime
