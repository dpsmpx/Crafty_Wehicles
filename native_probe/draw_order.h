#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

// Immutable opaque surface spans. Reorder only whole spans, leaving each
// triangle's indices, winding, vertex attributes and intra-surface order intact.
namespace cv_order {
constexpr int directions=72;
constexpr double tau=6.28318530717958647692;
struct Span {
 size_t first=0,count=0;
 std::array<double,3> center{};
};
inline int sector(double angle){
 double a=std::fmod(angle,tau);
 if(a<0)a+=tau;
 return int(std::floor(a*directions/tau+0.5))%directions;
}
inline std::vector<uint32_t> sorted(const std::vector<uint32_t>&indices,const std::vector<Span>&spans,int bin){
 const double angle=double(bin)*tau/directions;
 // Orbit eye=(9 sin(a),6.6,-9 cos(a)), target=(0,2.6,0).
 const std::array<double,3> forward{-9*std::sin(angle),-4,9*std::cos(angle)};
 std::vector<size_t> order(spans.size());
 std::iota(order.begin(),order.end(),size_t(0));
 auto depth=[&](size_t k){const auto&c=spans[k].center;return c[0]*forward[0]+c[1]*forward[1]+c[2]*forward[2];};
 std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){return depth(a)<depth(b);});
 std::vector<uint32_t> out;out.reserve(indices.size());
 for(size_t k:order){const auto&s=spans[k];out.insert(out.end(),indices.begin()+s.first,indices.begin()+s.first+s.count);}
 return out;
}
}
