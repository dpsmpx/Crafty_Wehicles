#pragma once
#include "net_wire.h"
#include <algorithm>
#include <array>
#include <deque>
namespace cv::net {
inline constexpr std::size_t max_frame=max_snapshot+32;
inline constexpr std::size_t max_pending=2*max_frame+8;
inline constexpr std::size_t max_queue_entries=1024,max_group_frames=64;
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
    void release(){Bytes{}.swap(buffer_);offset_=0;failed_=false;}
    std::size_t available()const{return max_pending-(buffer_.size()-offset_);}
    bool feed(std::span<const std::uint8_t> data){
        if(failed_)return false;
        if(data.size()>available()){failed_=true;return false;}
        // Keep consumed prefix until useful to compact; avoid moving live
        // bytes for every fragmented TCP/TLS record.
        if(offset_&&(data.size()>max_pending-buffer_.size()||(offset_>=4096&&offset_>=buffer_.size()/2)))compact();
        if(data.size()>max_pending-buffer_.size()){failed_=true;return false;}
        const auto required=buffer_.size()+data.size();
        if(required>buffer_.capacity()){
            // Bound requested allocator growth as well as logical size.
            // Geometric growth still amortizes fragmented input.
            buffer_.reserve(std::max(required,std::min(max_pending,std::max(std::size_t(4096),buffer_.capacity()*2))));
        }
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
// Replaceable entries are complete groups of frames. A partially sent
// entry must finish; unsent entries of the same class may be superseded.
// Reliable messages are never removed or reordered relative to one another.
enum class QueueClass {reliable,snapshot,input};
class FrameWriter {
    struct Entry {Bytes bytes;QueueClass kind;};
    std::deque<Entry> queue_;
    // One retired, replaceable packet buffer per writer. Do not retain
    // reliable messages or very large snapshots in this allocation cache.
    static constexpr std::size_t recycle_limit=64*1024;
    Bytes recycled_;
    std::size_t offset_{},bytes_{},peak_{};
    std::uint64_t replaced_{},sent_{},reused_{};
    void retire(Entry& entry){
        if(entry.kind!=QueueClass::reliable&&entry.bytes.capacity()<=recycle_limit&&
           entry.bytes.capacity()>recycled_.capacity()){
            entry.bytes.clear();recycled_.swap(entry.bytes);
        }
    }
    bool enqueue(std::span<const std::span<const std::uint8_t>> frames,QueueClass kind){
        if(frames.empty()||frames.size()>max_group_frames)return false;
        std::size_t size=0;
        for(auto data:frames){
            if(data.empty()||data.size()>max_frame||data.size()+4>max_pending-size)return false;
            size+=data.size()+4;
        }
        // Invariant: at most one unsent group per replaceable class;
        // the front may additionally contain a partially consumed group.
        std::optional<std::size_t> replace;
        if(kind!=QueueClass::reliable){
            for(std::size_t i=queue_.size();i>0;--i){
                const auto index=i-1;
                if(queue_[index].kind==kind&&(index!=0||offset_==0)){replace=index;break;}
            }
        }
        const auto reclaim=replace?queue_[*replace].bytes.size():0;
        if(size>max_pending-(bytes_-reclaim)||queue_.size()-(replace?1u:0u)>=max_queue_entries)return false;
        Bytes entry;
        if(kind!=QueueClass::reliable&&size<=recycled_.capacity()){
            entry.swap(recycled_);++reused_;
        }
        entry.reserve(size);
        for(auto data:frames){
            const auto n=static_cast<std::uint32_t>(data.size());
            for(unsigned i=0;i<4;++i)entry.push_back(static_cast<std::uint8_t>(n>>(8*i)));
            entry.insert(entry.end(),data.begin(),data.end());
        }
        // Append at the tail: replacing an input in place could move its
        // new sequence ahead of an older reliable equipment request.
        // Assemble before erasing: callers may pass a span into front().
        // Append before removing old state so allocation failure cannot
        // discard an already queued entry.
        queue_.push_back({std::move(entry),kind});
        if(replace){
            auto& old=queue_[*replace];bytes_-=old.bytes.size();retire(old);
            queue_.erase(queue_.begin()+static_cast<std::ptrdiff_t>(*replace));++replaced_;
        }
        bytes_+=size;peak_=std::max(peak_,bytes_);return true;
    }
public:
    std::size_t pending()const{return bytes_;}
    void release(){std::deque<Entry>{}.swap(queue_);Bytes{}.swap(recycled_);offset_=bytes_=0;}
    std::size_t peak()const{return peak_;}
    std::uint64_t replaced()const{return replaced_;}
    std::uint64_t sent()const{return sent_;}
    std::uint64_t reused_buffers()const{return reused_;}
    bool push(std::span<const std::uint8_t> data,QueueClass kind=QueueClass::reliable){
        const std::array<std::span<const std::uint8_t>,1> frames{data};
        return enqueue(frames,kind);
    }
    bool group(std::span<const std::span<const std::uint8_t>> frames,QueueClass kind){
        return enqueue(frames,kind);
    }
    std::span<const std::uint8_t> front()const{
        if(queue_.empty())return {};
        return std::span<const std::uint8_t>(queue_.front().bytes).subspan(offset_);
    }
    bool consume(std::size_t n){
        if(n>front().size())return false;
        offset_+=n;bytes_-=n;sent_+=n;
        if(!queue_.empty()&&offset_==queue_.front().bytes.size()){retire(queue_.front());queue_.pop_front();offset_=0;}
        return true;
    }
};
}
