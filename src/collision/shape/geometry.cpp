// The geometry behind the shape hit tests, built on math::Vec3's and math::Mtx43's NEON operations.

#include "collision/shape/shape.h"
#include "fake.h"
#include "nn/util/util_Color.h"
#include "nn/util/util_VectorZeroW.h"
#include "util/color.h"

#include <cmath>
#include <typeinfo>

namespace collision {
namespace shape {

// FAKE: start-up's unit emits the shapes' std::type_info first in main, so the hit-test table reaches
// them through the GOT. This list gives them a definition outside that table.
extern const std::type_info* const g_ShapeTypes[] = {
    &typeid(Point), &typeid(Segment), &typeid(Sphere), &typeid(AABB),
    &typeid(AACylinder), &typeid(YAOBB), &typeid(OBB), &typeid(Ellipse),
};

// One channel of a tint: `(c * mul >> shift) + add`, and `full` for a full channel (255). Main computes
// each tint at start-up from the colours above it (unorm8 fixed point: 255 counts as 256).
static inline u8 TintChannel(u8 c, u32 mul, u32 shift, u32 add, u8 full) {
    return c == 0xff ? full : static_cast<u8>(((c * mul) >> shift) + add);
}

// 0x7102504c38..0x7102504cf8: 49 colours built at start-up (_GLOBAL__sub_I_geometry.cpp, 0x7100229e10),
// one const global each. Nothing in main reads them; 1 is nn::util::Color4u8::ConstantWhite, and the
// tints are made from 1 (13, 25, 37) and from 9 to 12 (33 to 36 light, 45 to 48 pale).
// The const matters: each dynamically initialised const global gets an llvm.invariant.start, so
// the tints' channel loads of 9 to 12 are not forwarded from the stores (too many memory defs
// between) but 45 to 48 share 33 to 36's loads (invariant memory), as in main. The
// util::Color4u8 constructor stores each channel by itself, so the tints are byte stores.
const util::Color4u8 g_ShapeColor00(0xff, 0x90, 0x90, 0xff);
const nn::util::Color4u8 g_ShapeColor01 = nn::util::Color4u8::ConstantWhite;
const util::Color4u8 g_ShapeColor02(0x86, 0xb1, 0xd0, 0xff);
const util::Color4u8 g_ShapeColor03(0xbf, 0xbf, 0x73, 0xff);
const util::Color4u8 g_ShapeColor04(0x40, 0x40, 0x40, 0xff);
const util::Color4u8 g_ShapeColor05(0xff, 0x30, 0x30, 0xff);
const util::Color4u8 g_ShapeColor06(0xff, 0x80, 0x20, 0xff);
const util::Color4u8 g_ShapeColor07(0xff, 0xff, 0x10, 0xff);
const util::Color4u8 g_ShapeColor08(0x20, 0xff, 0x20, 0xff);
const util::Color4u8 g_ShapeColor09(0x40, 0x40, 0xff, 0xff);
const util::Color4u8 g_ShapeColor10(0xff, 0x30, 0xff, 0xff);
const util::Color4u8 g_ShapeColor11(0xff, 0x82, 0xbe, 0xff);
const util::Color4u8 g_ShapeColor12(0x12, 0x90, 0x3d, 0xff);
const util::Color4u8 g_ShapeColor13(TintChannel(g_ShapeColor01.r, 1, 1, 128, 0xff), TintChannel(g_ShapeColor01.g, 1, 2, 64, 0x80), TintChannel(g_ShapeColor01.b, 1, 2, 64, 0x80), 0xff);
const util::Color4u8 g_ShapeColor14(0xc3, 0x6c, 0x74, 0xff);
const util::Color4u8 g_ShapeColor15(0xdf, 0x6f, 0x5c, 0xff);
const util::Color4u8 g_ShapeColor16(0xa0, 0x50, 0x50, 0xff);
const util::Color4u8 g_ShapeColor17(0xa0, 0x1c, 0x24, 0xff);
const util::Color4u8 g_ShapeColor18(0xa0, 0x4c, 0x18, 0xff);
const util::Color4u8 g_ShapeColor19(0xa0, 0x98, 0x0c, 0xff);
const util::Color4u8 g_ShapeColor20(0x14, 0x98, 0x18, 0xff);
const util::Color4u8 g_ShapeColor21(0x28, 0x26, 0xc0, 0xff);
const util::Color4u8 g_ShapeColor22(0xa0, 0x1c, 0xc0, 0xff);
const util::Color4u8 g_ShapeColor23(0xa0, 0x4d, 0x8e, 0xff);
const util::Color4u8 g_ShapeColor24(0x0b, 0x55, 0x2d, 0xff);
const util::Color4u8 g_ShapeColor25(TintChannel(g_ShapeColor01.r, 1, 2, 192, 0xff), TintChannel(g_ShapeColor01.g, 7, 5, 8, 0x40), TintChannel(g_ShapeColor01.b, 7, 6, 4, 0x20), 0xff);
const util::Color4u8 g_ShapeColor26(0xe1, 0x2e, 0x1a, 0xff);
const util::Color4u8 g_ShapeColor27(0xef, 0x31, 0x10, 0xff);
const util::Color4u8 g_ShapeColor28(0xd0, 0x16, 0x0b, 0xff);
const util::Color4u8 g_ShapeColor29(0xff, 0x12, 0x09, 0xff);
const util::Color4u8 g_ShapeColor30(0xff, 0x24, 0x07, 0xff);
const util::Color4u8 g_ShapeColor31(0xff, 0x40, 0x05, 0xff);
const util::Color4u8 g_ShapeColor32(0xc8, 0x40, 0x07, 0xff);
const util::Color4u8 g_ShapeColor33(TintChannel(g_ShapeColor09.r, 1, 2, 192, 0xff), TintChannel(g_ShapeColor09.g, 7, 5, 8, 0x40), TintChannel(g_ShapeColor09.b, 7, 6, 4, 0x20), 0xff);
const util::Color4u8 g_ShapeColor34(TintChannel(g_ShapeColor10.r, 1, 2, 192, 0xff), TintChannel(g_ShapeColor10.g, 7, 5, 8, 0x40), TintChannel(g_ShapeColor10.b, 7, 6, 4, 0x20), 0xff);
const util::Color4u8 g_ShapeColor35(TintChannel(g_ShapeColor11.r, 1, 2, 192, 0xff), TintChannel(g_ShapeColor11.g, 7, 5, 8, 0x40), TintChannel(g_ShapeColor11.b, 7, 6, 4, 0x20), 0xff);
const util::Color4u8 g_ShapeColor36(TintChannel(g_ShapeColor12.r, 1, 2, 192, 0xff), TintChannel(g_ShapeColor12.g, 7, 5, 8, 0x40), TintChannel(g_ShapeColor12.b, 7, 6, 4, 0x20), 0xff);
const util::Color4u8 g_ShapeColor37(TintChannel(g_ShapeColor01.r, 5, 4, 176, 0xff), TintChannel(g_ShapeColor01.g, 1, 2, 64, 0xc0), TintChannel(g_ShapeColor01.b, 1, 2, 64, 0xc0), 0xff);
const util::Color4u8 g_ShapeColor38(0xd9, 0x6c, 0x74, 0xff);
const util::Color4u8 g_ShapeColor39(0xeb, 0x6f, 0x5c, 0xff);
const util::Color4u8 g_ShapeColor40(0xc4, 0x50, 0x50, 0xff);
const util::Color4u8 g_ShapeColor41(0xff, 0x7e, 0x7e, 0xff);
const util::Color4u8 g_ShapeColor42(0xff, 0xb0, 0x74, 0xff);
const util::Color4u8 g_ShapeColor43(0xff, 0xff, 0x6a, 0xff);
const util::Color4u8 g_ShapeColor44(0x74, 0xff, 0x74, 0xff);
const util::Color4u8 g_ShapeColor45(TintChannel(g_ShapeColor09.r, 5, 3, 96, 0xff), TintChannel(g_ShapeColor09.g, 5, 3, 96, 0xff), TintChannel(g_ShapeColor09.b, 5, 3, 96, 0xff), 0xff);
const util::Color4u8 g_ShapeColor46(TintChannel(g_ShapeColor10.r, 5, 3, 96, 0xff), TintChannel(g_ShapeColor10.g, 5, 3, 96, 0xff), TintChannel(g_ShapeColor10.b, 5, 3, 96, 0xff), 0xff);
const util::Color4u8 g_ShapeColor47(TintChannel(g_ShapeColor11.r, 5, 3, 96, 0xff), TintChannel(g_ShapeColor11.g, 5, 3, 96, 0xff), TintChannel(g_ShapeColor11.b, 5, 3, 96, 0xff), 0xff);
const util::Color4u8 g_ShapeColor48(TintChannel(g_ShapeColor12.r, 5, 3, 96, 0xff), TintChannel(g_ShapeColor12.g, 5, 3, 96, 0xff), TintChannel(g_ShapeColor12.b, 5, 3, 96, 0xff), 0xff);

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
    if (axial < 0.0f) {
        // Past the bottom cap: test against its plane.
        if (nd <= 0.0f) {
            return false;
        }
        f32 s = -md / nd;
        if (k + s * (2.0f * mn + s * nn) <= 0.0f) {
            return true;
        }
    } else if (axial > dd) {
        // Past the top cap.
        if (nd >= 0.0f) {
            return false;
        }
        f32 s = (dd - md) / nd;
        if (k + dd - 2.0f * md + s * (2.0f * (mn - nd) + s * nn) <= 0.0f) {
            return true;
        }
    }
    return 0.0f <= t && t <= 1.0f;
}

// 0x7100228120
bool HitCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                     const math::Vec3& extent) {
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    const math::Mtx43& matrix = AxisAlignedFrame();
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    math::Vec3 boxDiff = point - boxCenter;
    math::Vec3 axis2 = BoxAxis(matrix, 2);

    math::Vec3 m0(vmulq_f32(axis0._v, boxDiff._v));
    f32 dist0 = m0.get_x() + axis0.get_y() * boxDiff.get_y() + axis0.get_z() * boxDiff.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 qx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 qy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 qz = boxCenter.get_z() + dist0 * axis0.get_z();

    math::Vec3 m1(vmulq_f32(axis1._v, boxDiff._v));
    f32 dist1 = m1.get_x() + axis1.get_y() * boxDiff.get_y() + axis1.get_z() * boxDiff.get_z();
    if (dist1 > extent.get_y()) {
        dist1 = extent.get_y();
    }
    if (dist1 < -extent.get_y()) {
        dist1 = -extent.get_y();
    }
    qx += dist1 * axis1.get_x();
    qy += dist1 * axis1.get_y();
    qz += dist1 * axis1.get_z();

    math::Vec3 m2(vmulq_f32(axis2._v, boxDiff._v));
    f32 dist2 = m2.get_x() + axis2.get_y() * boxDiff.get_y() + axis2.get_z() * boxDiff.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    qx += dist2 * axis2.get_x();
    qy += dist2 * axis2.get_y();
    qz += dist2 * axis2.get_z();

    math::Vec3 closest(qx, qy, qz);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z()) > radius * radius) {
        return false;
    }
    f32 cy = center.get_y();
    f32 halfHeight = height * 0.5f;
    return !(std::fabs(halfHeight + cy - boxCenter.get_y()) > halfHeight + extent.get_y());
}

// 0x71002283d0
bool CalcPushCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                          const math::Vec3& extent, math::Vec3& push) {
    math::Vec3 point = ClosestPointOnAxis(center, height, boxCenter);
    const math::Mtx43& matrix = AxisAlignedFrame();
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    math::Vec3 boxDiff = point - boxCenter;
    math::Vec3 axis2 = BoxAxis(matrix, 2);
    math::Vec3 m0(vmulq_f32(axis0._v, boxDiff._v));
    f32 dist0 = m0.get_x() + axis0.get_y() * boxDiff.get_y() + axis0.get_z() * boxDiff.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 qx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 qy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 qz = boxCenter.get_z() + dist0 * axis0.get_z();
    math::Vec3 m1(vmulq_f32(axis1._v, boxDiff._v));
    f32 dist1 = m1.get_x() + axis1.get_y() * boxDiff.get_y() + axis1.get_z() * boxDiff.get_z();
    if (dist1 > extent.get_y()) {
        dist1 = extent.get_y();
    }
    if (dist1 < -extent.get_y()) {
        dist1 = -extent.get_y();
    }
    qx += dist1 * axis1.get_x();
    qy += dist1 * axis1.get_y();
    qz += dist1 * axis1.get_z();
    math::Vec3 m2(vmulq_f32(axis2._v, boxDiff._v));
    f32 dist2 = m2.get_x() + axis2.get_y() * boxDiff.get_y() + axis2.get_z() * boxDiff.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    qx += dist2 * axis2.get_x();
    qy += dist2 * axis2.get_y();
    qz += dist2 * axis2.get_z();
    math::Vec3 closest(qx, qy, qz);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_z() * d.get_z() + (d.get_x() * d.get_x() + d.get_y() * d.get_y())) > radius * radius) {
        return false;
    }
    f32 cy = center.get_y();
    f32 halfHeight = height * 0.5f;
    f32 gap = std::fabs(halfHeight + cy - boxCenter.get_y());
    f32 reach = halfHeight + extent.get_y();
    if (gap > reach) {
        return false;
    }
    f32 distance = std::sqrt(std::fabs(d.get_x() * d.get_x() + d.get_z() * d.get_z()));
    f32 pushLength = radius - distance;
    math::Vec3 diff(nn::util::neon::VectorZeroW((boxCenter - center)._v));
    push = diff;
    math::Vec3 dir = diff;
    dir.set_y(0.0f);
    if (dir.LengthSquared() != 0.0f) {
        dir.set_z(diff.get_z());
        dir.Normalize();
    }
    dir.set_x(pushLength * dir.get_x());
    dir.set_z(pushLength * dir.get_z());
    push = dir;
    return true;
}

// 0x7100228760
bool HitCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                      const math::Vec3& extent) {
    f32 radiusSq = radius * radius;
    math::Vec3 top(center.get_x(), center.get_y() + height, center.get_z());
    math::Vec3 axis = top - center;
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    f32 t = std::min(std::max((boxCenter - center).Dot(axis) / axis.Dot(axis), 0.0f), 1.0f);
    f32 px = center.get_x() + t * axis.get_x();
    f32 py = center.get_y() + t * axis.get_y();
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    f32 pz = center.get_z() + t * axis.get_z();
    math::Vec3 point(nn::util::neon::VectorSetLanes(px, py, pz));

    math::Vec3 diff = point - boxCenter;
    math::Vec3 m0(vmulq_f32(axis0._v, diff._v));
    f32 dist0 = m0.get_x() + axis0.get_y() * diff.get_y() + axis0.get_z() * diff.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 cx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 cy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 cz = boxCenter.get_z() + dist0 * axis0.get_z();

    // FAKE: `a1x` is bound to s6, the register it has in main.
    register f32 a1x asm("s6") = matrix._m.val[1][0];
    f32 a1y = matrix._m.val[1][1];
    f32 dist1 = a1x * diff.get_x() + a1y * diff.get_y();
    FAKE_VALUE_FP(a1x);
    f32 a1z = matrix._m.val[1][2];
    dist1 += a1z * diff.get_z();
    if (dist1 > extent.get_y()) {
        dist1 = extent.get_y();
    }
    if (dist1 < -extent.get_y()) {
        dist1 = -extent.get_y();
    }
    cx += dist1 * a1x;
    cy += dist1 * a1y;
    cz += dist1 * a1z;

    f32 a2x = matrix._m.val[2][0];
    f32 a2y = matrix._m.val[2][1];
    f32 dist2 = a2x * diff.get_x() + a2y * diff.get_y();
    f32 a2z = matrix._m.val[2][2];
    dist2 += a2z * diff.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    cx += dist2 * a2x;
    cy += dist2 * a2y;
    cz += dist2 * a2z;

    math::Vec3 closest(cx, cy, cz);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z()) >= radiusSq) {
        return false;
    }
    f32 boxHalfHeight = extent.get_x() * std::fabs(a1x) + extent.get_y() * std::fabs(a1y);
    boxHalfHeight = extent.get_z() * std::fabs(a1z) + boxHalfHeight;
    f32 halfHeight = height * 0.5f;
    return !(std::fabs(halfHeight + center.get_y() - boxCenter.get_y()) >= halfHeight + boxHalfHeight);
}

// 0x7100228960
bool CalcPushCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                           const math::Vec3& extent, math::Vec3& push) {
    math::Vec3 top(center.get_x(), center.get_y() + height, center.get_z());
    math::Vec3 axis = top - center;
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    f32 t = std::min(std::max((boxCenter - center).Dot(axis) / axis.Dot(axis), 0.0f), 1.0f);
    f32 px = center.get_x() + t * axis.get_x();
    f32 py = center.get_y() + t * axis.get_y();
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    f32 pz = center.get_z() + t * axis.get_z();
    math::Vec3 point(nn::util::neon::VectorSetLanes(px, py, pz));

    math::Vec3 diff = point - boxCenter;
    math::Vec3 m0(vmulq_f32(axis0._v, diff._v));
    f32 dist0 = m0.get_x() + axis0.get_y() * diff.get_y() + axis0.get_z() * diff.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 cx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 cy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 cz = boxCenter.get_z() + dist0 * axis0.get_z();

    f32 a1x = matrix._m.val[1][0];
    f32 dist1 = a1x * diff.get_x();
    f32 a1y = matrix._m.val[1][1];
    dist1 += a1y * diff.get_y();
    f32 a1z = matrix._m.val[1][2];
    dist1 += a1z * diff.get_z();
    if (dist1 > extent.get_y()) {
        dist1 = extent.get_y();
    }
    if (dist1 < -extent.get_y()) {
        dist1 = -extent.get_y();
    }
    cx += dist1 * a1x;
    cy += dist1 * a1y;
    cz += dist1 * a1z;

    f32 a2x = matrix._m.val[2][0];
    f32 a2y = matrix._m.val[2][1];
    f32 dist2 = a2x * diff.get_x() + a2y * diff.get_y();
    f32 a2z = matrix._m.val[2][2];
    dist2 += a2z * diff.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    cx += dist2 * a2x;
    cy += dist2 * a2y;
    cz += dist2 * a2z;

    math::Vec3 closest(nn::util::neon::VectorSetLanes(cx, cy, cz));
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z()) > radius * radius) {
        return false;
    }
    f32 boxHalfHeight = extent.get_x() * std::fabs(a1x) + extent.get_y() * std::fabs(a1y);
    boxHalfHeight = extent.get_z() * std::fabs(a1z) + boxHalfHeight;
    f32 halfHeight = height * 0.5f;
    f32 gap = std::fabs(halfHeight + center.get_y() - boxCenter.get_y());
    f32 reach = halfHeight + boxHalfHeight;
    if (!(gap > reach)) {
        f32 distance = std::sqrt(std::fabs(d.get_x() * d.get_x() + d.get_z() * d.get_z()));
        f32 pushLength = radius - distance;
        push = d;
        math::Vec3 dir = push;
        if (dir.LengthSquared() < 0.01) {
            // The axis runs through the box: push away from its centre instead.
            dir = boxCenter - center;
            dir.set_y(0.0f);
        }
        dir.set_y(0.0f);
        if (dir.LengthSquared() != 0.0f) {
            dir.set_z(dir.get_z());
            dir.Normalize();
        }
        dir.set_x(pushLength * dir.get_x());
        dir.set_z(pushLength * dir.get_z());
        push = dir;
    }
    return !(gap > reach);
}

// 0x7100228c90
// HitCylinderYAOBB's distance test on the box's x and z only, then the separating axis tests. The second
// half reads the box's axes and centre again into vectors of its own.
bool HitCylinderOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                    const math::Vec3& extent) {
    math::Vec3 top(center.get_x(), center.get_y() + height, center.get_z());
    math::Vec3 axis = top - center;
    math::Vec3 boxCenter = BoxAxis(matrix, 3);
    f32 t = std::min(std::max((boxCenter - center).Dot(axis) / axis.Dot(axis), 0.0f), 1.0f);
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    f32 px = center.get_x() + t * axis.get_x();
    f32 py = center.get_y() + t * axis.get_y();
    f32 pz = center.get_z() + t * axis.get_z();
    math::Vec3 point(nn::util::neon::VectorSetLanes(px, py, pz));
    math::Vec3 diff = point - boxCenter;

    // The point of the box closest to `point`.
    math::Vec3 m0(vmulq_f32(axis0._v, diff._v));
    f32 dist0 = m0.get_x() + axis0.get_y() * diff.get_y() + axis0.get_z() * diff.get_z();
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 qx = boxCenter.get_x() + dist0 * axis0.get_x();
    f32 qy = boxCenter.get_y() + dist0 * axis0.get_y();
    f32 qz = boxCenter.get_z() + dist0 * axis0.get_z();
    math::Vec3 m1(vmulq_f32(axis1._v, diff._v));
    f32 dist1 = m1.get_x() + axis1.get_y() * diff.get_y() + axis1.get_z() * diff.get_z();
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
    math::Vec3 m2(vmulq_f32(axis2._v, diff._v));
    f32 dist2 = m2.get_x() + axis2.get_y() * diff.get_y() + axis2.get_z() * diff.get_z();
    if (dist2 > extent.get_z()) {
        dist2 = extent.get_z();
    }
    if (dist2 < -extent.get_z()) {
        dist2 = -extent.get_z();
    }
    qx += dist2 * axis2.get_x();
    qy += dist2 * axis2.get_y();
    qz += dist2 * axis2.get_z();
    math::Vec3 closest(qx, qy, qz);
    math::Vec3 d = closest - point;
    if (std::fabs(d.get_x() * d.get_x() + d.get_z() * d.get_z()) > radius * radius) {
        return false;
    }
    // Separate along the vertical.
    math::Vec3 boxMiddle;
    boxMiddle = BoxAxis(matrix, 3);
    f32 halfHeight = height * 0.5f;
    math::Vec3 middle(center.get_x(), center.get_y() + halfHeight, center.get_z());
    f32 boxHalfHeight = extent.get_x() * std::fabs(axis1.get_x()) + extent.get_y() * std::fabs(axis1.get_y());
    boxHalfHeight = extent.get_z() * std::fabs(axis1.get_z()) + boxHalfHeight;
    if (std::fabs(middle.get_y() - boxMiddle.get_y()) > halfHeight + boxHalfHeight) {
        return false;
    }
    // Separate along each of the box's axes, onto which the cylinder projects its radius twice
    // (its x and z) and its half height.
    math::Vec3 axisX;
    axisX = BoxAxis(matrix, 0);
    f32 reachX = (std::fabs(axisX.get_x()) * radius + halfHeight * std::fabs(axisX.get_y())) +
                 std::fabs(axisX.get_z()) * radius;
    f32 centerX = boxCenter.Dot(axisX);
    f32 middleX = middle.Dot(axisX);
    reachX = extent.get_x() + reachX;
    if (std::fabs(middleX - centerX) > reachX) {
        return false;
    }
    math::Vec3 axisY;
    axisY = BoxAxis(matrix, 1);
    f32 reachY = (std::fabs(axisY.get_x()) * radius + halfHeight * std::fabs(axisY.get_y())) +
                 std::fabs(axisY.get_z()) * radius;
    f32 centerY = boxCenter.Dot(axisY);
    f32 middleY = middle.Dot(axisY);
    reachY = extent.get_y() + reachY;
    if (std::fabs(middleY - centerY) > reachY) {
        return false;
    }
    math::Vec3 axisZ;
    axisZ = BoxAxis(matrix, 2);
    f32 reachZ = extent.get_z() + ((std::fabs(axisZ.get_x()) * radius + halfHeight * std::fabs(axisZ.get_y())) +
                                   std::fabs(axisZ.get_z()) * radius);
    f32 centerZ = boxCenter.Dot(axisZ);
    return !(std::fabs(middle.Dot(axisZ) - centerZ) > reachZ);
}

// The axis `axis` of a box, read as a column of the transpose of its matrix.
static inline math::Vec3 TransposedAxis(const math::Mtx43& transpose, s32 axis) {
    return math::Vec3(nn::util::neon::VectorSetLanes(transpose._m.val[0][axis], transpose._m.val[1][axis], transpose._m.val[2][axis]));
}

// 0x7100228f90
bool HitBoxBox(const math::Vec3& extentA, const math::Vec3& centerA, const math::Mtx43& matrixA,
               const math::Vec3& extentB, const math::Vec3& centerB, const math::Mtx43& matrixB) {
    // Separating axes: the first box's three axes, the second's three and the nine cross products,
    // with the second box expressed in the first one's frame and its rotation widened by an
    // epsilon against parallel edges. The tests are written out: a loop over the first three hoists
    // the lane reads of the second extent, which main does at their uses.
    const math::Mtx43 transposeA = math::Mtx43::MakeTranspose(matrixA);
    const math::Mtx43 transposeB = math::Mtx43::MakeTranspose(matrixB);
    math::Vec3 axisA[3];
    for (s32 i = 0; i < 3; i++) {
        axisA[i] = TransposedAxis(transposeA, i);
    }
    f32 r[3][3];
    f32 absR[3][3];
    f32 t[3];
    for (s32 j = 0; j < 3; j++) {
        math::Vec3 axisB = TransposedAxis(transposeB, j);
        for (s32 i = 0; i < 3; i++) {
            r[i][j] = axisA[i].Dot(axisB);
        }
    }
    math::Vec3 offset = centerB - centerA;
    for (s32 i = 0; i < 3; i++) {
        t[i] = axisA[i].Dot(offset);
    }
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++) {
            absR[i][j] = std::fabs(r[i][j]) + 1.0e-4f;
        }
    }
    f32 ra;
    f32 rb;
    // The first box's axes.
    ra = extentA.get_x();
    rb = extentB.get_x() * absR[0][0] + extentB.get_y() * absR[0][1] + extentB.get_z() * absR[0][2];
    if (std::fabs(t[0]) > ra + rb) {
        return false;
    }
    ra = extentA.get_y();
    rb = extentB.get_x() * absR[1][0] + extentB.get_y() * absR[1][1] + extentB.get_z() * absR[1][2];
    if (std::fabs(t[1]) > ra + rb) {
        return false;
    }
    ra = extentA.get_z();
    rb = extentB.get_x() * absR[2][0] + extentB.get_y() * absR[2][1] + extentB.get_z() * absR[2][2];
    if (std::fabs(t[2]) > ra + rb) {
        return false;
    }
    // The second box's axes.
    ra = extentA.get_x() * absR[0][0] + extentA.get_y() * absR[1][0] + extentA.get_z() * absR[2][0];
    rb = extentB.get_x();
    if (std::fabs(t[0] * r[0][0] + t[1] * r[1][0] + t[2] * r[2][0]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[0][1] + extentA.get_y() * absR[1][1] + extentA.get_z() * absR[2][1];
    rb = extentB.get_y();
    if (std::fabs(t[0] * r[0][1] + t[1] * r[1][1] + t[2] * r[2][1]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[0][2] + extentA.get_y() * absR[1][2] + extentA.get_z() * absR[2][2];
    rb = extentB.get_z();
    if (std::fabs(t[0] * r[0][2] + t[1] * r[1][2] + t[2] * r[2][2]) > ra + rb) {
        return false;
    }
    // The cross products of the first box's axis i and the second's axis j.
    ra = extentA.get_y() * absR[2][0] + extentA.get_z() * absR[1][0];
    rb = extentB.get_y() * absR[0][2] + extentB.get_z() * absR[0][1];
    if (std::fabs(t[2] * r[1][0] - t[1] * r[2][0]) > ra + rb) {
        return false;
    }
    ra = extentA.get_y() * absR[2][1] + extentA.get_z() * absR[1][1];
    rb = extentB.get_x() * absR[0][2] + extentB.get_z() * absR[0][0];
    if (std::fabs(t[2] * r[1][1] - t[1] * r[2][1]) > ra + rb) {
        return false;
    }
    ra = extentA.get_y() * absR[2][2] + extentA.get_z() * absR[1][2];
    rb = extentB.get_x() * absR[0][1] + extentB.get_y() * absR[0][0];
    if (std::fabs(t[2] * r[1][2] - t[1] * r[2][2]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[2][0] + extentA.get_z() * absR[0][0];
    rb = extentB.get_y() * absR[1][2] + extentB.get_z() * absR[1][1];
    if (std::fabs(t[0] * r[2][0] - t[2] * r[0][0]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[2][1] + extentA.get_z() * absR[0][1];
    rb = extentB.get_x() * absR[1][2] + extentB.get_z() * absR[1][0];
    if (std::fabs(t[0] * r[2][1] - t[2] * r[0][1]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[2][2] + extentA.get_z() * absR[0][2];
    rb = extentB.get_x() * absR[1][1] + extentB.get_y() * absR[1][0];
    if (std::fabs(t[0] * r[2][2] - t[2] * r[0][2]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[1][0] + extentA.get_y() * absR[0][0];
    rb = extentB.get_y() * absR[2][2] + extentB.get_z() * absR[2][1];
    if (std::fabs(t[1] * r[0][0] - t[0] * r[1][0]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[1][1] + extentA.get_y() * absR[0][1];
    rb = extentB.get_x() * absR[2][2] + extentB.get_z() * absR[2][0];
    if (std::fabs(t[1] * r[0][1] - t[0] * r[1][1]) > ra + rb) {
        return false;
    }
    ra = extentA.get_x() * absR[1][2] + extentA.get_y() * absR[0][2];
    rb = extentB.get_x() * absR[2][1] + extentB.get_y() * absR[2][0];
    if (std::fabs(t[1] * r[0][2] - t[0] * r[1][2]) > ra + rb) {
        return false;
    }
    return true;
}

// 0x7100229480
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) bool HitSphereAABB(const math::Vec3& center, const f32& radius, const math::Vec3& boxCenter, math::Vec3 extent) {
    if ((boxCenter - center).LengthSquared() < radius * radius) {
        return true;
    }
    const math::Mtx43& matrix = AxisAlignedFrame();
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    math::Vec3 axis1 = BoxAxis(matrix, 1);
    math::Vec3 axis2 = BoxAxis(matrix, 2);
    math::Vec3 d = center - boxCenter;
    // FAKE: `qy` is bound to s17, the register it has in main.
    register f32 qy asm("s17") = boxCenter.get_y();
    FAKE_VALUE_FP(qy);
    math::Vec3 m0(vmulq_f32(axis0._v, d._v));
    register f32 axis0_y asm("s7") = axis0.get_y();
    register f32 axis0_z asm("s16") = axis0.get_z();
    f32 xy0 = m0.get_x() + axis0_y * d.get_y();
    f32 dist0 = xy0 + axis0_z * d.get_z();
    // FAKE: an empty asm hides `axis0_y` from the optimiser.
    FAKE_VALUE_FP(axis0_y);
    FAKE_VALUE_FP(axis0_z);
    if (dist0 > extent.get_x()) {
        dist0 = extent.get_x();
    }
    if (dist0 < -extent.get_x()) {
        dist0 = -extent.get_x();
    }
    f32 qx = boxCenter.get_x() + dist0 * axis0.get_x();
    qy += dist0 * axis0.get_y();
    f32 qz = boxCenter.get_z() + dist0 * axis0.get_z();
    f32 dist1 = [&]() {
        math::Vec3 m1(vmulq_f32(axis1._v, d._v));
        f32 dist = m1.get_x() + axis1.get_y() * d.get_y() + axis1.get_z() * d.get_z();
        if (dist > extent.get_y()) {
            dist = extent.get_y();
        }
        if (dist < -extent.get_y()) {
            dist = -extent.get_y();
        }
        return dist;
    }();
    qx += dist1 * axis1.get_x();
    qy += dist1 * axis1.get_y();
    qz += dist1 * axis1.get_z();
    f32 dist2 = [&]() {
        math::Vec3 m2(vmulq_f32(axis2._v, d._v));
        f32 dist = m2.get_x() + axis2.get_y() * d.get_y() + axis2.get_z() * d.get_z();
        if (dist > extent.get_z()) {
            dist = extent.get_z();
        }
        if (dist < -extent.get_z()) {
            dist = -extent.get_z();
        }
        return dist;
    }();
    qx += dist2 * axis2.get_x();
    qy += dist2 * axis2.get_y();
    qz += dist2 * axis2.get_z();
    math::Vec3 diff;
    diff = math::Vec3(qx, qy, qz) - center;
    return diff.LengthSquared() < radius * radius;
}

// 0x71002296a0
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) bool HitSphereBox(const math::Vec3& center, const f32& radius, math::Vec3 extent, const math::Vec3& boxCenter,
                  const math::Mtx43& matrix) {
    if ((boxCenter - center).LengthSquared() < radius * radius) {
        return true;
    }
    math::Vec3 axis0 = BoxAxis(matrix, 0);
    // FAKE: `axis0_v` is bound to v6, the register it has in main.
    register float32x4_t axis0_v asm("v6") = axis0._v;
    FAKE_VALUE_FP(axis0_v);
    axis0._v = axis0_v;
    math::Vec3 d = center;
    d -= boxCenter;
    f32 dist0y = d.get_y() * axis0.get_y();
    f32 dist0z = d.get_z() * axis0.get_z();
    f32 dist0 = (d.get_x() * axis0.get_x() + dist0y) + dist0z;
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

