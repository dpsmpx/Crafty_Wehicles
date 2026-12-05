#pragma once
#include "physics_math.h"
namespace cv::physics {
enum class ShapeKind {box,prism24};
// The cylinder proxy is a centrally symmetric regular 24-sided prism along
// local Y, with an inscribed radius error of 1-cos(pi/24) (<0.9%).
inline constexpr std::size_t prism_sides=24;
inline const std::array<Vec3,prism_sides>& prism_ring(){
    static const auto ring=[]{
        std::array<Vec3,prism_sides> result{};
        for(std::size_t i=0;i<result.size();++i){
            const double a=2*std::acos(-1.0)*double(i)/double(result.size());
            result[i]={std::cos(a),0,std::sin(a)};
        }
        return result;
    }();
    return ring;
}
inline const std::array<Vec3,prism_sides>& prism_normals(){
    static const auto normals=[]{
        std::array<Vec3,prism_sides> result{};
        const auto& ring=prism_ring();
        for(std::size_t i=0;i<result.size();++i){
            const auto v=ring[i]+ring[(i+1)%ring.size()];result[i]=v/norm(v);
        }
        return result;
    }();
    return normals;
}
inline double prism_apothem(double radius){return radius*std::cos(std::acos(-1.0)/double(prism_sides));}
} // namespace cv::physics
