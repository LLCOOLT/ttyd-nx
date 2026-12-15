// The geometry behind the shape hit tests, built on math::Vec3's and math::Mtx43's NEON operations.

#include "collision/shape/shape.h"
#include "fake.h"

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
// products with the segment, widened by `epsilon`). Not static: an internal function gets its
// reference arguments promoted to values (ArgumentPromotion), which loads `extent` before the fabs.
inline bool HitSegmentCenteredBox(const math::Vec3& mid, const math::Vec3& half, const math::Vec3& extent,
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

// `v` clamped to [0, 1].
static inline f32 Clamp01(f32 v) { return v < 0.0f ? 0.0f : std::min(v, 1.0f); }

// The axes of an axis-aligned box: one identity matrix, copied on first use and shared by the AABB
// tests.
static inline const math::Mtx43& AxisAlignedFrame() {
    static const math::Mtx43 s_Frame(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return s_Frame;
}

// The row `axis` of `matrix` (one of the box's local axes).
static inline math::Vec3 BoxAxis(const math::Mtx43& matrix, s32 axis) { return math::Vec3(matrix._m.val[axis]); }

// `v` clamped to [-extent, extent].
static inline f32 ClampToExtent(f32 v, f32 extent) {
    f32 clamped = v <= extent ? v : extent;
    return -extent <= clamped ? clamped : -extent;
}

// The distance of `d` along `axis`, clamped to [-extent, extent].
static inline f32 BoxAxisDistance(const math::Vec3& axis, const math::Vec3& d, f32 extent) {
    math::Vec3 m(vmulq_f32(axis._v, d._v));
    f32 dist = m.get_x() + axis.get_y() * d.get_y() + axis.get_z() * d.get_z();
    if (dist > extent) {
        dist = extent;
    }
    if (dist < -extent) {
        dist = -extent;
    }
    return dist;
}

// The point of the box (half extents `extent`, centre `center`, axes the rows of `matrix`) closest to `p`.
// The matrix comes first: argument promotion loads the arguments at the call in parameter order, so the
// rows load before `p` and `center` and rank lower in Reassociate, which puts each axis on the left of
// its products as main has them.
static inline math::Vec3 ClosestPointOnBox(const math::Mtx43& matrix, const math::Vec3& p, const math::Vec3& center,
                                           const math::Vec3& extent) {
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    math::Vec3 d = p - center;
    math::Vec3 axis2 = BoxAxis(matrix, 2);
    f32 qx = center.get_x();
    f32 qy = center.get_y();
    f32 qz = center.get_z();
    f32 dist = BoxAxisDistance(axis0, d, extent.get_x());
    qx += dist * axis0.get_x();
    qy += dist * axis0.get_y();
    qz += dist * axis0.get_z();
    dist = BoxAxisDistance(axis1, d, extent.get_y());
    qx += dist * axis1.get_x();
    qy += dist * axis1.get_y();
    qz += dist * axis1.get_z();
    dist = BoxAxisDistance(axis2, d, extent.get_z());
    qx += dist * axis2.get_x();
    qy += dist * axis2.get_y();
    qz += dist * axis2.get_z();
    return math::Vec3(qx, qy, qz);
}

// The point of the cylinder's axis (from `center` up by `height`) closest to `p`.
static inline math::Vec3 ClosestPointOnAxis(const math::Vec3& center, f32 height, const math::Vec3& p) {
    math::Vec3 top(center.get_x(), center.get_y() + height, center.get_z());
    math::Vec3 axis = top - center;
    f32 t = std::min(std::max((p - center).Dot(axis) / axis.Dot(axis), 0.0f), 1.0f);
    return math::Vec3(nn::util::neon::VectorSetLanes(center.get_x() + t * axis.get_x(), center.get_y() + t * axis.get_y(),
                                                     center.get_z() + t * axis.get_z()));
}

// The half height of the box (half extents `extent`, axes the rows of `matrix`) along its y axis.
static inline f32 BoxHalfHeight(const math::Mtx43& matrix, const math::Vec3& extent) {
    math::Vec3 axisY = BoxAxis(matrix, 1);
    return extent.get_z() * std::fabs(axisY.get_z()) + extent.get_x() * std::fabs(axisY.get_x()) +
           extent.get_y() * std::fabs(axisY.get_y());
}

// The squared distance between the closest points of the segments p1-q1 and p2-q2, which lie at
// the fractions `s` and `t` along them.
static inline f32 ClosestSegmentSegment(const math::Vec3& p1, const math::Vec3& q1, const math::Vec3& p2,
                                        const math::Vec3& q2, f32& s, f32& t) {
    math::Vec3 d1 = q1 - p1;
    math::Vec3 d2 = q2 - p2;
    math::Vec3 r = p1 - p2;
    f32 a = d1.Dot(d1);
    f32 e = d2.Dot(d2);
    if (a <= 1.0e-4f && e <= 1.0e-4f) {
        s = 0.0f;
        t = 0.0f;
        // Assigned copies: operator= clears lane 3 before the dot products, as main does.
        math::Vec3 diff;
        diff = r;
        return diff.Dot(diff);
    }
    f32 f = d2.Dot(r);
    if (a <= 1.0e-4f) {
        s = 0.0f;
        t = Clamp01(f / e);
    } else {
        f32 c = d1.Dot(r);
        if (e <= 1.0e-4f) {
            t = 0.0f;
            s = Clamp01(-c / a);
        } else {
            f32 b = d1.Dot(d2);
            f32 denom = a * e - b * b;
            s = denom != 0.0f ? Clamp01((b * f - c * e) / denom) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = Clamp01(-c / a);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = Clamp01((b - c) / a);
            }
        }
    }
    math::Vec3 c1;
    c1 = p1 + d1 * s;
    math::Vec3 c2;
    c2 = p2 + d2 * t;
    return (c1 - c2).LengthSquared();
}

// The tops of the two upright cylinders' axes.
static inline math::Vec3 CylinderTop(const math::Vec3& center, f32 height) {
    math::Vec3 top = center;
    top.set_y(center.get_y() + height);
    return top;
}

// 0x7100227c00
bool HitSegmentBox(const math::Vec3& start, const math::Vec3& end, const math::Vec3& extent, const math::Vec3& center,
                   const math::Mtx43& matrix) {
    math::Vec3 localStart = start - center;
    math::Vec3 localEnd = end - center;
    math::Mtx43 inverse = matrix;
    inverse.Transpose();
    // The transform written out (Mtx43::Transform is out of line until the link): inline in the compile,
    // Reassociate keeps `e + s` as written (regsolve, irtarget: main adds e, s).
    math::Vec3 s;
    s = math::Vec3(nn::util::neon::VectorTransform(localStart._v, inverse._m));
    math::Vec3 e;
    e = math::Vec3(nn::util::neon::VectorTransform(localEnd._v, inverse._m));
    math::Vec3 mid = (e + s) * 0.5f;
    math::Vec3 half = e - mid;
    return HitSegmentCenteredBox(mid, half, extent, 1.0e-4f);
}

// 0x7100227d80
bool HitSegmentSphere(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center, const f32& radius) {
    if (start.get_x() < center.get_x() - radius && end.get_x() < center.get_x() - radius) {
        return false;
    }
    if (start.get_x() > center.get_x() + radius && end.get_x() > center.get_x() + radius) {
        return false;
    }
    f32 cy = center.get_y();
    if (start.get_y() < cy - radius && end.get_y() < cy - radius) {
        return false;
    }
    if (start.get_y() > cy + radius && end.get_y() > cy + radius) {
        return false;
    }
    f32 cz = center.get_z();
    if (start.get_z() < cz - radius && end.get_z() < cz - radius) {
        return false;
    }
    if (start.get_z() > cz + radius && end.get_z() > cz + radius) {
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

// 0x7100227ec0
bool HitSegmentCylinder(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center, f32 radius,
                        f32 height) {
    math::Vec3 d = CylinderTop(center, height) - center;
    if (d.get_y() < 1.0e-5f) {
        d.set_y(1.0e-5f);
    }
    math::Vec3 m = start - center;
    math::Vec3 n = end - start;
    f32 md = m.Dot(d);
    f32 nd = n.Dot(d);
    if (md < 0.0f && md + nd < 0.0f) {
        return false;
    }
    f32 dd = d.Dot(d);
    if (dd < md && dd < md + nd) {
        return false;
    }
    f32 nn = n.Dot(n);
    f32 a = dd * nn - nd * nd;
    f32 k = m.Dot(m) - radius * radius;
    f32 c = dd * k - md * md;
    if (std::fabs(a) < 1.0e-5f) {
        return !(c > 0.0f);
    }
    f32 mn = m.Dot(n);
    f32 b = dd * mn - md * nd;
    f32 discriminant = b * b - a * c;
    if (discriminant < 0.0f) {
        return false;
    }
    f32 root = std::sqrt(discriminant);
    f32 t = (-b - root) / a;
    if (t > 1.0f) {
        return false;
    }
    if ((root - b) / a < 0.0f) {
        return false;
    }
    f32 axial = md + nd * t;
    f32 base;
    f32 offset;
    if (axial < 0.0f) {
        // Past the bottom cap: test against its plane.
        if (nd <= 0.0f) {
            return false;
        }
        f32 s = -md / nd;
        base = k;
        offset = s * (s * nn + mn * 2.0f);
    } else if (axial > dd) {
        // Past the top cap.
        if (nd >= 0.0f) {
            return false;
        }
        f32 s = (dd - md) / nd;
        f32 q = mn - nd;
        base = (dd + k) - (md + md);
        offset = (s * nn + (q + q)) * s;
    } else {
        return 0.0f <= t && t <= 1.0f;
    }
    if (base + offset <= 0.0f) {
        return true;
    }
    return 0.0f <= t && t <= 1.0f;
}

// 0x7100228120
bool HitCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                     const math::Vec3& extent) {
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    math::Vec3 closest = ClosestPointOnBox(AxisAlignedFrame(), point, boxCenter, extent);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_z() * d.get_z() + d.get_x() * d.get_x() + d.get_y() * d.get_y()) > radius * radius) {
        return false;
    }
    f32 halfHeight = height * 0.5f;
    return !(std::fabs(halfHeight + center.get_y() - boxCenter.get_y()) > halfHeight + extent.get_y());
}

// 0x71002283d0
bool CalcPushCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                          const math::Vec3& extent, math::Vec3& push) {
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    math::Vec3 closest = ClosestPointOnBox(AxisAlignedFrame(), point, boxCenter, extent);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_z() * d.get_z() + d.get_x() * d.get_x() + d.get_y() * d.get_y()) > radius * radius) {
        return false;
    }
    f32 halfHeight = height * 0.5f;
    f32 gap = std::fabs(halfHeight + center.get_y() - boxCenter.get_y());
    f32 reach = halfHeight + extent.get_y();
    if (gap <= reach) {
        f32 distance = std::sqrt(std::fabs(d.get_x() * d.get_x() + d.get_z() * d.get_z()));
        math::Vec3 dir(boxCenter.get_x() - center.get_x(), 0.0f, boxCenter.get_z() - center.get_z());
        if (dir.LengthSquared() != 0.0f) {
            dir.Normalize();
        }
        push = dir * (radius - distance);
    }
    return gap <= reach;
}

// 0x7100228760
bool HitCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                      const math::Vec3& extent) {
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    math::Vec3 closest = ClosestPointOnBox(matrix, point, boxCenter, extent);
    math::Vec3 d = closest - point;
    if (!(std::fabs(d.get_z() * d.get_z() + d.get_x() * d.get_x() + d.get_y() * d.get_y()) < radius * radius)) {
        return false;
    }
    f32 halfHeight = height * 0.5f;
    return std::fabs(halfHeight + center.get_y() - boxCenter.get_y()) < halfHeight + BoxHalfHeight(matrix, extent);
}

// 0x7100228960
bool CalcPushCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                           const math::Vec3& extent, math::Vec3& push) {
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    math::Vec3 closest = ClosestPointOnBox(matrix, point, boxCenter, extent);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_z() * d.get_z() + d.get_x() * d.get_x() + d.get_y() * d.get_y()) > radius * radius) {
        return false;
    }
    f32 halfHeight = height * 0.5f;
    f32 gap = std::fabs(halfHeight + center.get_y() - boxCenter.get_y());
    f32 reach = halfHeight + BoxHalfHeight(matrix, extent);
    if (gap <= reach) {
        f32 distance = std::sqrt(std::fabs(d.get_x() * d.get_x() + d.get_z() * d.get_z()));
        push = d;
        math::Vec3 dir = d;
        if (d.LengthSquared() < 0.01f) {
            // The axis runs through the box: push away from its centre instead.
            dir = math::Vec3(boxCenter.get_x() - center.get_x(), 0.0f, boxCenter.get_z() - center.get_z());
        }
        dir.set_y(0.0f);
        if (dir.LengthSquared() != 0.0f) {
            dir.Normalize();
        }
        push = dir * (radius - distance);
    }
    return gap <= reach;
}

// 0x7100228c90
bool HitCylinderOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                    const math::Vec3& extent) {
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    // The point of the cylinder's axis closest to the box's centre.
    math::Vec3 top(center.get_x(), center.get_y() + height, center.get_z());
    math::Vec3 axis = top - center;
    f32 t = (boxCenter - center).Dot(axis) / axis.Dot(axis);
    t = std::min(std::max(t, 0.0f), 1.0f);
    math::Vec3 point(center.get_x() + t * axis.get_x(), center.get_y() + t * axis.get_y(),
                     center.get_z() + t * axis.get_z());
    math::Vec3 closest = ClosestPointOnBox(matrix, point, boxCenter, extent);
    f32 dx = closest.get_x() - point.get_x();
    f32 dz = closest.get_z() - point.get_z();
    if (radius * radius < std::fabs(dx * dx + dz * dz)) {
        return false;
    }
    f32 halfHeight = height * 0.5f;
    math::Vec3 middle(center.get_x(), center.get_y() + halfHeight, center.get_z());
    if (halfHeight + BoxHalfHeight(matrix, extent) < std::fabs(middle.get_y() - boxCenter.get_y())) {
        return false;
    }
    // Separate along each of the box's axes, onto which the cylinder projects its radius twice
    // (its x and z) and its half height.
    const f32 boxReach[3] = {extent.get_x(), extent.get_y(), extent.get_z()};
    for (s32 i = 0; i < 3; i++) {
        math::Vec3 axis = BoxAxis(matrix, i);
        f32 reach = boxReach[i] + std::fabs(axis.get_z()) * radius + std::fabs(axis.get_x()) * radius +
                    halfHeight * std::fabs(axis.get_y());
        if (reach < std::fabs(middle.Dot(axis) - boxCenter.Dot(axis))) {
            return false;
        }
    }
    return true;
}

// 0x7100228f90
bool HitBoxBox(const math::Vec3& extentA, const math::Vec3& centerA, const math::Mtx43& matrixA,
               const math::Vec3& extentB, const math::Vec3& centerB, const math::Mtx43& matrixB) {
    // Separating axes: the first box's three axes, the second's three and the nine cross products,
    // with the second box expressed in the first one's frame and its rotation widened by an
    // epsilon against parallel edges.
    const f32 a[3] = {extentA.get_x(), extentA.get_y(), extentA.get_z()};
    const f32 b[3] = {extentB.get_x(), extentB.get_y(), extentB.get_z()};
    f32 r[3][3];
    f32 absR[3][3];
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++) {
            r[i][j] = BoxAxis(matrixA, i).Dot(BoxAxis(matrixB, j));
            absR[i][j] = std::fabs(r[i][j]) + 1.0e-4f;
        }
    }
    math::Vec3 offset = centerB - centerA;
    const f32 t[3] = {BoxAxis(matrixA, 0).Dot(offset), BoxAxis(matrixA, 1).Dot(offset),
                      BoxAxis(matrixA, 2).Dot(offset)};

    for (s32 i = 0; i < 3; i++) {
        if (std::fabs(t[i]) > a[i] + absR[i][2] * b[2] + absR[i][0] * b[0] + absR[i][1] * b[1]) {
            return false;
        }
    }
    for (s32 j = 0; j < 3; j++) {
        if (std::fabs(r[0][j] * t[0] + r[1][j] * t[1] + r[2][j] * t[2]) >
            b[j] + absR[2][j] * a[2] + absR[0][j] * a[0] + absR[1][j] * a[1]) {
            return false;
        }
    }
    for (s32 i = 0; i < 3; i++) {
        s32 i1 = (i + 1) % 3;
        s32 i2 = (i + 2) % 3;
        for (s32 j = 0; j < 3; j++) {
            s32 j1 = (j + 1) % 3;
            s32 j2 = (j + 2) % 3;
            f32 ra = a[i1] * absR[i2][j] + a[i2] * absR[i1][j];
            f32 rb = b[j1] * absR[i][j2] + b[j2] * absR[i][j1];
            if (std::fabs(t[i2] * r[i1][j] - t[i1] * r[i2][j]) > ra + rb) {
                return false;
            }
        }
    }
    return true;
}

// 0x7100229480
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool HitSphereAABB(const math::Vec3& center, const f32& radius, const math::Vec3& boxCenter, math::Vec3 extent) {
    if ((boxCenter - center).LengthSquared() < radius * radius) {
        return true;
    }
    math::Vec3 diff;
    diff = ClosestPointOnBox(AxisAlignedFrame(), center, boxCenter, extent) - center;
    return diff.LengthSquared() < radius * radius;
}

// 0x71002296a0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool HitSphereBox(const math::Vec3& center, const f32& radius, math::Vec3 extent, const math::Vec3& boxCenter,
                  const math::Mtx43& matrix) {
    if ((boxCenter - center).LengthSquared() < radius * radius) {
        return true;
    }
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 d = center;
    d -= boxCenter;
    f32 dist0 = d.get_x() * axis0.get_x() + d.get_y() * axis0.get_y() + d.get_z() * axis0.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 qx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 qy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 qz = boxCenter.get_z() + dist0 * axis0.get_z();
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    f32 dist1 = d.get_x() * axis1.get_x() + d.get_y() * axis1.get_y() + d.get_z() * axis1.get_z();
    if (dist1 > extent.get_y()) {
        dist1 = extent.get_y();
    }
    if (dist1 < -extent.get_y()) {
        dist1 = -extent.get_y();
    }
    qx += dist1 * axis1.get_x();
    qy += dist1 * axis1.get_y();
    qz += dist1 * axis1.get_z();
    math::Vec3 axis2 = BoxAxis(matrix, 2);
    f32 dist2 = d.get_x() * axis2.get_x() + d.get_y() * axis2.get_y() + d.get_z() * axis2.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    qx += dist2 * axis2.get_x();
    qy += dist2 * axis2.get_y();
    qz += dist2 * axis2.get_z();
    math::Vec3 diff;
    diff = math::Vec3(qx, qy, qz) - center;
    return diff.LengthSquared() < radius * radius;
}

// 0x7100229800
bool HitCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB, f32 radiusB,
                         f32 heightB) {
    f32 s;
    f32 t;
    f32 distanceSquared =
        ClosestSegmentSegment(centerA, CylinderTop(centerA, heightA), centerB, CylinderTop(centerB, heightB), s, t);
    // The axes meet only end to end: one cylinder stands on the other.
    if ((s == 0.0f && t == 1.0f) || (s == 1.0f && t == 0.0f)) {
        return false;
    }
    f32 reach = radiusA + radiusB;
    return distanceSquared < reach * reach;
}

// 0x7100229a20
bool CalcPushCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB,
                              f32 radiusB, f32 heightB, math::Vec3& push) {
    f32 s;
    f32 t;
    f32 distanceSquared =
        ClosestSegmentSegment(centerA, CylinderTop(centerA, heightA), centerB, CylinderTop(centerB, heightB), s, t);
    if ((s == 0.0f && t == 1.0f) || (s == 1.0f && t == 0.0f)) {
        return false;
    }
    f32 reach = radiusA + radiusB;
    // FAKE: keep centerB.x out of ClosestSegmentSegment's (p1 - p2) CSE so push.x stays a scalar fsub.
    f32 bx = centerB.get_x();
    FAKE_VALUE_FP(bx);
    if (!(distanceSquared < reach * reach)) {
        return false;
    }
    push = math::Vec3(centerA.get_x() - bx, 0.0f, centerA.get_z() - centerB.get_z());
    f32 distance = std::sqrt(push.LengthSquared());
    f32 pushLength = reach - distance;
    math::Vec3 dir = push;
    dir.set_y(0.0f);
    if (dir.LengthSquared() != 0.0f) {
        dir.set_z(push.get_z());
        dir.Normalize();
    }
    dir.set_x(pushLength * dir.get_x());
    dir.set_z(pushLength * dir.get_z());
    push = dir;
    return true;
}

}  // namespace shape
}  // namespace collision

