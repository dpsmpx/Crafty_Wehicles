#pragma once
#include <deque>
#include <string>
#include <mutex>
#include <cstddef>
namespace cv::diagnostics {
// Owned bounded journal. Rendering never writes to disk. UI may copy a
// snapshot while rendering continues. Retain the newest complete records.
class Journal {
    mutable std::mutex mutex_;
    std::deque<std::string> lines_;
    std::size_t bytes_{};
    std::size_t limit_;
    std::size_t omitted_{};
public:
    explicit Journal(std::size_t limit=256*1024):limit_(limit?limit:1){}
    void append(std::string s){
        std::lock_guard lock(mutex_);
        if(s.size()>=limit_){++omitted_;return;}
        s+='\n';
        while(!lines_.empty()&&bytes_+s.size()>limit_){bytes_-=lines_.front().size();lines_.pop_front();++omitted_;}
        bytes_+=s.size();lines_.push_back(std::move(s));
    }
    std::string snapshot()const{
        std::lock_guard lock(mutex_);
        std::string out="CVNative journal | omitted="+std::to_string(omitted_)+"\n";
        out.reserve(out.size()+bytes_);
        for(const auto& s:lines_)out+=s;
        return out;
    }
    std::size_t bytes()const{std::lock_guard lock(mutex_);return bytes_;}
};
inline bool valid_fps_cap(int cap){return cap==0||cap==30||cap==60||cap==90||cap==120||cap==144;}
}
