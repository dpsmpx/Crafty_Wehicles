#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

// Conservative homogeneous clip-space AABB rejection. No division by w;
// a box touching any plane, crossing the near plane, or with ambiguous
// numerical bounds must be retained. Preserve original index order.
namespace cv_frustum {
struct Span {
 size_t first=0,count=0;
 std::array<double,3> lo{{INFINITY,INFINITY,INFINITY}};
 std::array<double,3> hi{{-INFINITY,-INFINITY,-INFINITY}};
 void add(const float* p){
  for(int k=0;k<3;k++){lo[k]=std::min(lo[k],double(p[k]));hi[k]=std::max(hi[k],double(p[k]));}
 }
};
struct Range {size_t first,count;};
using Planes=std::array<std::array<double,4>,6>;
inline Planes planes(const float* m){
 Planes p{};
 for(int axis=0;axis<3;axis++)for(int s=0;s<2;s++)
  for(int k=0;k<4;k++)p[axis*2+s][k]=double(m[k*4+3])+(s?-1.0:1.0)*double(m[k*4+axis]);
 return p;
}
inline bool outside(const Span& box,const Planes& p){
 for(int k=0;k<3;k++)if(!std::isfinite(box.lo[k])||!std::isfinite(box.hi[k])||box.lo[k]>box.hi[k])return false;
 for(const auto& plane:p){
  double maxValue=plane[3],scale=std::abs(plane[3]);
  for(int k=0;k<3;k++){
   maxValue+=plane[k]*(plane[k]>=0?box.hi[k]:box.lo[k]);
   scale+=std::abs(plane[k])*std::max(std::abs(box.lo[k]),std::abs(box.hi[k]));
  }
  // Float vertex shader arithmetic, with extra guard for boundary rounding.
  if(std::isfinite(maxValue)&&std::isfinite(scale)&&maxValue < -1e-5*(1+scale))return true;
 }
 return false;
}
inline void visible(const std::vector<Span>& spans,const Planes& p,std::vector<Range>& out){
 out.clear();
 for(const auto& s:spans){
  if(outside(s,p))continue;
  if(!out.empty()&&out.back().first+out.back().count==s.first)out.back().count+=s.count;
  else out.push_back({s.first,s.count});
 }
}
}
