#pragma once
#include "scene_wheel_contact.h"
namespace cv::physics {
struct VehicleStepScratch {
    std::vector<BodyId> supports;
    std::vector<std::optional<SceneWheelHit>> contacts;
    std::vector<std::optional<TireSideHit>> sides;
    TireObstacleCache geometry;
    std::vector<WheelSideSweep> wheel_sweeps;
};
}
