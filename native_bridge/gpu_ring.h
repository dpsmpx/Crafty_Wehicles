#pragma once
#include <GLES3/gl3.h>
#include <array>
#include <mutex>
#include <cstdint>
namespace cv_offscreen {
// Producer and consumer contexts belong to the same share group.
// Every transition is serialized. GL fences are polled, never waited on
// synchronously during normal presentation.
class Ring {
 enum State { Free, Writing, Ready, Reading, Retired };
 struct Slot {GLuint id=0;GLsync fence=nullptr;State state=Free;uint64_t serial=0;};
 std::array<Slot,3> slots_{};
 std::mutex mutex_;
 uint64_t published_=0,presented_=0,dropped_=0,acquired_=0,blocked_=0;
 static bool done(GLsync fence){
  if(!fence)return true;
  const auto r=glClientWaitSync(fence,0,0);
  return r==GL_ALREADY_SIGNALED||r==GL_CONDITION_SATISFIED;
 }
 static void clear_fence(Slot& s){if(s.fence){glDeleteSync(s.fence);s.fence=nullptr;}}
public:
 void initialize(const std::array<GLuint,3>& ids){
  std::lock_guard<std::mutex> l(mutex_);
  for(size_t i=0;i<ids.size();i++)slots_[i]={ids[i],nullptr,Free,0};
  published_=presented_=dropped_=acquired_=blocked_=0;
 }
 GLuint acquire_write(){
  std::lock_guard<std::mutex> l(mutex_);
  for(auto& s:slots_)if(s.state==Retired&&done(s.fence)){clear_fence(s);s.state=Free;}
  Slot* chosen=nullptr;
  for(auto& s:slots_)if(s.id&&s.state==Free){chosen=&s;break;}
  // Recycle a completed but never acquired frame. Never recycle Reading.
  if(!chosen)for(auto& s:slots_)if(s.state==Ready&&done(s.fence)&&(!chosen||s.serial<chosen->serial))chosen=&s;
  if(!chosen){blocked_++;return 0;}
  if(chosen->state==Ready)dropped_++;
  clear_fence(*chosen);chosen->state=Writing;return chosen->id;
 }
 bool publish(GLuint id){
  std::lock_guard<std::mutex> l(mutex_);
  for(auto& s:slots_)if(s.id==id&&s.state==Writing){
   s.fence=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
   if(!s.fence)return false;
   glFlush();s.serial=++published_;s.state=Ready;return true;
  }
  return false;
 }
 // Called between Godot draws. Retire the old texture only after all
 // previous consumer commands are fenced; select newest completed frame.
 GLuint acquire_read(){
  std::lock_guard<std::mutex> l(mutex_);
  Slot* next=nullptr;Slot* old=nullptr;
  for(auto& s:slots_){
   if(s.state==Reading)old=&s;
   if(s.state==Ready&&done(s.fence)&&s.serial>presented_&&(!next||s.serial>next->serial))next=&s;
  }
  if(!next)return 0;
  if(old){
   old->fence=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
   if(!old->fence)return 0;
   glFlush();old->state=Retired;
  }
  clear_fence(*next);next->state=Reading;presented_=next->serial;acquired_++;
  // Older queued images will never be shown.
  for(auto& s:slots_)if(s.state==Ready&&s.serial<presented_&&done(s.fence)){clear_fence(s);s.state=Free;dropped_++;}
  return next->id;
 }
 // Last presented serial is NOT the number of acquired frames.
 std::array<uint64_t,5> stats(){std::lock_guard<std::mutex> l(mutex_);return {published_,presented_,dropped_,acquired_,blocked_};}
 // Host has detached and finished consumer commands before owner stops.
 void reset(){std::lock_guard<std::mutex> l(mutex_);for(auto& s:slots_){clear_fence(s);s={};}}
};
}
