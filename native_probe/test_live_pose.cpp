#include "live_pose.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <thread>
#include <atomic>

std::vector<uint8_t> load(const char* path){
 std::ifstream in(path,std::ios::binary);
 return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
int main(int argc,char**argv){
 assert(argc==3);
 const auto bytes=load(argv[1]),replay=load(argv[2]);
 std::vector<cv_motion::Palette> expected;
 assert(cv_replay::decode(replay,expected));
 assert(bytes.size()==expected.size()*cv_live::packetBytes);
 cv_live::Mailbox box;
 cv_live::Frame frame;
 assert(box.begin(1)&&!box.read(frame));
 for(size_t i=0;i<expected.size();i++){
  const auto*p=bytes.data()+i*cv_live::packetBytes;
  assert(box.submit(p,cv_live::packetBytes)&&box.read(frame));
  assert(frame.sequence==i&&frame.generation==1&&frame.poses==expected[i]);
  assert(frame.received.time_since_epoch().count()>0&&frame.received<=std::chrono::steady_clock::now());
  assert(!box.submit(p,cv_live::packetBytes));
 }
 assert(!box.submit(bytes.data(),cv_live::packetBytes-1));
 assert(box.read(frame)&&frame.sequence==expected.size()-1);
 assert(box.begin(2)&&!box.read(frame)&&!box.submit(bytes.data(),cv_live::packetBytes));
 assert(!box.begin(1)&&!box.begin(2));
 auto next=std::vector<uint8_t>(bytes.begin(),bytes.begin()+cv_live::packetBytes);
 next[4]=2;assert(box.submit(next.data(),next.size())&&box.read(frame)&&frame.generation==2&&frame.sequence==0);
 assert(!box.submit(bytes.data(),cv_live::packetBytes));
 // Concurrent producer and consumer over a separate mailbox.
 cv_live::Mailbox concurrent;
 assert(concurrent.begin(1));
 std::atomic<bool> done{false};
 std::thread producer([&]{
  for(size_t i=0;i<expected.size();i++)assert(concurrent.submit(bytes.data()+i*cv_live::packetBytes,cv_live::packetBytes));
  done=true;
 });
 uint32_t last=0;
 do{
  if(concurrent.read(frame)){
   assert(frame.sequence>=last&&frame.sequence<expected.size());
   assert(frame.poses==expected[frame.sequence]);
   last=frame.sequence;
  }
 }while(!done);
 producer.join();
 assert(concurrent.read(frame)&&frame.sequence==expected.size()-1);
 std::cout<<"Godot CVL1 bridge: "<<expected.size()<<" exact replay frames; stale, truncated, reset and concurrent handoff passed\n";
}
