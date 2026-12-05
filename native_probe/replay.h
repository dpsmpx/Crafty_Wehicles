#pragma once
#include "motion.h"
#include <cstdint>
#include <cstring>
#include <vector>
#include <cmath>

namespace cv_replay {
constexpr uint32_t rate=120,frames=481;
inline uint32_t read32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline bool rigid(const cv_motion::Matrix& m){
 for(float v:m)if(!std::isfinite(v)||std::abs(v)>10000.f)return false;
 if(std::abs(m[3])+std::abs(m[7])+std::abs(m[11])+std::abs(m[15]-1)>1e-5f)return false;
 for(int a=0;a<3;a++)for(int b=a;b<3;b++){
  float dot=0;for(int k=0;k<3;k++)dot+=m[4*a+k]*m[4*b+k];
  if(std::abs(dot-(a==b?1.f:0.f))>0.01f)return false;
 }
 const float det=m[0]*(m[5]*m[10]-m[6]*m[9])-m[4]*(m[1]*m[10]-m[2]*m[9])+m[8]*(m[1]*m[6]-m[2]*m[5]);
 return std::abs(det-1)<0.02f;
}
inline bool decode(const std::vector<uint8_t>& bytes,std::vector<cv_motion::Palette>& out){
 out.clear();
 if(bytes.size()!=16+size_t(frames)*sizeof(cv_motion::Palette)||std::memcmp(bytes.data(),"CVP1",4)||read32(bytes.data()+4)!=rate||read32(bytes.data()+8)!=frames||read32(bytes.data()+12)!=cv_motion::objectCount)return false;
 std::vector<cv_motion::Palette> data(frames);
 std::memcpy(data.data(),bytes.data()+16,frames*sizeof(cv_motion::Palette));
 for(const auto& p:data){
  if(p[0]!=cv_motion::identity())return false;
  for(const auto&m:p)if(!rigid(m))return false;
 }
 for(const auto&m:data.front())for(size_t i=0;i<m.size();i++)if(std::abs(m[i]-cv_motion::identity()[i])>1e-4f)return false;
 out.swap(data);return true;
}
inline size_t sample(double seconds,size_t count){
 if(count<=1||!std::isfinite(seconds)||seconds<=0)return 0;
 const double duration=double(count-1)/rate;
 return std::min(count-1,size_t(std::floor(std::fmod(seconds,duration)*rate)));
}
}
