#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace cv_motion {
using Matrix=std::array<float,16>;
constexpr size_t objectCount=6;
using Pivot=std::array<float,4>;
using Palette=std::array<Matrix,objectCount>;
inline Matrix identity(){return {{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};}
inline Matrix multiply(const Matrix&a,const Matrix&b){Matrix out{};for(int c=0;c<4;c++)for(int i=0;i<4;i++)for(int k=0;k<4;k++)out[c*4+i]+=a[k*4+i]*b[c*4+k];return out;}
inline Matrix pose(double t){
 const float angle=float(0.35*std::sin(t*0.7));
 const float c=std::cos(angle),s=std::sin(angle);
 const float x=float(2.0*std::sin(t*0.55));
 const float z=float(1.0*std::sin(t*0.4));
 return {{c,0,-s,0, 0,1,0,0, s,0,c,0, x,0,z,1}};
}
// Independent CPU reference for vertex positions (w=1) and normals (w=0).
inline std::array<float,3> transform(const Matrix& m,const float* v,bool point){
 std::array<float,3> out{};
 for(int i=0;i<3;i++)out[i]=m[i]*v[0]+m[4+i]*v[1]+m[8+i]*v[2]+(point?m[12+i]:0.f);
 return out;
}
inline Matrix wheelPose(double t,const Pivot& p,size_t id){
 const float spin=float(std::fmod(t*3.0,6.283185307179586));
 const float steer=p[3]>0.5f?float(0.25*std::sin(t*0.8)):0.f;
 const float c=std::cos(spin),s=std::sin(spin),y=std::cos(steer),z=std::sin(steer);
 const Matrix roll{{1,0,0,0,0,c,s,0,0,-s,c,0,0,0,0,1}};
 const Matrix turn{{y,0,-z,0,0,1,0,0,z,0,y,0,0,0,0,1}};
 Matrix local=multiply(turn,roll);
 const auto rotated=transform(local,p.data(),false);
 for(int k=0;k<3;k++)local[12+k]=p[k]-rotated[k];
 local[13]+=float(0.09*std::sin(t*2.0+double(id-2)*0.7)-0.09*std::sin(double(id-2)*0.7));
 return local;
}
inline Palette palette(double t,const std::array<Pivot,objectCount>& pivots){
 Palette out{};out[0]=identity();out[1]=pose(t);
 for(size_t id=2;id<objectCount;id++)out[id]=multiply(out[1],wheelPose(t,pivots[id],id));
 return out;
}
}
