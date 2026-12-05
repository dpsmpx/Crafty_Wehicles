#pragma once
#include "live_pose.h"
#include "gpu_ring.h"
#include <condition_variable>
#include <thread>
#include <string>
namespace cv_offscreen {
// All GLES objects belong to one worker and survive successive requests.
// The producer never calls GL. At most one command and one result exist.
class Job {
 struct Request {
  cv_live::Frame pose;
  int w=0,h=0,frames=1;
  std::array<float,6> camera{};
  uintptr_t shareDisplay=0,shareContext=0;
  bool stream=false;
 };
 std::thread worker_;
 mutable std::mutex mutex_;
 std::condition_variable wake_;
 Ring ring_;
 bool streaming_=false,cameraDirty_=false;
 cv_live::Frame cameraPose_;
 std::array<float,6> camera_{};
 uint32_t texture_=0;
 int state_=0; // idle, running, complete, error
 bool stopping_=false,pending_=false;
 Request request_;
 std::string message_;
 std::vector<uint8_t> pixels_;
 void run(std::vector<uint8_t> geometry,cv_live::Mailbox* source);
public:
 Job()=default;
 ~Job(){stop();}
 Job(const Job&)=delete;
 Job& operator=(const Job&)=delete;
 void stop();
 bool start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera,cv_live::Mailbox* source=nullptr,int frames=1,uintptr_t shareDisplay=0,uintptr_t shareContext=0,bool stream=false);
 bool update_camera(const cv_live::Frame& pose,const std::array<float,6>& camera);
 GLuint acquire_stream_texture(){return ring_.acquire_read();}
 std::array<uint64_t,5> stream_stats(){return ring_.stats();}
 uint32_t texture() const{std::lock_guard<std::mutex> lock(mutex_);return state_==2?texture_:0;}
 void release_texture(){std::lock_guard<std::mutex> lock(mutex_);texture_=0;}
 int state() const{std::lock_guard<std::mutex> lock(mutex_);return state_;}
 std::string message() const{std::lock_guard<std::mutex> lock(mutex_);return state_==1?"running":message_;}
 std::vector<uint8_t> take(){std::lock_guard<std::mutex> lock(mutex_);if(state_!=2)return {};return std::move(pixels_);}
};
}
