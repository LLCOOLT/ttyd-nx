#pragma once

// Mario's hammer: the swing that runs now and what it hit. The class name is invented (it has no RTTI); the player
// holds one.

#include <string>

#include "collision/hit/shape_obj.h"
#include "math/vector.h"
#include "types.h"

namespace collision {
namespace result {

/** What a mesh hit reports (RTTI name). */
struct ResultMeshHit {
    /** Two hits are the same when they name one node (the tuples' Equals). */
    bool operator==(const ResultMeshHit& other) const { return node == other.node; }

    std::string node;  // 0x0: the mesh's node
    math::Vec3 pos;     // 0x20: where the hit is (collision::hit::CheckCTree::entryMeshHit)
    math::Vec3 normal;  // 0x30
    u32 face;  // 0x40: cleared by entryMeshHit
    u64 flags;         // 0x48: the mesh's attribute bits
    u32 attribute;     // 0x50: the low byte is the material (COL_MATERIAL_*)
};
static_assert(offsetof(ResultMeshHit, attribute) == 0x50, "ResultMeshHit layout");

}  // namespace result
}  // namespace collision

namespace wld {
namespace col {

/** What the hammer's sweep reports for one shape it met (RTTI name). */
struct hammerHitResult {
    /** Two results are the same when they are at one swing frame (the tuples' Equals). */
    bool operator==(const hammerHitResult& other) const { return frame == other.frame; }

    math::Vec3 pos;     // 0x0
    math::Vec3 normal;  // 0x10
    math::Vec3 headPos;  // 0x20: where the hammer's head was
    math::Vec3 headDir;  // 0x30: the way it moved
    f32 frame;      // 0x40: the swing frame of the hit
    u8 reserved_44;
    bool isDamage;  // 0x45
    bool isShake;   // 0x46
    bool passes;    // 0x47: the shape does not stop the swing
};
static_assert(sizeof(hammerHitResult) == 0x50, "hammerHitResult layout");
static_assert(offsetof(hammerHitResult, passes) == 0x47, "hammerHitResult layout");

}  // namespace col

namespace fld {
namespace player {

// Bits of Hammer::m_HitFlags.
const u8 HAMMER_HIT = 0x4;  // hit::IsHammerHitAny

// What a hammer meets: the shapes of these groups.
const u32 HAMMER_COLLIDE_MASK =
    collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_MOBJ_MESH | collision::hit::SHAPE_GROUP_ITEM |
    collision::hit::SHAPE_GROUP_PARTY | collision::hit::SHAPE_GROUP_MAP | collision::hit::SHAPE_GROUP_EX_PARTY |
    collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT | collision::hit::SHAPE_GROUP_PARTY_HAMMER_HIT;
// The faces a hammer goes through although it notices them: the water's surface (COL_FLAG_IGNORE_WATERSURFACE) and
// the kind of bit 12, whose meaning is not known.
const u64 HAMMER_PASS_ATTRIBUTES = 1ull << 31 | 1ull << 12;

/** Hammer::m_State. */
enum HammerState {
    HAMMER_STATE_NONE = 0,
    HAMMER_STATE_SWING = 1,
    HAMMER_STATE_HIT = 2,
    HAMMER_STATE_STOP = 3,
    HAMMER_STATE_END = 4,
};

/** Hammer::m_HitKind. */
enum HammerHitKind {
    HAMMER_HIT_KIND_NONE = -1,
    HAMMER_HIT_KIND_OBJECT = 1,  // an NPC
    // These two stop the hammer as an NPC does. Unknown: nothing sets them.
    HAMMER_HIT_KIND_OBJECT_2 = 2,
    HAMMER_HIT_KIND_OBJECT_4 = 4,
    HAMMER_HIT_KIND_MESH = 5,    // the map
};

class Hammer {
public:
    /** Clears the swing and its hit record (Hammer::enter). */
    void reset();

    s32 m_State;              // 0x0 (HammerState)
    f32 m_Frame;              // 0x4: the swing's frame
    f32 m_PrevFrame;          // 0x8
    f32 m_EndFrame;           // 0xc
    s32 reserved_10;
    bool m_Swinging;          // 0x14
    u8 pad_15[0x18 - 0x15];
    s32 m_SwingCount;         // 0x18
    f32 m_HitFrame;           // 0x1c: the frame the head met something
    f32 reserved_20;          // -1
    s32 m_HitKind;            // 0x24 (HammerHitKind)
    std::string m_HitOwner;   // 0x28: the name of the object the hammer hit
    u32 m_HitFlags = 0;       // 0x40 (HAMMER_*)
    u32 reserved_44;
    u16 reserved_48;
    u8 pad_4a[0x50 - 0x4a];
    math::Vec3 m_HitNormal;   // 0x50 (hit::GetHammerHitNormal)
    math::Vec3 m_HitPos;      // 0x60 (hit::GetHammerHitPos)
    math::Vec3 m_HitHeadPos;  // 0x70: where the hammer's head was at the hit
    math::Vec3 m_HitHeadDir;  // 0x80: and the way it moved
    u8 reserved_90[2];
    bool m_HitPlayed;         // 0x92: the hit has had its shake, impact and damage; the next frames make none
    bool m_AnimeStarted;      // 0x93
    bool m_EffectPlayed;      // 0x94: the hit's camera shake, sound and effect have been started
    u8 reserved_95;
    u8 pad_96[0x98 - 0x96];
    u64 reserved_98;
    s32 reserved_a0;
    s32 reserved_a4;          // -1
    u8 reserved_a8;
    u8 pad_a9[0xb0 - 0xa9];
    math::Vec3 reserved_b0;
    math::Vec3 reserved_c0;
    s32 m_HitStep;            // 0xd0: 2 once something stopped the swing; nothing reads it
    f32 m_SwingTime;          // 0xd4: the frame of the swing's last pass through something (hit::IsHammerSwingAny)
    u64 reserved_d8;
    f32 m_DamageTime = 0.0f;  // 0xe0
    bool m_HitThrough;        // 0xe4: the swing goes through a water's surface
    bool m_HitThroughDone;    // 0xe5: it went through one, which no longer counts
    bool m_Kept = false;      // 0xe6: left out when its state ended (STOP_KEEP_HAMMER)
    u8 pad_e7;
    std::string m_HitNode;    // 0xe8: the mesh the hammer hit (hit::GetHammerHitNode)
    // The height of the shake the hammer's hit gave the player (HammerHitCheck::entryShapeHit).
    f32 m_ShakeHeight = 0.0f;  // 0x100
    u8 pad_104[0x110 - 0x104];
};
static_assert(sizeof(Hammer) == 0x110, "Hammer layout");
static_assert(offsetof(Hammer, m_HitFlags) == 0x40, "Hammer layout");
static_assert(offsetof(Hammer, m_HitPlayed) == 0x92, "Hammer layout");
static_assert(offsetof(Hammer, m_ShakeHeight) == 0x100, "Hammer layout");

}  // namespace player
}  // namespace fld
}  // namespace wld
