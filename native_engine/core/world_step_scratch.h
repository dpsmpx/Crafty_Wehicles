#pragma once
#include "world_types.h"
namespace cv::physics {
// Per-world value storage only: no retained Body*, joint pointers or
// report references. Every consumer clears/overwrites the active range.
struct WorldStepScratch {
    std::vector<std::pair<BodyId,BodyId>> exclusions;
    std::vector<std::pair<std::size_t,Impact>> candidates;
    std::vector<std::size_t> shape_candidates,order;
    std::vector<BoxContact> best;
    std::vector<BodyId> grounded_stack;
    std::vector<Compound> starts;
    std::vector<Aabb> swept;
    std::vector<std::vector<Aabb>> swept_boxes;
    FaceManifoldScratch manifold;
};
}
