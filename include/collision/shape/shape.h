#pragma once

// The collision shapes (RTTI: collision::shape::Point, Segment, Sphere, AABB, AACylinder, YAOBB,
// OBB, Ellipse) and the functions that test two of them for contact. The shapes have no virtual
// functions; their std::type_info is the key of the hit-test table (util::TypeDispatcher).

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

// Axis-aligned box: half extents, then the centre.
struct AABB {
    math::Vec3 extent;
    math::Vec3 center;
};

// Axis-aligned (vertical) cylinder.
struct AACylinder {
    math::Vec3 center;
    // FAKE: no default member initialisers: a plain local keeps only the centre's zero store (the hip
    // attack's cylinders); ShapeObj::ReplaceShape value-initialises it.
    f32 radius;
    f32 height;
};

// Box rotated about the vertical axis only: half extents, then the box's 4x3 matrix (its rotation,
// and its centre as the translation).
struct YAOBB {
    // The centre is the translation row of the matrix and is read as a whole row.
    math::Vec3 GetCenter() const { return math::Vec3(matrix._m.val[3]); }

    math::Vec3 extent;
    math::Mtx43 matrix;
};

// Box with any orientation.
struct OBB {
    // The centre is the translation row of the matrix and is read as a whole row.
    math::Vec3 GetCenter() const { return math::Vec3(matrix._m.val[3]); }

    math::Vec3 extent;
    math::Mtx43 matrix;
};

// Elliptic cylinder: its 4x3 matrix (rotation, and the centre of its base as the translation), the
// radii along its local x and z axes, and its height.
struct Ellipse {
    math::Mtx43 matrix;
    f32 radiusX = 0.0f;
    f32 radiusZ = 0.0f;
    f32 height = 0.0f;
};

// The geometry the hit tests are built on (0x7100227c00-0x7100229d18). A box is given by its half
// extents, its centre and its matrix, of which the rotation part is used.
bool HitSegmentBox(const math::Vec3& start, const math::Vec3& end, const math::Vec3& extent,
                   const math::Vec3& center, const math::Mtx43& matrix);  // 0x7100227c00
bool HitSegmentSphere(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center,
                      const f32& radius);  // 0x7100227d80
bool HitSegmentCylinder(const math::Vec3& start, const math::Vec3& end, const math::Vec3& center, f32 radius,
                        f32 height);  // 0x7100227ec0
bool HitCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                     const math::Vec3& extent);  // 0x7100228120
bool CalcPushCylinderAABB(const math::Vec3& center, f32 radius, f32 height, const math::Vec3& boxCenter,
                          const math::Vec3& extent, math::Vec3& push);  // 0x71002283d0
bool HitCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                      const math::Vec3& extent);  // 0x7100228760
bool CalcPushCylinderYAOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                           const math::Vec3& extent, math::Vec3& push);  // 0x7100228960
bool HitCylinderOBB(const math::Vec3& center, f32 radius, f32 height, const math::Mtx43& matrix,
                    const math::Vec3& extent);  // 0x7100228c90
bool HitBoxBox(const math::Vec3& extentA, const math::Vec3& centerA, const math::Mtx43& matrixA,
               const math::Vec3& extentB, const math::Vec3& centerB, const math::Mtx43& matrixB);  // 0x7100228f90
bool HitSphereAABB(const math::Vec3& center, const f32& radius, const math::Vec3& boxCenter,
                   math::Vec3 extent);  // 0x7100229480
bool HitSphereBox(const math::Vec3& center, const f32& radius, math::Vec3 extent, const math::Vec3& boxCenter,
                  const math::Mtx43& matrix);  // 0x71002296a0
bool HitCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB, f32 radiusB,
                         f32 heightB);  // 0x7100229800
bool CalcPushCylinderCylinder(const math::Vec3& centerA, f32 radiusA, f32 heightA, const math::Vec3& centerB,
                              f32 radiusB, f32 heightB, math::Vec3& push);  // 0x7100229a20

// Contact tests between two shapes (not decompiled yet; registered by RegisterHitTests).
bool IsHit(const Sphere& a, const Point& b);        // 0x71008cce10
bool IsHit(const Segment& a, const Point& b);       // 0x71008cd0a0
bool IsHit(const AABB& a, const Point& b);          // 0x71008cd2f0
bool IsHit(const AACylinder& a, const Point& b);    // 0x71008cd5a0
bool IsHit(const YAOBB& a, const Point& b);         // 0x71008cd870
bool IsHit(const OBB& a, const Point& b);           // 0x71008cdb20
bool IsHit(const Ellipse& a, const Point& b);       // 0x71008cde00
bool IsHit(const Segment& a, const Segment& b);     // 0x71008ce0e0
bool IsHit(const Segment& a, const Sphere& b);      // 0x71008ce330
bool IsHit(const Segment& a, const AABB& b);        // 0x71008ce580
bool IsHit(const Segment& a, const AACylinder& b);  // 0x71008ce8f0
bool IsHit(const Segment& a, const YAOBB& b);       // 0x71008ceb40
bool IsHit(const Segment& a, const OBB& b);         // 0x71008cedc0
bool IsHit(const Segment& a, const Ellipse& b);     // 0x71008cf040
bool IsHit(const Sphere& a, const Sphere& b);       // 0x71008cf280
bool IsHit(const Sphere& a, const AABB& b);         // 0x71008cf500
bool IsHit(const Sphere& a, const AACylinder& b);   // 0x71008cf780
bool IsHit(const Sphere& a, const YAOBB& b);        // 0x71008cfac0
bool IsHit(const Sphere& a, const OBB& b);          // 0x71008cfd40
bool IsHit(const Sphere& a, const Ellipse& b);      // 0x71008cffc0
bool IsHit(const AABB& a, const AABB& b);           // 0x71008d02a0
bool IsHit(const AABB& a, const AACylinder& b);     // 0x71008d0540
bool IsHit(const AABB& a, const YAOBB& b);          // 0x71008d07a0
bool IsHit(const AABB& a, const OBB& b);            // 0x71008d0ab0
bool IsHit(const AABB& a, const Ellipse& b);        // 0x71008d0dc0
bool IsHit(const AACylinder& a, const AACylinder& b);  // 0x71008d10a0
bool IsHit(const AACylinder& a, const YAOBB& b);    // 0x71008d12f0
bool IsHit(const AACylinder& a, const OBB& b);      // 0x71008d1540
bool IsHit(const AACylinder& a, const Ellipse& b);  // 0x71008d1790
bool IsHit(const YAOBB& a, const YAOBB& b);         // 0x71008d1a90
bool IsHit(const YAOBB& a, const OBB& b);           // 0x71008d1d10
bool IsHit(const YAOBB& a, const Ellipse& b);       // 0x71008d1f90
bool IsHit(const OBB& a, const OBB& b);             // 0x71008d2270
bool IsHit(const OBB& a, const Ellipse& b);         // 0x71008d24f0
bool IsHit(const Ellipse& a, const Ellipse& b);     // 0x71008d27d0

// How far `a` must move to leave `b`, for the pairs that push characters apart.
bool CalcPush(const AABB& a, const AACylinder& b, math::Vec3& push);        // 0x71008cc290
bool CalcPush(const AACylinder& a, const AABB& b, math::Vec3& push);        // 0x71008cc3f0
bool CalcPush(const AACylinder& a, const AACylinder& b, math::Vec3& push);  // 0x71008cc680
bool CalcPush(const AACylinder& a, const YAOBB& b, math::Vec3& push);       // 0x71008cc7d0
bool CalcPush(const YAOBB& a, const AACylinder& b, math::Vec3& push);       // 0x71008cc970

// Fills `dispatcher` with every IsHit above, for both argument orders (0x71008cc990).
void RegisterHitTests(util::TypeDispatcher<bool>& dispatcher);
// Registers the tests that also give the push out of the other shape. Not a function of its own in main: inlined
// at link time into StartGame. The name is invented after RegisterHitTests.
void RegisterPushTests(util::TypeDispatcher<bool, math::Vec3&>& dispatcher);

}  // namespace shape
}  // namespace collision
