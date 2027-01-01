#pragma once
#include "scene_wheel_contact.h"
#include "vehicle_tracks.h"
namespace cv::physics {
// Valid only during one prepare_step: forces do not integrate poses.
struct WheelContactFrame {
    Vec3 mount{},up{},forward{};
    double angle{};
};
inline WheelContactFrame wheel_contact_frame(const Body& body,Vec3 local_mount,double angle){
    const auto orientation=body.pose().rotation;
    return {body.world_point(local_mount),rotate(orientation,{0,1,0}),
            rotate(orientation,{std::sin(angle),0,std::cos(angle)}),angle};
}
struct VehicleStepScratch {
    std::vector<BodyId> supports;
    std::vector<WheelState*> track_rollers;
    std::vector<WheelContactFrame> frames;
    std::vector<std::optional<SceneWheelHit>> contacts;
    std::vector<std::optional<TireSideHit>> sides;
    TireObstacleCache geometry;
    std::vector<WheelSideSweep> wheel_sweeps;
};
}
