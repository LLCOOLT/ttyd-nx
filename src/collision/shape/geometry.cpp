// The geometry behind the shape hit tests. Like the hit tests, it is built on math::Vec3's NEON
// operations and is compiled once include/math/vector.h is present.

#include "collision/shape/shape.h"

#include <typeinfo>

namespace collision {
namespace shape {

// FAKE: start-up's unit emits the shapes' std::type_info first in main, so the hit-test table reaches
// them through the GOT. Until it is decompiled, this list gives them a definition outside that table.
extern const std::type_info* const g_ShapeTypes[] = {
    &typeid(Point), &typeid(Segment), &typeid(Sphere), &typeid(AABB),
    &typeid(AACylinder), &typeid(YAOBB), &typeid(OBB), &typeid(Ellipse),
};

}  // namespace shape
}  // namespace collision

#if COLLISION_HAS_VEC3

namespace collision {
namespace shape {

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

#endif
