#pragma once
#include "net_protocol.h"
#include <deque>
namespace cv::net {
inline constexpr std::size_t max_frame=max_snapshot+32;
inline constexpr std::size_t max_pending=2*max_frame+8;
// Bounded incremental TCP framing; little-endian uint32 length.
class FrameReader {
    Bytes buffer_;
    std::size_t offset_{};
    bool failed_{};
    std::uint32_t length()const{
        std::uint32_t n=0;for(unsigned i=0;i<4;++i)n|=std::uint32_t(buffer_[offset_+i])<<(8*i);return n;
    }
    void compact(){
        if(offset_){buffer_.erase(buffer_.begin(),buffer_.begin()+static_cast<std::ptrdiff_t>(offset_));offset_=0;}
    }
    bool check_header(){
        if(buffer_.size()-offset_>=4&&(length()==0||length()>max_frame))failed_=true;
        return !failed_;
    }
public:
    bool failed()const{return failed_;}
    bool feed(std::span<const std::uint8_t> data){
        if(failed_)return false;
        compact();
        if(data.size()>max_pending-buffer_.size()){failed_=true;return false;}
        buffer_.insert(buffer_.end(),data.begin(),data.end());
        return check_header();
    }
    std::optional<Bytes> pop(){
        if(failed_||buffer_.size()-offset_<4)return std::nullopt;
        if(!check_header())return std::nullopt;
        const auto n=length();
        if(buffer_.size()-offset_-4<n)return std::nullopt;
        const auto start=buffer_.begin()+static_cast<std::ptrdiff_t>(offset_+4);
        Bytes out(start,start+static_cast<std::ptrdiff_t>(n));offset_+=4+n;
        if(offset_==buffer_.size()){buffer_.clear();offset_=0;}
        else check_header();
        return out;
    }
};
class FrameWriter {
    std::deque<Bytes> queue_;
    std::size_t offset_{},bytes_{};
public:
    std::size_t pending()const{return bytes_;}
    bool push(std::span<const std::uint8_t> data){
        if(data.empty()||data.size()>max_frame||data.size()+4>max_pending-bytes_)return false;
        Bytes frame;frame.reserve(data.size()+4);
        const auto n=static_cast<std::uint32_t>(data.size());
        for(unsigned i=0;i<4;++i)frame.push_back(static_cast<std::uint8_t>(n>>(8*i)));
        frame.insert(frame.end(),data.begin(),data.end());
        bytes_+=frame.size();queue_.push_back(std::move(frame));return true;
    }
    std::span<const std::uint8_t> front()const{
        if(queue_.empty())return {};
        return std::span<const std::uint8_t>(queue_.front()).subspan(offset_);
    }
    bool consume(std::size_t n){
        if(n>front().size())return false;
        offset_+=n;bytes_-=n;
        if(!queue_.empty()&&offset_==queue_.front().size()){queue_.pop_front();offset_=0;}
        return true;
    }
};
}
