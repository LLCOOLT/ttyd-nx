#pragma once

// What a segment test against the map's collision takes and gives. The names are invented.

#include <stddef.h>

#include "math/vector.h"
#include "types.h"

/** What a hit face carries besides its geometry, as CFaceHitQuery::FaceInfo. */
struct CollisionHitInfo {
    u64 m_Attribute;             // 0x00
    u32 m_PartWord;              // 0x08: the low byte is the material (COL_MATERIAL_*)
    u32 m_Face;                  // 0x0c: in its mesh
    u16 m_Mesh;                  // 0x10: the mesh hit, as s16: -1 the scene's mesh, -2 none
    u8 pad_12[0x18 - 0x12];
};
static_assert(sizeof(CollisionHitInfo) == 0x18, "CollisionHitInfo layout");
static_assert(offsetof(CollisionHitInfo, m_Mesh) == 0x10, "CollisionHitInfo layout");

/** The hit of a CollisionResult: the face's info, then where the segment met the face. */
struct CollisionHit : CollisionHitInfo {
    CollisionHit() { m_Mesh = 0xfffe; }

    f32 m_HitDistance;           // 0x18
    math::Vec3 m_Normal;         // 0x20
    math::Vec3 m_Pos;            // 0x30
    math::Vec3 m_Contact;        // 0x40
};
static_assert(sizeof(CollisionHit) == 0x50, "CollisionHit layout");
static_assert(offsetof(CollisionHit, m_HitDistance) == 0x18, "CollisionHit layout");
static_assert(offsetof(CollisionHit, m_Contact) == 0x40, "CollisionHit layout");

/** What the test of a segment against the field's collision found. */
struct CollisionResult {
    const void* m_Object = nullptr;  // 0x00: the map object or mesh hit, null without a hit
    f32 m_Distance = __FLT_MAX__;    // 0x08
    u8 pad_c[0x10 - 0xc];
    const char* m_Shape = nullptr;  // 0x10: the name of the part or mesh hit
    alignas(16) CollisionHit m_Hit;  // 0x20
};
static_assert(sizeof(CollisionResult) == 0x70, "CollisionResult");

/** A segment to test against the collision. */
struct CollisionSegment {
    CollisionSegment() {}
    CollisionSegment(const math::Vec3& start, const math::Vec3& end) : m_Start(start), m_End(end) {}

    math::Vec3 m_Start;
    math::Vec3 m_End;
};

/** A face filter of the segment tests: true for the faces to skip. */
typedef bool (*FaceFilter)(const math::Vec3& normal);
