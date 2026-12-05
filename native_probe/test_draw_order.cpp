#include "draw_order.h"
#include "frustum.h"
#include "motion.h"
#include "replay.h"
#include <cassert>
#include <iostream>
int main(){
 using namespace cv_order;
 std::vector<uint32_t> idx{0,1,2,2,3,0,4,5,6,7,8,9};
 std::vector<Span> spans{{0,6,{0,0,4}},{6,3,{0,0,-4}},{9,3,{0,0,-4}}};
 const auto first=sorted(idx,spans,0);
 assert((first==std::vector<uint32_t>{4,5,6,7,8,9,0,1,2,2,3,0}));
 const auto opposite=sorted(idx,spans,directions/2);
 assert(opposite==idx);
 assert(sector(0)==0&&sector(tau)==0&&sector(-tau)==0&&sector(tau/2)==directions/2);
 for(int i=0;i<directions;i++){
  const auto out=sorted(idx,spans,i);
  assert(out.size()==idx.size());
  auto a=out,b=idx;std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());assert(a==b);
  for(auto&s:spans)assert(std::search(out.begin(),out.end(),idx.begin()+s.first,idx.begin()+s.first+s.count)!=out.end());
 }
 // Identity clip volume: six outside cases, boundaries, and overlap.
 const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 const auto p=cv_frustum::planes(identity);
 auto box=[](size_t first,std::array<float,3> a,std::array<float,3> b){
  cv_frustum::Span s;s.first=first;s.count=3;s.add(a.data());s.add(b.data());return s;
 };
 for(int axis=0;axis<3;axis++)for(int sign:{-1,1}){
  std::array<float,3>a{},b{};a[axis]=sign*2.f;b[axis]=sign*3.f;
  assert(cv_frustum::outside(box(0,a,b),p));
  a[axis]=float(sign);assert(!cv_frustum::outside(box(0,a,b),p));
  a[axis]=0;assert(!cv_frustum::outside(box(0,a,b),p));
 }
 assert(!cv_frustum::outside(box(0,{-2,-2,-2},{2,2,2}),p));
 assert(!cv_frustum::outside(cv_frustum::Span{},p));
 std::vector<cv_frustum::Span> geometry{
  box(0,{0,0,0},{.5f,.5f,.5f}),box(3,{0,0,0},{1,1,1}),
  box(6,{2,0,0},{3,0,0}),box(9,{0,0,0},{1,1,1})};
 std::vector<cv_frustum::Range> ranges;
 cv_frustum::visible(geometry,p,ranges);
 assert(ranges.size()==2&&ranges[0].first==0&&ranges[0].count==6&&ranges[1].first==9&&ranges[1].count==3);
 // Perspective clip: w=-z, near=1, far=10. Near-crossing and
 // off-axis triangles that intersect the frustum cannot be culled.
 const float perspective[16]={1,0,0,0,0,1,0,0,0,0,-11.f/9,-1,0,0,-20.f/9,0};
 const auto q=cv_frustum::planes(perspective);
 assert(cv_frustum::outside(box(0,{0,0,1},{.2f,.2f,2}),q));
 assert(cv_frustum::outside(box(0,{0,0,-20},{.2f,.2f,-11}),q));
 assert(!cv_frustum::outside(box(0,{0,0,-2},{.2f,.2f,0}),q));
 assert(!cv_frustum::outside(box(0,{-3,0,-2},{3,.2f,-2}),q));
 assert(cv_frustum::outside(box(0,{4,0,-2},{5,.2f,-2}),q));
 const float point[3]={1,2,3},normal[3]={0,0,1};
 const auto identityPose=cv_motion::pose(0);
 assert((cv_motion::transform(identityPose,point,true)==std::array<float,3>{{1,2,3}}));
 for(int i=0;i<100;i++){
  const auto m=cv_motion::pose(i*.25);
  const auto v=cv_motion::transform(m,point,true),n=cv_motion::transform(m,normal,false);
  assert(std::abs(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]-1)<1e-6);
  assert(v[1]==2&&n[1]==0);
  assert(std::abs(cv_motion::transform(m,point,false)[0]+m[12]-v[0])<1e-6);
 }
 std::array<cv_motion::Pivot,cv_motion::objectCount> pivots{};
 pivots[2]={{2,1.6f,1,1}};pivots[3]={{-2,1.6f,1,1}};
 pivots[4]={{2,1.6f,-1,0}};pivots[5]={{-2,1.6f,-1,0}};
 const auto initial=cv_motion::palette(0,pivots);
 for(auto&m:initial)assert(m==cv_motion::identity());
 for(int i=1;i<=100;i++){
  const double t=i*.25;
  const auto matrices=cv_motion::palette(t,pivots);
  assert(matrices[0]==cv_motion::identity());
  assert(matrices[1]==cv_motion::pose(t));
  for(size_t id=2;id<cv_motion::objectCount;id++){
   const auto& p=pivots[id];
   const auto actual=cv_motion::transform(matrices[id],p.data(),true);
   const float vertical=float(0.09*std::sin(t*2.0+double(id-2)*0.7)-0.09*std::sin(double(id-2)*0.7));
   const float moved[3]={p[0],p[1]+vertical,p[2]};
   const auto expected=cv_motion::transform(matrices[1],moved,true);
   for(int k=0;k<3;k++)assert(std::abs(actual[k]-expected[k])<2e-6);
   const auto n=cv_motion::transform(matrices[id],normal,false);
   assert(std::abs(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]-1)<2e-6);
  }
 }
 std::vector<uint8_t> bytes(16+cv_replay::frames*sizeof(cv_motion::Palette));
 std::memcpy(bytes.data(),"CVP1",4);
 auto write32=[&](size_t o,uint32_t v){for(int k=0;k<4;k++)bytes[o+k]=uint8_t(v>>(8*k));};
 write32(4,cv_replay::rate);write32(8,cv_replay::frames);write32(12,cv_motion::objectCount);
 for(uint32_t i=0;i<cv_replay::frames;i++){
  const auto p=cv_motion::palette(double(i)/cv_replay::rate,pivots);
  std::memcpy(bytes.data()+16+i*sizeof(p),p.data(),sizeof(p));
 }
 std::vector<cv_motion::Palette> decoded;
 assert(cv_replay::decode(bytes,decoded)&&decoded.size()==cv_replay::frames);
 assert(cv_replay::sample(0,decoded.size())==0&&cv_replay::sample(1,decoded.size())==120&&cv_replay::sample(4,decoded.size())==0);
 auto truncated=bytes;truncated.pop_back();assert(!cv_replay::decode(truncated,decoded)&&decoded.empty());
 bytes[4]=0;assert(!cv_replay::decode(bytes,decoded));bytes[4]=120;
 float invalid=2.f;std::memcpy(bytes.data()+16,&invalid,4);assert(!cv_replay::decode(bytes,decoded));
 std::cout<<"Physics replay: bounded format, cadence and invalid matrices passed\n";
 std::cout<<"Wheel palette: four pivots, independent rigid transforms and normal lengths passed\n";
 std::cout<<"Rigid object motion: identity, translation and rotation passed\\n";
 std::cout<<"Conservative frustum: six planes, boundary, perspective and original span order passed\n";
 std::cout<<"Opaque surface order: all 72 sectors passed; stable ties and exact span preservation\n";
}
