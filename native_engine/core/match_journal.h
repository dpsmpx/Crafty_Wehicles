#pragma once
#include "match_history.h"
#include <filesystem>
#include <fstream>
namespace cv::net {
// Append-only bounded segments, oldest first. Never truncate or automatically
// delete results. Single owner/writer; administrator must use a private path.
class MatchJournal {
    std::filesystem::path base_;
    std::ofstream out_;
    std::uintmax_t limit_{},size_{},total_{};
    unsigned index_{};
    bool enabled_{},failed_{};
    bool inspect(unsigned index,std::uintmax_t& size,bool& exists)const{
        const auto path=segment(base_,index);
        std::error_code ec;
        const auto status=std::filesystem::symlink_status(path,ec);
        if(ec&&ec!=std::errc::no_such_file_or_directory)return false;
        exists=std::filesystem::exists(status);size=0;
        if(!exists)return true;
        if(!std::filesystem::is_regular_file(status))return false;
        size=std::filesystem::file_size(path,ec);
        if(ec||size>limit_)return false;
        if(size){
            std::ifstream in(path,std::ios::binary);
            if(!in)return false;
            in.seekg(-1,std::ios::end);
            if(in.get()!='\n')return false;
        }
        return true;
    }
    bool open_current(){
        out_.open(segment(base_,index_),std::ios::binary|std::ios::app);
        return bool(out_);
    }
public:
    static constexpr unsigned segments=4;
    static constexpr std::uintmax_t segment_limit=1024u*1024u;
    static std::filesystem::path segment(const std::filesystem::path& base,unsigned index){
        auto path=base;if(index)path+=("."+std::to_string(index));return path;
    }
    bool open(const std::filesystem::path& path,std::uintmax_t limit=segment_limit){
        if(enabled_||path.empty()||!limit||limit>segment_limit)return false;
        base_=path;limit_=limit;bool gap=false;
        for(unsigned i=0;i<segments;++i){
            std::uintmax_t bytes=0;bool exists=false;
            if(!inspect(i,bytes,exists))return false;
            if(!exists){gap=true;continue;}
            if(gap)return false; // Preserve inconsistent archives for manual recovery.
            index_=i;size_=bytes;total_+=bytes;
        }
        enabled_=open_current();return enabled_;
    }
    bool enabled()const{return enabled_;}
    bool failed()const{return failed_;}
    std::uintmax_t bytes()const{return total_;}
    unsigned segment_count()const{return enabled_?index_+1:0;}
    bool append(const Roster& record){
        if(!enabled_||failed_||!valid_history(record.epoch,{record}))return false;
        const auto line=history_json(record)+'\n';
        if(line.size()>limit_){failed_=true;return false;}
        if(line.size()>limit_-size_){
            if(index_+1>=segments){failed_=true;return false;}
            out_.close();
            if(out_.fail()){failed_=true;return false;}
            ++index_;size_=0;
            bool exists=false;std::uintmax_t bytes=0;
            if(!inspect(index_,bytes,exists)||exists||!open_current()){failed_=true;return false;}
        }
        out_.write(line.data(),static_cast<std::streamsize>(line.size()));out_.flush();
        if(!out_){failed_=true;return false;}
        size_+=line.size();total_+=line.size();return true;
    }
};
}
