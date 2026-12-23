#pragma once

// The collision shapes (Point, Segment, Sphere, AABB, AACylinder, YAOBB, OBB, Ellipse) and the functions that
// test two of them for contact. The shapes have no virtual functions; their std::type_info is the key of the
// hit-test table (util::TypeDispatcher).

#include "collision/type_dispatcher.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"

namespace collision {
namespace shape {

struct Point {
    math::Vec3 pos;
};

struct Segment {
    math::Vec3 start;
    math::Vec3 end;
};

struct Sphere {
    math::Vec3 center;
    f32 radius = 0.0f;
};

/** Axis-aligned box: half extents, then the centre. */
struct AABB {
    math::Vec3 extent;
    math::Vec3 center;
};

/** Axis-aligned (vertical) cylinder. */
struct AACylinder {
    math::Vec3 center;
    // FAKE: no default member initialisers: a plain local keeps only the centre's zero store (the hip
    // attack's cylinders); ShapeObj::ReplaceShape value-initialises it.
    f32 radius;
    f32 height;
};

/**
 * Box rotated about the vertical axis only: half extents, then the box's 4x3 matrix (its rotation,
 * and its centre as the translation).
 */
struct YAOBB {
    /** The centre is the translation row of the matrix and is read as a whole row. */
    math::Vec3 GetCenter() const { return math::Vec3(matrix._m.val[3]); }

    math::Vec3 extent;
    math::Mtx43 matrix;
};

/** Box with any orientation. */
struct OBB {
    /** The centre is the translation row of the matrix and is read as a whole row. */
    math::Vec3 GetCenter() const { return math::Vec3(matrix._m.val[3]); }

    math::Vec3 extent;
    math::Mtx43 matrix;
};

/**
 * Elliptic cylinder: its 4x3 matrix (rotation, and the centre of its base as the translation), the
 * radii along its local x and z axes, and its height.
 */
struct Ellipse {
    math::Mtx43 matrix;
    f32 radiusX = 0.0f;
    f32 radiusZ = 0.0f;
    f32 height = 0.0f;
};

/**
 * The geometry the hit tests are built on. A box is given by its half extents, its centre and its matrix, of
 * which the rotation part is used.
 */
bool HitSegmentBox(const math::Vec3& start, const math::Vec3& end, const math::Vec3& extent,
                   const math::Vec3& center, const math::Mtx43& matrix);
bool HitSegmentSphere(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center,
                      const f32& radius);
bool HitSegmentCylinder(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center, f32 radius,
                        f32 height);
bool HitCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                     const math::Vec3& extent);
bool CalcPushCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                          const math::Vec3& extent, math::Vec3& push);
bool HitCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                      const math::Vec3& extent);
bool CalcPushCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                           const math::Vec3& extent, math::Vec3& push);
bool HitCylinderOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                    const math::Vec3& extent);
bool HitBoxBox(const math::Vec3& extentA, const math::Vec3& centerA, const math::Mtx43& matrixA,
               const math::Vec3& extentB, const math::Vec3& centerB, const math::Mtx43& matrixB);
bool HitSphereAABB(const math::Vec3& center, const f32& radius, const math::Vec3& boxCenter,
                   math::Vec3 extent);
bool HitSphereBox(const math::Vec3& center, const f32& radius, math::Vec3 extent, const math::Vec3& boxCenter,
                  const math::Mtx43& matrix);
bool HitCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB, f32 radiusB,
                         f32 heightB);
bool CalcPushCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB,
                              f32 radiusB, f32 heightB, math::Vec3& push);

/** Whether two shapes touch, for every pair of kinds (registered by RegisterHitTests). */
bool IsHit(const Sphere& a, const Point& b);
bool IsHit(const Segment& a, const Point& b);
bool IsHit(const AABB& a, const Point& b);
bool IsHit(const AACylinder& a, const Point& b);
bool IsHit(const YAOBB& a, const Point& b);
bool IsHit(const OBB& a, const Point& b);
bool IsHit(const Ellipse& a, const Point& b);
bool IsHit(const Segment& a, const Segment& b);
bool IsHit(const Segment& a, const Sphere& b);
bool IsHit(const Segment& a, const AABB& b);
bool IsHit(const Segment& a, const AACylinder& b);
bool IsHit(const Segment& a, const YAOBB& b);
bool IsHit(const Segment& a, const OBB& b);
bool IsHit(const Segment& a, const Ellipse& b);
bool IsHit(const Sphere& a, const Sphere& b);
bool IsHit(const Sphere& a, const AABB& b);
bool IsHit(const Sphere& a, const AACylinder& b);
bool IsHit(const Sphere& a, const YAOBB& b);
bool IsHit(const Sphere& a, const OBB& b);
bool IsHit(const Sphere& a, const Ellipse& b);
bool IsHit(const AABB& a, const AABB& b);
bool IsHit(const AABB& a, const AACylinder& b);
bool IsHit(const AABB& a, const YAOBB& b);
bool IsHit(const AABB& a, const OBB& b);
bool IsHit(const AABB& a, const Ellipse& b);
bool IsHit(const AACylinder& a, const AACylinder& b);
bool IsHit(const AACylinder& a, const YAOBB& b);
bool IsHit(const AACylinder& a, const OBB& b);
bool IsHit(const AACylinder& a, const Ellipse& b);
bool IsHit(const YAOBB& a, const YAOBB& b);
bool IsHit(const YAOBB& a, const OBB& b);
bool IsHit(const YAOBB& a, const Ellipse& b);
bool IsHit(const OBB& a, const OBB& b);
bool IsHit(const OBB& a, const Ellipse& b);
bool IsHit(const Ellipse& a, const Ellipse& b);

/** How far `a` must move to leave `b`, for the pairs that push characters apart. */
bool CalcPush(const AABB& a, const AACylinder& b, math::Vec3& push);
bool CalcPush(const AACylinder& a, const AABB& b, math::Vec3& push);
bool CalcPush(const AACylinder& a, const AACylinder& b, math::Vec3& push);
bool CalcPush(const AACylinder& a, const YAOBB& b, math::Vec3& push);
bool CalcPush(const YAOBB& a, const AACylinder& b, math::Vec3& push);

/** Fills `dispatcher` with every IsHit above, for both argument orders. */
void RegisterHitTests(util::TypeDispatcher<bool>& dispatcher);
/**
 * Registers the tests that also give the push out of the other shape (StartGame). The name is invented after
 * RegisterHitTests.
 */
void RegisterPushTests(util::TypeDispatcher<bool, math::Vec3&>& dispatcher);

}  // namespace shape
}  // namespace collision
