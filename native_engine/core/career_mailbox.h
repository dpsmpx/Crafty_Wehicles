#pragma once
#include <array>
#include <deque>
#include <cstdint>
#include <string>
#include <string_view>
#include <charconv>
#include <system_error>

namespace cv::career {
// GL-owner mailbox. Current-run slots are retained for manual viewing even
// after their pending events have been acknowledged by durable storage.
class ResultMailbox {
    struct Event {
        std::uint64_t id{};
        std::string kind,row;
        std::string encode()const{return std::to_string(id)+"\t"+kind+"\t"+row;}
    };
    std::array<Event,4> current_{};
    std::deque<Event> pending_;
    std::uint64_t next_=1;
    static int slot(std::string_view kind,std::string_view row){
        if(kind=="LESSON")return 0;
        if(kind=="MATCH")return 1;
        if(kind=="OBJECTIVE")return row.starts_with("TRAINING\t")?3:2;
        return -1;
    }
public:
    bool backpressure()const{return pending_.size()>=120;}
    void new_run(){current_={};}
    bool captured(unsigned slot)const{return slot<current_.size()&&current_[slot].id!=0;}
    std::string observe(std::string_view raw){
        const auto split=raw.find('\n');if(split==std::string_view::npos)return {};
        const auto head=raw.substr(0,split),row=raw.substr(split+1);
        const std::string_view kind=head=="LESSON COMPLETE"?"LESSON":head=="MATCH RESULT"?"MATCH":head=="CAREER RECORD"?"OBJECTIVE":"";
        const int i=slot(kind,row);
        if(i<0||row.empty()||row.size()>240||row.find('\n')!=std::string_view::npos)return {};
        auto& current=current_[static_cast<unsigned>(i)];
        if(!current.id){
            // The caller stops further run transitions before this limit;
            // the four slots of the current run always have space.
            if(pending_.size()>=128||next_==UINT64_MAX)return {};
            current={next_++,std::string(kind),std::string(row)};pending_.push_back(current);
        }
        // Terminal result is immutable; never turn a second payload into
        // another award for the same slot.
        return "RUN_RESULT1\n"+current.encode();
    }
    std::string pending()const{
        if(pending_.empty())return {};
        std::string out="RUN_RESULTS1\n";
        for(const auto& item:pending_)out+=item.encode()+"\n";
        return out;
    }
    bool ack(std::string_view raw){
        std::uint64_t id=0;const auto res=std::from_chars(raw.data(),raw.data()+raw.size(),id);
        if(res.ec!=std::errc{}||res.ptr!=raw.data()+raw.size()||id==0||id>=next_)return false;
        while(!pending_.empty()&&pending_.front().id<=id)pending_.pop_front();
        return true;
    }
};
}
