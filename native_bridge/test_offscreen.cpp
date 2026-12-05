#include "offscreen.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>
#include <thread>
std::vector<uint8_t> load(const char* path){
 std::ifstream in(path,std::ios::binary);
 return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
void await_frame(cv_offscreen::Job& job,int w,int h,const char* expected){
 auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(60);
 while(job.state()==1&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(10));
 std::cout<<job.message()<<std::endl;
 assert(job.state()==2);
 assert(job.message().find(expected)!=std::string::npos);
 auto pixels=job.take();assert(pixels.size()==size_t(w)*h*4);
 assert(job.take().empty());
 // At least one pixel differs from the clear color / first pixel.
 bool varied=false;
 for(size_t i=4;i<pixels.size();i+=4)if(std::memcmp(pixels.data(),pixels.data()+i,3)!=0){varied=true;break;}
 assert(varied);
}
int main(int argc,char**argv){
 assert(argc==3);
 auto geometry=load(argv[1]),stream=load(argv[2]);
 assert(stream.size()>=2*cv_live::packetBytes);
 cv_live::Mailbox source;assert(source.begin(1));
 assert(source.submit(stream.data(),cv_live::packetBytes));
 cv_live::Frame pose;assert(source.read(pose));
 cv_offscreen::Job job;
 const std::array<float,6> camera{{0,6.6f,-9,0,2.6f,0}};
 assert(job.start(geometry,pose,320,180,camera,&source));
 await_frame(job,320,180,"context_reused=0 context_initializations=1");
 assert(source.submit(stream.data()+cv_live::packetBytes,cv_live::packetBytes));
 assert(source.read(pose));
 assert(job.start(geometry,pose,320,180,camera,&source,2));
 await_frame(job,320,180,"context_reused=1 context_initializations=1");
 assert(job.start(geometry,pose,352,198,camera,&source));
 await_frame(job,352,198,"context_reused=0 context_initializations=2");
 job.stop();assert(job.state()==0);
 std::cout<<"Offscreen GLES context reuse, batch, resize, release: PASS\n";
}
