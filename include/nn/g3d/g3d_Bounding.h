#pragma once

// NintendoWare g3d's bounding volumes (statically linked into main).

#include "nn/util/util_Vector.h"

namespace nn {
namespace g3d {

// A bounding sphere (the shapes of a skinned mesh are bounded by one).
struct Sphere {
    nn::util::Vector3fType center;  // 0x00
    float radius;                   // 0x10
};

// An axis-aligned bounding box (0x20 bytes).
struct Aabb {
    // Sets this box to the box around `lhs` and `rhs` (0x71001f2b9c).
    void Merge(const Aabb& lhs, const Aabb& rhs);

    nn::util::Vector3fType min;  // 0x00
    nn::util::Vector3fType max;  // 0x10
};

}  // namespace g3d
}  // namespace nn
