#pragma once
#include "arena.h"
#include "render_scene.h"
namespace cv::render {
inline void capture_into(Scene& scene,const Arena& arena,double alpha=1,CaptureScratch* reuse=nullptr){
    clear_scene(scene);const auto t=alpha_value(alpha);
    CaptureScratch local;auto& scratch=reuse?*reuse:local;
    scratch.rebuild(arena.world(),t);
    BodyMarks bodies(scratch.owned);
    for(const auto& [id,v]:arena.vehicles())capture_vehicle(scene,v,scratch.poses,t,bodies,id,&scratch.wheels);
    capture_environment(scene,arena.world(),scratch.poses,bodies);
    sort_scene(scene);
}
inline Scene capture(const Arena& arena,double alpha=1){
    Scene scene;capture_into(scene,arena,alpha);return scene;
}
}
