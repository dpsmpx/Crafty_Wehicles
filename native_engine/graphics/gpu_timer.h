#pragma once
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <array>
#include <optional>
#include <chrono>
#include <cstring>
#include <cstddef>
#include <cstdint>
namespace cv::render {
// GLES EXT_disjoint_timer_query. No glFinish and no blocking result reads.
// Calls only on the current context's owner thread.
class GpuTimer {
    using Clock=std::chrono::steady_clock;
    using Gen=void(*)(GLsizei,GLuint*);
    using Delete=void(*)(GLsizei,const GLuint*);
    using Begin=void(*)(GLenum,GLuint);
    using End=void(*)(GLenum);
    using Available=void(*)(GLuint,GLenum,GLuint*);
    using Result=void(*)(GLuint,GLenum,GLuint64*);
    static constexpr GLenum elapsed=0x88BF,disjoint=0x8FBB;
    struct Slot {GLuint id{};bool pending{},valid{};};
    std::array<Slot,6> slots_{};
    Gen gen_{};Delete del_{};Begin begin_{};End end_{};Available available_{};Result result_{};
    std::size_t read_{},write_{},pending_{};
    bool active_{},supported_{};
    std::optional<double> latest_;
    Clock::time_point sampled_{};
    std::uint64_t serial_{};
    template<class T> static T proc(const char* name){return reinterpret_cast<T>(eglGetProcAddress(name));}
    bool invalid_clock(){
        GLint value=0;glGetIntegerv(disjoint,&value);
        if(value){reset_samples();return true;}return false;
    }
public:
    bool initialize(){
        if(supported_)return true;
        GLint n=0;glGetIntegerv(GL_NUM_EXTENSIONS,&n);
        bool extension=false;
        for(GLint i=0;i<n;++i){
            auto* p=glGetStringi(GL_EXTENSIONS,static_cast<GLuint>(i));
            if(p&&std::strcmp(reinterpret_cast<const char*>(p),"GL_EXT_disjoint_timer_query")==0)extension=true;
        }
        if(!extension)return false;
        gen_=proc<Gen>("glGenQueriesEXT");del_=proc<Delete>("glDeleteQueriesEXT");
        begin_=proc<Begin>("glBeginQueryEXT");end_=proc<End>("glEndQueryEXT");
        available_=proc<Available>("glGetQueryObjectuivEXT");result_=proc<Result>("glGetQueryObjectui64vEXT");
        if(!gen_||!del_||!begin_||!end_||!available_||!result_)return false;
        std::array<GLuint,6> ids{};gen_(static_cast<GLsizei>(ids.size()),ids.data());
        bool ok=true;
        for(std::size_t i=0;i<ids.size();++i){slots_[i].id=ids[i];if(!ids[i])ok=false;}
        if(!ok||glGetError()!=GL_NO_ERROR){del_(static_cast<GLsizei>(ids.size()),ids.data());abandon();return false;}
        supported_=true;invalid_clock();return true;
    }
    bool supported()const{return supported_;}
    std::uint64_t serial()const{return serial_;}
    void reset_samples(){
        latest_.reset();sampled_={};for(auto& s:slots_)s.valid=false;
    }
    void poll(){
        if(!supported_)return;
        invalid_clock();
        while(pending_){
            auto& s=slots_[read_];
            GLuint available=0;available_(s.id,GL_QUERY_RESULT_AVAILABLE,&available);
            if(!available)break;
            GLuint64 ns=0;
            if(s.valid){
                result_(s.id,GL_QUERY_RESULT,&ns);
                if(!invalid_clock()&&ns<=3600000000000ULL){latest_=double(ns)/1e6;sampled_=Clock::now();++serial_;}
            }
            s.pending=false;s.valid=false;read_=(read_+1)%slots_.size();--pending_;
        }
    }
    bool begin(){
        if(!supported_||active_)return false;
        poll();
        if(pending_==slots_.size())return false;
        auto& s=slots_[write_];begin_(elapsed,s.id);active_=true;s.valid=true;return true;
    }
    void end(){
        if(!active_)return;
        end_(elapsed);active_=false;slots_[write_].pending=true;
        write_=(write_+1)%slots_.size();++pending_;
    }
    std::optional<double> latest()const{
        if(!latest_||Clock::now()-sampled_>std::chrono::seconds(1))return std::nullopt;
        return latest_;
    }
    void release(){
        if(active_)end();
        if(supported_){std::array<GLuint,6> ids{};for(std::size_t i=0;i<ids.size();++i)ids[i]=slots_[i].id;del_(static_cast<GLsizei>(ids.size()),ids.data());}
        abandon();
    }
    void abandon(){
        slots_={};read_=write_=pending_=0;active_=supported_=false;latest_.reset();sampled_={};
        gen_=nullptr;del_=nullptr;begin_=nullptr;end_=nullptr;available_=nullptr;result_=nullptr;
    }
};
}
