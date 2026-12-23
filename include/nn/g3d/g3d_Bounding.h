#pragma once

// NintendoWare g3d's bounding volumes (linked into the game).

#include <stddef.h>

#include "nn/util/util_Vector.h"

namespace nn {
namespace g3d {

/** A bounding sphere (the shapes of a skinned mesh are bounded by one). */
struct Sphere {
    /** Sets this sphere to `sphere` placed by `mtx`. */
    void Transform(const Sphere& sphere, const nn::util::MatrixRowMajor4x3fType& mtx);
    /** Sets this sphere to the one around `lhs` and `rhs` (name invented). */
    void Merge(const Sphere& lhs, const Sphere& rhs);

    nn::util::Vector3fType center;  // 0x00
    float radius;                   // 0x10
};
static_assert(sizeof(Sphere) == 0x20, "Sphere layout");
static_assert(offsetof(Sphere, radius) == 0x10, "Sphere layout");

/** An axis-aligned bounding box (0x20 bytes). */
struct Aabb {
    /** Sets this box to the box around `lhs` and `rhs`. */
    void Merge(const Aabb& lhs, const Aabb& rhs);
    /** Sets this box to the box around the `count` points of `points`. */
    void Set(const nn::util::Vector3fType* points, int count);

    nn::util::Vector3fType min;  // 0x00
    nn::util::Vector3fType max;  // 0x10
};
static_assert(sizeof(Aabb) == 0x20, "Aabb layout");
static_assert(offsetof(Aabb, max) == 0x10, "Aabb layout");

/**
 * A plane (0x20 bytes): the unit normal and the distance, so that `normal . point + distance`
 * is positive in front of it (member names invented).
 */
struct Plane {
    /**
     * Sets this plane to the one through the three points, its normal the cross product of (p2 - p0)
     * and (p1 - p0) normalized (name invented).
     */
    void Set(const nn::util::Vector3fType& p0, const nn::util::Vector3fType& p1,
             const nn::util::Vector3fType& p2);

    nn::util::Vector4fType normal;  // 0x00
    float distance;                 // 0x10
};
static_assert(sizeof(Plane) == 0x20);

}  // namespace g3d
}  // namespace nn
