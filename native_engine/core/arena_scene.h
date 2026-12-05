#pragma once
#include "arena.h"
#include "render_scene.h"
namespace cv::render {
inline void capture_into(Scene& scene,const Arena& arena,double alpha=1){
    clear_scene(scene);const auto t=alpha_value(alpha);
    const auto poses=capture_poses(arena.world(),t);
    std::set<BodyId> bodies;
    for(const auto& [id,v]:arena.vehicles())capture_vehicle(scene,v,poses,t,bodies,id);
    capture_environment(scene,arena.world(),poses,bodies);
    sort_scene(scene);
}
inline Scene capture(const Arena& arena,double alpha=1){
    Scene scene;capture_into(scene,arena,alpha);return scene;
}
}
