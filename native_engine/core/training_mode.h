#pragma once
#include "map_definition.h"
namespace cv::play {
using namespace cv::physics;
struct TargetState {double health{},maximum{};unsigned points{};};
enum class TrainingResult {running,complete,timeout,failed};
class Training {
    std::map<BodyId,TargetState> targets_;
    std::uint64_t attempts_{},hits_{},score_{};
    double elapsed_{},limit_{};
    TrainingResult result_=TrainingResult::running;
public:
    explicit Training(const maps::Definition& map):limit_(map.time_limit){
        for(const auto& t:map.targets)targets_.emplace(t.body,TargetState{t.health,t.health,t.points});
    }
    const auto& targets()const{return targets_;}
    std::uint64_t attempts()const{return attempts_;}
    std::uint64_t hits()const{return hits_;}
    std::uint64_t score()const{return score_;}
    std::size_t completed()const{return static_cast<std::size_t>(std::count_if(targets_.begin(),targets_.end(),[](const auto& t){return t.second.health<=0;}));}
    double elapsed()const{return elapsed_;}
    double limit()const{return limit_;}
    TrainingResult result()const{return result_;}
    double accuracy()const{return attempts_?double(hits_)/double(attempts_):0;}
    void tick(double dt,bool operational,const std::vector<PulseTrace>& events){
        if(result_!=TrainingResult::running||targets_.empty()||!std::isfinite(dt)||dt<=0||dt>1.0/30)return;
        elapsed_+=dt;
        if(!operational){result_=TrainingResult::failed;return;}
        if(limit_>0&&elapsed_>limit_){result_=TrainingResult::timeout;return;}
        for(const auto& p:events){
            ++attempts_;
            auto it=targets_.find(p.target);
            if(!p.blocked||it==targets_.end()||it->second.health<=0||!std::isfinite(p.damage)||p.damage<=0)continue;
            ++hits_;
            auto& target=it->second;
            target.health=std::max(0.0,target.health-p.damage);
            if(target.health==0)score_+=target.points;
        }
        if(completed()==targets_.size())result_=TrainingResult::complete;
    }
    std::optional<std::string> career_record()const{
        if(targets_.empty()||result_==TrainingResult::running||!std::isfinite(elapsed_)||elapsed_<0||elapsed_>86400)return std::nullopt;
        const char* outcome=result_==TrainingResult::complete?"SUCCESS":result_==TrainingResult::timeout?"TIMEOUT":"FAILED";
        return std::string("TRAINING\t")+outcome+"\t"+std::to_string(std::llround(elapsed_*120))+"\t0\t"+
            std::to_string(completed())+"\t"+std::to_string(targets_.size())+"\t"+std::to_string(score_);
    }
    const char* status()const{
        switch(result_){
            case TrainingResult::complete:return "complete";
            case TrainingResult::timeout:return "timeout";
            case TrainingResult::failed:return "failed";
            default:return "running";
        }
    }
};
}
