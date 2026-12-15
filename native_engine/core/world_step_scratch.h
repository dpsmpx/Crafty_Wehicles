#pragma once
#include "world_types.h"
namespace cv::physics {
// Per-world value storage only: no retained Body*, joint pointers or
// report references. Every consumer clears/overwrites the active range.
struct WorldStepScratch {
    struct ProxyGeometry {Compound shape;std::vector<Aabb> boxes;};
    std::vector<ProxyGeometry> geometry;
    struct Motion {Vec3 delta{};bool linear=true,angular=false;Pose from{},to{};};
    struct SweepEvent {std::size_t a,b;SweepHit hit;bool angular=false,wheel=false;};
    std::vector<Motion> motion;
    std::vector<SweepEvent> events;
    std::vector<BoxIndex> swept_indices;
    std::vector<bool> swept_index_ready;
    std::vector<std::pair<BodyId,BodyId>> exclusions,swept_pairs;
    std::vector<std::pair<std::size_t,Impact>> candidates;
    std::vector<std::size_t> shape_candidates,order;
    std::vector<BoxContact> best;
    std::vector<BodyId> grounded_stack,stack_component;
    std::vector<double> quiet_before;
    std::vector<std::pair<BodyId,BodyId>> stack_pairs;
    std::vector<Compound> starts;
    std::vector<Aabb> swept;
    std::vector<std::vector<Aabb>> swept_boxes;
    FaceManifoldScratch manifold;
};
}
