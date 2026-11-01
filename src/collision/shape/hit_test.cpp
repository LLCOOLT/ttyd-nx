#include "collision/shape/shape.h"

#include <cmath>

// The hit tests are built on math::Vec3's NEON operations, so they are compiled once
// include/math/vector.h is present.
#if COLLISION_HAS_VEC3

namespace collision {
namespace shape {

bool IsHit(const Sphere& a, const Point& b) {
    math::Vec3 pos = b.pos;
    math::Vec3 d(a.center.get_x() - pos.get_x(), a.center.get_y() - pos.get_y(), a.center.get_z() - pos.get_z());
    return d.LengthSquared() < a.radius * a.radius;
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

bool IsHit(const Segment& a, const Segment& b) { return false; }

bool IsHit(const Segment& a, const Ellipse& b) { return false; }

bool IsHit(const Sphere& a, const Sphere& b) {
    f32 lengthSquared = (b.center - a.center).LengthSquared();
    f32 radius = a.radius + b.radius;
    return lengthSquared < radius * radius;
}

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

bool IsHit(const AACylinder& a, const Point& b) {
    const math::Vec3& bottom = a.center;
    math::Vec3 top = bottom;
    top.set_y(bottom.get_y() + a.height);
    math::Vec3 axis = top - bottom;
    math::Vec3 d = b.pos - bottom;
    f32 lengthSquared = a.height * a.height;
    f32 t = axis.get_x() * d.get_x() + axis.get_y() * d.get_y() + axis.get_z() * d.get_z();
    if (t < 0.0f || t > lengthSquared) {
        return false;
    }
    f32 distanceSquared = d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z() - t * t / lengthSquared;
    if (distanceSquared > a.radius * a.radius) {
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

bool IsHit(const Segment& a, const Sphere& b) { return HitSegmentSphere(a.start, a.end, b.center, b.radius); }

bool IsHit(const Segment& a, const AACylinder& b) {
    return HitSegmentCylinder(a.start, a.end, b.center, b.radius, b.height);
}

bool IsHit(const Segment& a, const YAOBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, a.end, b.extent, center, b.axis);
}

bool IsHit(const Segment& a, const OBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSegmentBox(a.start, a.end, b.extent, center, b.axis);
}

bool IsHit(const Sphere& a, const AABB& b) { return HitSphereAABB(a.center, a.radius, b.center, b.extent); }

bool IsHit(const Sphere& a, const YAOBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.axis);
}

bool IsHit(const Sphere& a, const OBB& b) {
    math::Vec3 center = b.GetCenter();
    return HitSphereBox(a.center, a.radius, b.extent, center, b.axis);
}

bool IsHit(const AABB& a, const AACylinder& b) {
    return HitCylinderAABB(b.center, b.radius, b.height, a.center, a.extent);
}

bool IsHit(const AACylinder& a, const AACylinder& b) {
    return HitCylinderCylinder(a.center, a.radius, a.height, b.center, b.radius, b.height);
}

bool IsHit(const AACylinder& a, const YAOBB& b) { return HitCylinderYAOBB(a.center, a.radius, a.height, b.axis, b.extent); }

bool IsHit(const AACylinder& a, const OBB& b) { return HitCylinderOBB(a.center, a.radius, a.height, b.axis, b.extent); }

bool IsHit(const YAOBB& a, const YAOBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.axis, b.extent, b.GetCenter(), b.axis); }

bool IsHit(const YAOBB& a, const OBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.axis, b.extent, b.GetCenter(), b.axis); }

bool IsHit(const OBB& a, const OBB& b) { return HitBoxBox(a.extent, a.GetCenter(), a.axis, b.extent, b.GetCenter(), b.axis); }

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
    return CalcPushCylinderYAOBB(b.center, b.radius, b.height, a.axis, a.extent, push);
}

}  // namespace shape
}  // namespace collision

#endif


namespace collision {
namespace shape {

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
