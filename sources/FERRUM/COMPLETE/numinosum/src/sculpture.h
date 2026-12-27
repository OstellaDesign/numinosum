#pragma once
#include "numinosum_engine.h"

namespace numinosum {
// Scalar field in a uniformly scaled cube. Coordinates remain untouched.
struct Field {
    State center{};
    double radius = 1;
    int side = 0;
    std::vector<float> density;
};
using Volume = std::shared_ptr<const Field>;
Volume reconstruct(const std::vector<float>& xyz, int side, const CancelFn& stop = {});
}
