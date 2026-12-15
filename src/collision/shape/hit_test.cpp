#include "collision/shape/shape.h"
#include "fake.h"

#include <cmath>

namespace collision {
namespace shape {

// The point `p` in the box's local frame: the rotation part of `matrix`, transposed, applied to
// `p - center`.
static inline math::Vec3 ToBoxSpace(const math::Mtx43& matrix, const math::Vec3& center, const math::Vec3& p) {
    math::Vec3 d = p - center;
    math::Mtx43 inverse = matrix;
    inverse.Transpose();
    return inverse.Transform(d);
}

// Whether `p` lies in the elliptic cylinder with the frame `matrix`, the radii `radiusX` and
// `radiusZ` and the height `height`.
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

// 0x71008cce10
bool IsHit(const Sphere& a, const Point& b) {
    math::Vec3 pos = b.pos;
    f32 r = a.radius;
    f32 cx = a.center.get_x();
    f32 cy = a.center.get_y();
    f32 cz = a.center.get_z();
    math::Vec3 d(cx - pos.get_x(), cy - pos.get_y(), cz - pos.get_z());
    return d.LengthSquared() < r * r;
}

bool IsHit(const Segment& a, const Point& b) { return false; }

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

// 0x71008cdf90
bool IsHit(const AACylinder& a, const Point& b) {
    const math::Vec3& bottom = a.center;
    f32 lengthSquared = a.height * a.height;
    math::Vec3 top = bottom;
    top.set_y(a.height + bottom.get_y());
    f32 ax = top.get_x() - bottom.get_x();
    f32 ay = top.get_y() - bottom.get_y();
    f32 az = top.get_z() - bottom.get_z();
    math::Vec3 d = b.pos - bottom;
    f32 t = ax * d.get_x() + ay * d.get_y() + az * (b.pos.get_z() - bottom.get_z());
    if (t < 0.0f || t > lengthSquared) {
        return false;
    }
    f32 radius = a.radius;
    register f32 radiusSquared asm("s4") = radius * radius;
    FAKE_VALUE_FP(radiusSquared);
    register f32 dy2 asm("s3") = d.get_y() * d.get_y();
    FAKE_VALUE_FP(dy2);
    f32 xy = d.get_x() * d.get_x() + dy2;
    f32 dz = b.pos.get_z() - bottom.get_z();
    f32 z2 = dz * dz;
    register f32 t2 asm("s2") = t * t;
    FAKE_VALUE_FP(t2);
    f32 tt = t2 / lengthSquared;
    f32 distanceSquared = xy + z2 - tt;
    if (distanceSquared > radiusSquared) {
        return false;
    }
    return true;
}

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

bool IsHit(const Ellipse& a, const Point& b) { return HitEllipsePoint(a.matrix, a.radiusX, a.radiusZ, a.height, b.pos); }

bool IsHit(const Segment& a, const Segment& b) { return false; }

bool IsHit(const Segment& a, const Sphere& b) { return HitSegmentSphere(a.start, a.end, b.center, b.radius); }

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

bool IsHit(const Segment& a, const AACylinder& b) {
    return HitSegmentCylinder(a.start, a.end, b.center, b.radius, b.height);
}

bool IsHit(const Segment& a, const YAOBB& b) {
    // FAKE: binding `end` and copying the extent by its vector give main's register and stack order.
    const math::Vec3& end = a.end;
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, end, math::Vec3(b.extent._v), center, b.matrix);
}

bool IsHit(const Segment& a, const OBB& b) {
    // FAKE: as above.
    const math::Vec3& end = a.end;
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, end, math::Vec3(b.extent._v), center, b.matrix);
}

bool IsHit(const Segment& a, const Ellipse& b) { return false; }

bool IsHit(const Sphere& a, const Sphere& b) {
    f32 lengthSquared = (b.center - a.center).LengthSquared();
    f32 radius = a.radius + b.radius;
    return lengthSquared < radius * radius;
}

bool IsHit(const Sphere& a, const AABB& b) { return HitSphereAABB(a.center, a.radius, b.center, b.extent); }

// 0x71008cf780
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
    // FAKE: the branch hint makes the early-out edges cold enough that block placement lays the
    // `return true` block out right before the shared epilogue, as main.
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

bool IsHit(const Sphere& a, const YAOBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.matrix);
}

bool IsHit(const Sphere& a, const OBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.matrix);
}

bool IsHit(const Sphere& a, const Ellipse& b) { return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.center); }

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

bool IsHit(const AABB& a, const AACylinder& b) {
    return HitCylinderAABB(b.center, b.radius, b.height, a.center, a.extent);
}

bool IsHit(const AABB& a, const YAOBB& b) {
    // FAKE: binding `center` first gives main's register order.
    const math::Vec3& center = a.center;
    math::Mtx43 rotation;
    math::Vec3 boxCenter = b.GetCenter();
    rotation = math::Mtx43::Identity();
    return HitBoxBox(b.extent, boxCenter, b.matrix, a.extent, center, rotation);
}

bool IsHit(const AABB& a, const OBB& b) {
    // FAKE: as above.
    const math::Vec3& center = a.center;
    math::Mtx43 rotation;
    math::Vec3 boxCenter = b.GetCenter();
    rotation = math::Mtx43::Identity();
    return HitBoxBox(b.extent, boxCenter, b.matrix, a.extent, center, rotation);
}

bool IsHit(const AABB& a, const Ellipse& b) { return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.center); }

bool IsHit(const AACylinder& a, const AACylinder& b) {
    return HitCylinderCylinder(a.center, a.radius, a.height, b.center, b.radius, b.height);
}

bool IsHit(const AACylinder& a, const YAOBB& b) { return HitCylinderYAOBB(a.center, a.radius, a.height, b.matrix, b.extent); }

bool IsHit(const AACylinder& a, const OBB& b) { return HitCylinderOBB(a.center, a.radius, a.height, b.matrix, b.extent); }

bool IsHit(const AACylinder& a, const Ellipse& b) {
    math::Vec3 top = a.center;
    top.set_y(a.center.get_y() + a.height);
    return HitEllipsePoint(b.matrix, b.radiusX + a.radius, a.radius + b.radiusZ, a.height + b.height, top);
}

bool IsHit(const YAOBB& a, const YAOBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix); }

bool IsHit(const YAOBB& a, const OBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix); }

bool IsHit(const YAOBB& a, const Ellipse& b) { return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.GetCenter()); }

bool IsHit(const OBB& a, const OBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.matrix, b.extent, b.GetCenter(), b.matrix); }

bool IsHit(const OBB& a, const Ellipse& b) { return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, a.GetCenter()); }

bool IsHit(const Ellipse& a, const Ellipse& b) {
    return HitEllipsePoint(b.matrix, b.radiusX, b.radiusZ, b.height, math::Vec3(a.matrix._m.val[3]));
}

bool CalcPush(const AABB& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderAABB(b.center, b.radius, b.height, a.center, a.extent, push);
}

bool CalcPush(const AACylinder& a, const AABB& b, math::Vec3& push) {
    bool hit = CalcPush(b, a, push);
    push.Set(-push.get_x(), -push.get_y(), -push.get_z());
    return hit;
}

bool CalcPush(const AACylinder& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderCylinder(a.center, a.radius, a.height, b.center, b.radius, b.height, push);
}

bool CalcPush(const AACylinder& a, const YAOBB& b, math::Vec3& push) {
    bool hit = CalcPush(b, a, push);
    push.Set(-push.get_x(), -push.get_y(), -push.get_z());
    return hit;
}

bool CalcPush(const YAOBB& a, const AACylinder& b, math::Vec3& push) {
    return CalcPushCylinderYAOBB(b.center, b.radius, b.height, a.matrix, a.extent, push);
}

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

}  // namespace shape
}  // namespace collision

// FAKE: main (0x71003275e0) fills the push table with these five calls. Until it is decompiled,
// explicit instantiations emit the same members.
template void util::TypeDispatcher<bool, math::Vec3&>::addfunc_single(
    bool (*)(const collision::shape::AABB&, const collision::shape::AACylinder&, math::Vec3&));
template void util::TypeDispatcher<bool, math::Vec3&>::addfunc_single(
    bool (*)(const collision::shape::AACylinder&, const collision::shape::AABB&, math::Vec3&));
template void util::TypeDispatcher<bool, math::Vec3&>::addfunc_both(
    bool (*)(const collision::shape::AACylinder&, const collision::shape::AACylinder&, math::Vec3&));
template void util::TypeDispatcher<bool, math::Vec3&>::addfunc_single(
    bool (*)(const collision::shape::AACylinder&, const collision::shape::YAOBB&, math::Vec3&));
template void util::TypeDispatcher<bool, math::Vec3&>::addfunc_single(
    bool (*)(const collision::shape::YAOBB&, const collision::shape::AACylinder&, math::Vec3&));
