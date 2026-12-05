#pragma once
#include <array>
#include <cmath>

namespace cv_motion {
using Matrix=std::array<float,16>;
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
}
