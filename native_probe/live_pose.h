#pragma once
#include "replay.h"
#include <mutex>
#include <chrono>

namespace cv_live {
constexpr size_t packetBytes=16+sizeof(cv_motion::Palette);
struct Frame {
 uint32_t generation=0,sequence=0;
 cv_motion::Palette poses{};
 std::chrono::steady_clock::time_point received{};
};
inline bool decode(const uint8_t* bytes,size_t size,Frame& out){
 if(!bytes||size!=packetBytes||std::memcmp(bytes,"CVL1",4)||cv_replay::read32(bytes+12)!=cv_motion::objectCount)return false;
 Frame next;
 next.generation=cv_replay::read32(bytes+4);
 next.sequence=cv_replay::read32(bytes+8);
 if(!next.generation)return false;
 std::memcpy(next.poses.data(),bytes+16,sizeof(next.poses));
 if(next.poses[0]!=cv_motion::identity())return false;
 for(const auto&m:next.poses)if(!cv_replay::rigid(m))return false;
 out=next;return true;
}
// Fixed-size latest-frame mailbox for a physics producer and render consumer.
// No frame queue growth; an explicit scene generation switch invalidates old poses.
class Mailbox {
 std::mutex mutex_;
 uint32_t generation_=0;
 bool ready_=false;
 Frame latest_;
public:
 bool begin(uint32_t generation){
  std::lock_guard<std::mutex> lock(mutex_);
  if(!generation||generation<=generation_)return false;
  generation_=generation;ready_=false;return true;
 }
 bool submit(const uint8_t* bytes,size_t size){
  Frame next;
  if(!decode(bytes,size,next))return false;
  std::lock_guard<std::mutex> lock(mutex_);
  if(next.generation!=generation_||(ready_&&next.sequence<=latest_.sequence))return false;
  next.received=std::chrono::steady_clock::now();
  latest_=next;ready_=true;return true;
 }
 bool read(Frame& out){
  std::lock_guard<std::mutex> lock(mutex_);
  if(!ready_)return false;
  out=latest_;return true;
 }
};
}
