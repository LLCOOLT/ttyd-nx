// The contact tests of every pair of collision shapes (collision::shape::IsHit), the tests that push two shapes
// apart (CalcPush) and the tables they are registered in.

#include "collision/shape/shape.h"
#include "fake.h"

#include <cmath>

namespace collision {
namespace shape {

/**
 * The point `p` in the box's local frame: the rotation part of `matrix`, transposed, applied to
 * `p - center`.
 */
static inline math::Vec3 ToBoxSpace(const math::Mtx43& matrix, const math::Vec3& center, const math::Vec3& p) {
    math::Vec3 d = p - center;
    math::Mtx43 inverse = matrix;
    inverse.Transpose();
    return inverse.Transform(d);
}

/**
 * Whether `p` lies in the elliptic cylinder with the frame `matrix`, the radii `radiusX` and
 * `radiusZ` and the height `height`.
 */
static inline bool HitEllipsePoint(const math::Mtx43& matrix, f32 radiusX, f32 radiusZ, f32 height,
                                   const math::Vec3& p) {
    math::Mtx43 inverse = matrix;
    math::Vec3 center;
    center = math::Vec3(matrix._m.val[3]);
    inverse.Transpose();
    math::Vec3 d = inverse.Transform(p - center) + center - math::Vec3(matrix._m.val[3]);
    f32 x = radiusZ / radiusX * d.get_x();
    if (!(x * x + d.get_z() * d.get_z() < radiusZ * radiusZ)) {
        return false;
    }
    if (d.get_y() >= 0.0f && d.get_y() <= height) {
        return true;
    }
    return false;
}

/**
 * Whether `p` lies in the cylinder whose axis runs from `bottom` to `top`: first between its two caps, then
 * within the radius of the axis. The lengths are squared: `lengthSquared` of the axis, `radiusSquared`.
 */
static inline bool HitCylinderPoint(const math::Vec3& bottom, const math::Vec3& top, f32 lengthSquared,
                                    f32 radiusSquared, const math::Vec3& p) {
    f32 ax = top.get_x() - bottom.get_x();
    f32 ay = top.get_y() - bottom.get_y();
    f32 az = top.get_z() - bottom.get_z();
    math::Vec3 d = p - bottom;
    f32 dx = d.get_x();
    f32 dy = d.get_y();
    f32 dz = p.get_z() - bottom.get_z();
    f32 t = ax * dx + ay * dy + az * dz;
    if (t < 0.0f || t > lengthSquared) {
        return false;
    }
    f32 distanceSquared = dx * dx + dy * dy + dz * dz - t * t / lengthSquared;
    if (distanceSquared > radiusSquared) {
        return false;
    }
    return true;
}

// One IsHit for every pair of kinds; RegisterHitTests puts them in the table.

/** Whether the point lies in the sphere. */
bool IsHit(const Sphere& a, const Point& b) {
    math::Vec3 pos = b.pos;
    f32 r = a.radius;
    f32 cx = a.center.get_x();
    f32 cy = a.center.get_y();
    f32 cz = a.center.get_z();
    math::Vec3 d(cx - pos.get_x(), cy - pos.get_y(), cz - pos.get_z());
    return d.LengthSquared() < r * r;
}

/** The segment and the point are never tested: no hit. */
bool IsHit(const Segment& a, const Point& b) {
    return false;
}

/** Whether the point lies in the box without rotation. */
bool IsHit(const AABB& a, const Point& b) {
    math::Vec3 d = b.pos - a.center;
    if (d.get_z() > a.extent.get_z() || d.get_z() < -a.extent.get_z()) {
        return false;
    }
    if (d.get_x() > a.extent.get_x() || d.get_x() < -a.extent.get_x()) {
        return false;
    }
    if (d.get_y() > a.extent.get_y() || d.get_y() < -a.extent.get_y()) {
        return false;
    }
    return true;
}

/** Whether the point lies in the upright cylinder. */
bool IsHit(const AACylinder& a, const Point& b) {
    f32 lengthSquared = a.height * a.height;
    math::Vec3 top = a.center;
    top.set_y(a.height + a.center.get_y());
    return HitCylinderPoint(a.center, top, lengthSquared, a.radius * a.radius, b.pos);
}

/** Whether the point lies in the box turned about y. */
bool IsHit(const YAOBB& a, const Point& b) {
    math::Vec3 d = b.pos - a.GetCenter();
    if (d.get_z() > a.extent.get_z() || d.get_z() < -a.extent.get_z()) {
        return false;
    }
    if (d.get_x() > a.extent.get_x() || d.get_x() < -a.extent.get_x()) {
        return false;
    }
    if (d.get_y() > a.extent.get_y() || d.get_y() < -a.extent.get_y()) {
        return false;
    }
    return true;
}

/** Whether the point lies in the turned box. */
bool IsHit(const OBB& a, const Point& b) {
    math::Vec3 extent = a.extent;
    math::Vec3 d = ToBoxSpace(a.matrix, a.GetCenter(), b.pos);
    if (d.get_z() > extent.get_z() || d.get_z() < -extent.get_z()) {
        return false;
    }
    if (d.get_x() > extent.get_x() || d.get_x() < -extent.get_x()) {
        return false;
    }
    if (d.get_y() > extent.get_y() || d.get_y() < -extent.get_y()) {
        return false;
    }
    return true;
}

/** Whether the point lies in the elliptic cylinder. */
bool IsHit(const Ellipse& a, const Point& b) {
    return HitEllipsePoint(a.matrix, a.radiusX, a.radiusZ, a.height, b.pos);
}

/** Two segments are never tested: no hit. */
bool IsHit(const Segment& a, const Segment& b) {
    return false;
}

/** Whether the segment meets the sphere. */
bool IsHit(const Segment& a, const Sphere& b) {
    return HitSegmentSphere(a.start, a.end, b.center, b.radius);
}

/** Whether the segment meets the box without rotation. */
bool IsHit(const Segment& a, const AABB& b) {
    math::Vec3 sum = a.start + a.end;
    math::Vec3 mid(sum.get_x() * 0.5f, sum.get_y() * 0.5f, sum.get_z() * 0.5f);
    math::Vec3 half = a.end - mid;
    math::Vec3 d = mid - b.center;
    f32 hx = std::fabs(half.get_x());
    if (std::fabs(d.get_x()) > b.extent.get_x() + hx) {
        return false;
    }
    f32 hy = std::fabs(half.get_y());
    if (std::fabs(d.get_y()) > b.extent.get_y() + hy) {
        return false;
    }
    f32 hz = std::fabs(half.get_z());
    if (std::fabs(d.get_z()) > b.extent.get_z() + hz) {
        return false;
    }
    hx += 1.0e-6f;
    hy += 1.0e-6f;
    hz += 1.0e-6f;
    if (std::fabs(d.get_y() * half.get_z() - d.get_z() * half.get_y()) >
        b.extent.get_y() * hz + b.extent.get_z() * hy) {
        return false;
    }
    if (std::fabs(d.get_z() * half.get_x() - d.get_x() * half.get_z()) >
        b.extent.get_x() * hz + b.extent.get_z() * hx) {
        return false;
    }
    if (std::fabs(d.get_x() * half.get_y() - d.get_y() * half.get_x()) >
        b.extent.get_x() * hy + b.extent.get_y() * hx) {
        return false;
    }
    return true;
}

/** Whether the segment meets the upright cylinder. */
bool IsHit(const Segment& a, const AACylinder& b) {
    return HitSegmentCylinder(a.start, a.end, b.center, b.radius, b.height);
}

/** Whether the segment meets the box turned about y. */
bool IsHit(const Segment& a, const YAOBB& b) {
    // FAKE: a reference to `end` taken first and a copy of the extent. Both change only the order in which the
    // compiler loads the arguments.
    const math::Vec3& end = a.end;
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, end, math::Vec3(b.extent._v), center, b.matrix);
}

/** Whether the segment meets the turned box. */
bool IsHit(const Segment& a, const OBB& b) {
    // FAKE: a reference to `end` taken first and a copy of the extent. Both change only the order in which the
    // compiler loads the arguments.
    const math::Vec3& end = a.end;
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, end, math::Vec3(b.extent._v), center, b.matrix);
}

/** The segment and the elliptic cylinder are never tested: no hit. */
bool IsHit(const Segment& a, const Ellipse& b) {
    return false;
}

/** Whether two spheres meet. */
bool IsHit(const Sphere& a, const Sphere& b) {
    f32 lengthSquared = (b.center - a.center).LengthSquared();
    f32 radius = a.radius + b.radius;
    return lengthSquared < radius * radius;
}

/** Whether the sphere meets the box without rotation. */
bool IsHit(const Sphere& a, const AABB& b) {
    return HitSphereAABB(a.center, a.radius, b.center, b.extent);
}

/** Whether the sphere meets the upright cylinder. */
bool IsHit(const Sphere& a, const AACylinder& b) {
    const math::Vec3& center = b.center;
    f32 top = b.height + center.get_y();
    math::Vec3 d;
    if (a.center.get_y() > top) {
        d = a.center - math::Vec3(center.get_x(), top, center.get_z());
    } else {
        math::Vec3 diff = a.center - center;
        if (a.center.get_y() < center.get_y()) {
            d = diff;
        } else {
            d = diff;
            d.set_y(0.0f);
        }
    }
    f32 radius = a.radius;
    // Kept (possibly original): branch hint.
    if (__builtin_expect(radius > 0.0f, 1)) {
        if (std::fabs(d.get_y()) <= radius) {
            f32 bRadius = b.radius;
            if (d.get_y() != 0.0f) {
                radius = std::sqrt(radius * radius - d.get_y() * d.get_y());
            }
            d.set_y(0.0f);
            f32 lengthSquared = d.LengthSquared();
            f32 sum = bRadius + radius;
            if (lengthSquared <= sum * sum) {
                return true;
            }
        }
    }
    return false;
}

/** Whether the sphere meets the box turned about y. */
bool IsHit(const Sphere& a, const YAOBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.matrix);
}

/** Whether the sphere meets the turned box. */
bool IsHit(const Sphere& a, const OBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.matrix);
}

/** Whether the sphere meets the elliptic cylinder. */
bool IsHit(const Sphere& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.center);
}

/** Whether two boxes without rotation meet. */
bool IsHit(const AABB& a, const AABB& b) {
    math::Vec3 d = a.center - b.center;
    if (std::fabs(d.get_x()) > (a.extent + b.extent).get_x()) {
        return false;
    }
    if (std::fabs(d.get_y()) > (a.extent + b.extent).get_y()) {
        return false;
    }
    if (std::fabs(d.get_z()) > (a.extent + b.extent).get_z()) {
        return false;
    }
    return true;
}

/** Whether the box without rotation meets the upright cylinder. */
bool IsHit(const AABB& a, const AACylinder& b) {
    return HitCylinderAABB(b.center, b.radius, b.height, a.center, a.extent);
}

/** Whether the box without rotation meets the box turned about y. */
bool IsHit(const AABB& a, const YAOBB& b) {
    // FAKE: a reference to `center` taken first, which changes only the order in which the compiler loads the
    // arguments.
    const math::Vec3& center = a.center;
    math::Mtx43 rotation;
    math::Vec3 boxCenter = b.GetCenter();
    rotation = math::Mtx43::Identity();
    return HitBoxBox(b.extent, boxCenter, b.matrix, a.extent, center, rotation);
}

/** Whether the box without rotation meets the turned box. */
bool IsHit(const AABB& a, const OBB& b) {
    // FAKE: a reference to `center` taken first, which changes only the order in which the compiler loads the
    // arguments.
    const math::Vec3& center = a.center;
    math::Mtx43 rotation;
    math::Vec3 boxCenter = b.GetCenter();
    rotation = math::Mtx43::Identity();
    return HitBoxBox(b.extent, boxCenter, b.matrix, a.extent, center, rotation);
}

/** Whether the box without rotation meets the elliptic cylinder. */
bool IsHit(const AABB& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.center);
}

/** Whether two upright cylinders meet. */
bool IsHit(const AACylinder& a, const AACylinder& b) {
    return HitCylinderCylinder(a.center, a.radius, a.height, b.center, b.radius, b.height);
}

/** Whether the upright cylinder meets the box turned about y. */
bool IsHit(const AACylinder& a, const YAOBB& b) {
    return HitCylinderYAOBB(a.center, a.radius, a.height, b.matrix, b.extent);
}

/** Whether the upright cylinder meets the turned box. */
bool IsHit(const AACylinder& a, const OBB& b) {
    return HitCylinderOBB(a.center, a.radius, a.height, b.matrix, b.extent);
}

/** Whether the upright cylinder meets the elliptic cylinder. */
bool IsHit(const AACylinder& a, const Ellipse& b) {
    math::Vec3 top = a.center;
    top.set_y(a.center.get_y() + a.height);
    return HitEllipsePoint(b.matrix, b.radiusX + a.radius, a.radius + b.radiusZ, a.height + b.height, top);
}

/** Whether two boxes turned about y meet. */
bool IsHit(const YAOBB& a, const YAOBB& b) {
    return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix);
}

/** Whether the box turned about y meets the turned box. */
bool IsHit(const YAOBB& a, const OBB& b) {
    return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix);
}

/** Whether the box turned about y meets the elliptic cylinder. */
bool IsHit(const YAOBB& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.GetCenter());
}

/** Whether two turned boxes meet. */
bool IsHit(const OBB& a, const OBB& b) {
    return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix);
}

/** Whether the turned box meets the elliptic cylinder. */
bool IsHit(const OBB& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.GetCenter());
}

/** Whether two elliptic cylinders meet. */
bool IsHit(const Ellipse& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, math::Vec3(a.matrix._m.val[3]));
}

// CalcPush: whether the two shapes meet, and in `push` how far they must move apart. Only these pairs push
// characters.

/** The push between a box without rotation and an upright cylinder, seen from the cylinder. */
bool CalcPush(const AABB& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderAABB(b.center, b.radius, b.height, a.center, a.extent, push);
}

/** The push between an upright cylinder and a box without rotation, seen from the box. */
bool CalcPush(const AACylinder& a, const AABB& b, math::Vec3& push) {
    bool hit = CalcPush(b, a, push);
    push.Set(-push.get_x(), -push.get_y(), -push.get_z());
    return hit;
}

/** The push that takes the upright cylinder `a` out of the upright cylinder `b`. */
bool CalcPush(const AACylinder& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderCylinder(a.center, a.radius, a.height, b.center, b.radius, b.height, push);
}

/** The next pair the other way round: the opposite push. */
bool CalcPush(const AACylinder& a, const YAOBB& b, math::Vec3& push) {
    bool hit = CalcPush(b, a, push);
    push.Set(-push.get_x(), -push.get_y(), -push.get_z());
    return hit;
}

/** The push between a box turned about y and an upright cylinder, seen from the cylinder. */
bool CalcPush(const YAOBB& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderYAOBB(b.center, b.radius, b.height, a.matrix, a.extent, push);
}

/** Fills `dispatcher` with every IsHit above, for both argument orders. */
void RegisterHitTests(util::TypeDispatcher<bool>& dispatcher) {
    dispatcher.addfunc_both<Sphere, Point>(IsHit);
    dispatcher.addfunc_both<Segment, Point>(IsHit);
    dispatcher.addfunc_both<AABB, Point>(IsHit);
    dispatcher.addfunc_both<AACylinder, Point>(IsHit);
    dispatcher.addfunc_both<YAOBB, Point>(IsHit);
    dispatcher.addfunc_both<OBB, Point>(IsHit);
    dispatcher.addfunc_both<Ellipse, Point>(IsHit);
    dispatcher.addfunc_both<Segment, Segment>(IsHit);
    dispatcher.addfunc_both<Segment, Sphere>(IsHit);
    dispatcher.addfunc_both<Segment, AABB>(IsHit);
    dispatcher.addfunc_both<Segment, AACylinder>(IsHit);
    dispatcher.addfunc_both<Segment, YAOBB>(IsHit);
    dispatcher.addfunc_both<Segment, OBB>(IsHit);
    dispatcher.addfunc_both<Segment, Ellipse>(IsHit);
    dispatcher.addfunc_both<Sphere, Sphere>(IsHit);
    dispatcher.addfunc_both<Sphere, AABB>(IsHit);
    dispatcher.addfunc_both<Sphere, AACylinder>(IsHit);
    dispatcher.addfunc_both<Sphere, YAOBB>(IsHit);
    dispatcher.addfunc_both<Sphere, OBB>(IsHit);
    dispatcher.addfunc_both<Sphere, Ellipse>(IsHit);
    dispatcher.addfunc_both<AABB, AABB>(IsHit);
    dispatcher.addfunc_both<AABB, AACylinder>(IsHit);
    dispatcher.addfunc_both<AABB, YAOBB>(IsHit);
    dispatcher.addfunc_both<AABB, OBB>(IsHit);
    dispatcher.addfunc_both<AABB, Ellipse>(IsHit);
    dispatcher.addfunc_both<AACylinder, AACylinder>(IsHit);
    dispatcher.addfunc_both<AACylinder, YAOBB>(IsHit);
    dispatcher.addfunc_both<AACylinder, OBB>(IsHit);
    dispatcher.addfunc_both<AACylinder, Ellipse>(IsHit);
    dispatcher.addfunc_both<YAOBB, YAOBB>(IsHit);
    dispatcher.addfunc_both<YAOBB, OBB>(IsHit);
    dispatcher.addfunc_both<YAOBB, Ellipse>(IsHit);
    dispatcher.addfunc_both<OBB, OBB>(IsHit);
    dispatcher.addfunc_both<OBB, Ellipse>(IsHit);
    dispatcher.addfunc_both<Ellipse, Ellipse>(IsHit);
}

/**
 * Registers the tests that also give the push out of the other shape (StartGame). The name is invented after
 * RegisterHitTests.
 */
void RegisterPushTests(util::TypeDispatcher<bool, math::Vec3&>& dispatcher) {
    dispatcher.addfunc_single<AABB, AACylinder>(CalcPush);
    dispatcher.addfunc_single<AACylinder, AABB>(CalcPush);
    dispatcher.addfunc_both<AACylinder, AACylinder>(CalcPush);
    dispatcher.addfunc_single<AACylinder, YAOBB>(CalcPush);
    dispatcher.addfunc_single<YAOBB, AACylinder>(CalcPush);
}

}  // namespace shape
}  // namespace collision
