#pragma once
#include "replay.h"
#include <array>
namespace cv_scene {
struct Counts {uint32_t vertices=0,indices=0,surfaces=0;};
inline bool validate(const uint8_t*d,size_t size,Counts& out){
 if(!d||size<116)return false;
 const bool pbr=!std::memcmp(d,"CVM5",4);
 if(!pbr&&std::memcmp(d,"CVM4",4))return false;
 const uint32_t nv=cv_replay::read32(d+4),ni=cv_replay::read32(d+8),ns=cv_replay::read32(d+12);
 if(!nv||!ni||ni%3||nv>1000000||ni>3000000||!ns||ns>ni/3||116ull+(pbr?61ull:49ull)*nv+4ull*ni+4ull*ns!=size)return false;
 const size_t indexStart=16ull+48ull*nv,spanStart=indexStart+4ull*ni,trailer=spanStart+4ull*ns;
 const auto first=cv_replay::read32(d+trailer);
 if(!first||first>=nv)return false;
 const uint8_t*ids=d+trailer+4;
 std::array<bool,cv_motion::objectCount> seen{};
 for(uint32_t i=0;i<nv;i++){
  const auto id=ids[i];
  if(id>=seen.size()||(id==0)!=(i<first))return false;
  seen[id]=true;
  for(size_t j=0;j<12;j++){
   float v;std::memcpy(&v,d+16+48ull*i+4*j,4);
   if(!std::isfinite(v))return false;
  }
 }
 for(bool present:seen)if(!present)return false;
 size_t offset=0;
 for(uint32_t i=0;i<ns;i++){
  const size_t count=cv_replay::read32(d+spanStart+4ull*i);
  if(!count||count%3||count>ni-offset)return false;
  const auto index=cv_replay::read32(d+indexStart+4*offset);
  if(index>=nv)return false;
  const auto object=ids[index];
  for(size_t j=offset;j<offset+count;j++){
   const auto vertex=cv_replay::read32(d+indexStart+4*j);
   if(vertex>=nv||ids[vertex]!=object)return false;
  }
  offset+=count;
 }
 if(offset!=ni)return false;
 for(size_t i=0;i<cv_motion::objectCount;i++)for(size_t j=0;j<4;j++){
  float v;std::memcpy(&v,ids+nv+16*i+4*j,4);
  if(!std::isfinite(v)||std::abs(v)>10000.f||(j==3&&v!=0.f&&v!=1.f))return false;
 }
 if(pbr){
  const uint8_t* material=ids+nv+16*cv_motion::objectCount;
  for(uint32_t i=0;i<nv;i++)for(size_t j=0;j<3;j++){
   float v;std::memcpy(&v,material+12ull*i+4*j,4);
   if(!std::isfinite(v)||v<0.f||v>1.f)return false;
  }
 }
 out={nv,ni,ns};return true;
}
}
