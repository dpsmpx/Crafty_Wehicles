#include "draw_order.h"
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
 std::cout<<"Opaque surface order: all 72 sectors passed; stable ties and exact span preservation\n";
}
