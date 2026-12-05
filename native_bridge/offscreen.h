#pragma once
#include "live_pose.h"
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
 };
 std::thread worker_;
 mutable std::mutex mutex_;
 std::condition_variable wake_;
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
 bool start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera,cv_live::Mailbox* source=nullptr,int frames=1);
 int state() const{std::lock_guard<std::mutex> lock(mutex_);return state_;}
 std::string message() const{std::lock_guard<std::mutex> lock(mutex_);return state_==1?"running":message_;}
 std::vector<uint8_t> take(){std::lock_guard<std::mutex> lock(mutex_);if(state_!=2)return {};return std::move(pixels_);}
};
}
