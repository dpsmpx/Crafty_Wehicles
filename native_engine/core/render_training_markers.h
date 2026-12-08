#pragma once
#include "render_links.h"
namespace cv::render {
struct TargetBar {Vec3 left{};double health{};};
inline constexpr unsigned target_bar_limit=32;
inline bool valid_target_bar(const TargetBar& bar){
    return std::isfinite(bar.left.x)&&std::isfinite(bar.left.y)&&std::isfinite(bar.left.z)&&
        std::abs(bar.left.x)<=10000&&std::abs(bar.left.y)<=10000&&std::abs(bar.left.z)<=10000&&
        std::isfinite(bar.health)&&bar.health>0&&bar.health<=1;
}
inline void append_target_bar(Batches& batches,const TargetBar& bar){
    if(!valid_target_bar(bar))return;
    append_link(batches,bar.left,bar.left+Vec3{1,0,0},0.045,{0.2,0.2,0.2});
    append_link(batches,bar.left,bar.left+Vec3{bar.health,0,0},0.055,{0.25,0.85,0.35});
}
}
