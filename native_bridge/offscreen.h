#pragma once
#include "live_pose.h"
#include <atomic>
#include <thread>
#include <string>
namespace cv_offscreen {
class Job {
 std::thread worker_;
 std::atomic<int> state_{0}; // idle, running, complete, error
 std::string message_;
 std::vector<uint8_t> pixels_;
public:
 Job()=default;
 ~Job(){if(worker_.joinable())worker_.join();}
 Job(const Job&)=delete;
 Job& operator=(const Job&)=delete;
 bool start(const std::vector<uint8_t>& geometry,const cv_live::Frame& pose,int w,int h,const std::array<float,6>& camera);
 int state() const{return state_.load(std::memory_order_acquire);}
 std::string message() const{return state()==1?"running":message_;}
 std::vector<uint8_t> take(){if(state()!=2)return {};return std::move(pixels_);}
};
}
