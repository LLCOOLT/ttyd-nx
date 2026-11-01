// The geometry behind the shape hit tests, built on math::Vec3's and math::Mtx43's NEON operations.

#include "collision/shape/shape.h"

#include <cmath>
#include <typeinfo>

namespace collision {
namespace shape {

// FAKE: start-up's unit emits the shapes' std::type_info first in main, so the hit-test table reaches
// them through the GOT. Until it is decompiled, this list gives them a definition outside that table.
extern const std::type_info* const g_ShapeTypes[] = {
    &typeid(Point), &typeid(Segment), &typeid(Sphere), &typeid(AABB),
    &typeid(AACylinder), &typeid(YAOBB), &typeid(OBB), &typeid(Ellipse),
};

// Whether the segment with the midpoint `mid` and the half length `half` touches the box with the
// half extents `extent` centred on the origin (separating axes: the box's three, then their cross
// products with the segment, widened by `epsilon`).
static inline bool HitSegmentCenteredBox(const math::Vec3& mid, const math::Vec3& half, const math::Vec3& extent,
                                         f32 epsilon) {
    f32 hx = std::fabs(half.get_x());
    if (std::fabs(mid.get_x()) > extent.get_x() + hx) {
        return false;
    }
    f32 hy = std::fabs(half.get_y());
    if (std::fabs(mid.get_y()) > extent.get_y() + hy) {
        return false;
    }
    f32 hz = std::fabs(half.get_z());
    if (std::fabs(mid.get_z()) > extent.get_z() + hz) {
        return false;
    }
    hx += epsilon;
    hy += epsilon;
    hz += epsilon;
    if (std::fabs(mid.get_y() * half.get_z() - mid.get_z() * half.get_y()) > extent.get_y() * hz + extent.get_z() * hy) {
        return false;
    }
    if (std::fabs(mid.get_z() * half.get_x() - mid.get_x() * half.get_z()) > extent.get_x() * hz + extent.get_z() * hx) {
        return false;
    }
    if (std::fabs(mid.get_x() * half.get_y() - mid.get_y() * half.get_x()) > extent.get_x() * hy + extent.get_y() * hx) {
        return false;
    }
    return true;
}

bool HitSegmentBox(const math::Vec3& start, const math::Vec3& end, const math::Vec3& extent, const math::Vec3& center,
                   const math::Mtx43& matrix) {
    math::Vec3 localStart = start - center;
    math::Vec3 localEnd = end - center;
    math::Mtx43 inverse = matrix;
    inverse.Transpose();
    math::Vec3 s;
    s = inverse.Transform(localStart);
    math::Vec3 e;
    e = inverse.Transform(localEnd);
    math::Vec3 mid = (s + e) * 0.5f;
    math::Vec3 half = e - mid;
    return HitSegmentCenteredBox(mid, half, extent, 1.0e-4f);
}

bool HitSegmentSphere(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center, const f32& radius) {
    if (start.get_x() < center.get_x() - radius && end.get_x() < center.get_x() - radius) {
        return false;
    }
    if (start.get_x() > center.get_x() + radius && end.get_x() > center.get_x() + radius) {
        return false;
    }
    if (start.get_y() < center.get_y() - radius && end.get_y() < center.get_y() - radius) {
        return false;
    }
    if (start.get_y() > center.get_y() + radius && end.get_y() > center.get_y() + radius) {
        return false;
    }
    if (start.get_z() < center.get_z() - radius && end.get_z() < center.get_z() - radius) {
        return false;
    }
    if (start.get_z() > center.get_z() + radius && end.get_z() > center.get_z() + radius) {
        return false;
    }
    math::Vec3 dir = end - start;
    math::Vec3 toCenter = center - start;
    f32 t = toCenter.Dot(dir);
    f32 distanceSquared;
    if (t <= 0.0f) {
        distanceSquared = toCenter.LengthSquared();
    } else {
        f32 lengthSquared = dir.LengthSquared();
        if (t >= lengthSquared) {
            distanceSquared = (center - end).LengthSquared();
        } else {
            distanceSquared = toCenter.LengthSquared() - t * t / lengthSquared;
        }
    }
    return distanceSquared <= radius * radius;
}

}  // namespace shape
}  // namespace collision

