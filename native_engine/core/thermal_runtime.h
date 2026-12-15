#pragma once
#include "energy_runtime.h"
namespace cv::runtime {
// Normalized game temperature (0 = ambient, 1 = shutdown threshold).
// Rates are balance parameters, not hardware temperatures or real units.
struct HeatState {double temperature{},load{},rate{};bool shutdown=false;};
class Heat {
    std::map<Id,HeatState> modules_;
    double maximum_{};
    std::size_t overheated_{};
public:
    static Heat create(const Blueprint& b){
        Heat h;
        for(const auto& p:b.parts){
            const auto* s=domain::find_spec(p.kind);if(!s)continue;
            double rate=0;
            if(s->power>0)rate=0.075;
            else if(s->generation>0)rate=0.045;
            else if(!s->actuator.empty()||s->id=="steering_pivot"||(s->equipment=="winch"||s->equipment=="gripper"))rate=0.06;
            else if(s->has(Flag::weapon))rate=0.14;
            if(rate>0)h.modules_.emplace(p.id,HeatState{0,0,rate,false});
        }
        return h;
    }
    void begin(){for(auto& [id,m]:modules_){(void)id;m.load=0;}}
    bool load(Id id,double amount){
        auto it=modules_.find(id);if(it==modules_.end()||!std::isfinite(amount)||amount<0||amount>1)return false;
        it->second.load=std::max(it->second.load,amount);return true;
    }
    double factor(Id id)const{
        auto i=modules_.find(id);if(i==modules_.end())return 1;
        const auto& m=i->second;
        if(m.shutdown)return 0;
        return std::clamp(1-2.5*std::max(0.0,m.temperature-0.8),0.5,1.0);
    }
    const std::map<Id,HeatState>& modules()const{return modules_;}
    bool tick(double dt,const std::map<Id,double>& cooling={}){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30)return false;
        for(const auto& [id,value]:cooling)if(!modules_.contains(id)||!std::isfinite(value)||value<0||value>1)return false;
        maximum_=0;overheated_=0;
        auto next=cooling.begin();
        for(auto& [id,m]:modules_){
            // Both maps are ordered; validation above guarantees subset.
            double extra=0;
            if(next!=cooling.end()&&next->first==id){extra=next->second;++next;}
            m.temperature=std::clamp(m.temperature+(m.rate*m.load-(0.025+extra)*m.temperature)*dt,0.0,1.5);
            if(m.temperature>=1)m.shutdown=true;
            else if(m.temperature<=0.55)m.shutdown=false;
            maximum_=std::max(maximum_,m.temperature);
            if(m.shutdown)++overheated_;
        }
        return true;
    }
    double maximum()const{return maximum_;}
    std::size_t overheated()const{return overheated_;}
};
}
