#pragma once

// The collision's debug settings and counters (RTTI: collision::dbg::DebugFlag, derived from
// util::Property<DebugFlag>). One instance, built by the static initialiser of
// global/c_tree_wii_u (0x710021ed30). Only the count of hit records in use is mapped.

#include <string>

#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace util {

// A set of values with a name and a group, for the debug menus (only the two virtual functions
// are known; the names are invented).
template <class T>
class Property {
public:
    virtual const char* GetName() const = 0;
    virtual const char* GetGroup() const = 0;
};

}  // namespace util

namespace collision {
namespace dbg {

class DebugFlag : public util::Property<DebugFlag> {
public:
    DebugFlag();
    // The destructor frees the buffer at 0x58 when the flag at 0x48 is set (0x710021ecd4,
    // generated from the members, which are not mapped yet).

    virtual const char* GetName() const;   // 0x710021ed18
    virtual const char* GetGroup() const;  // 0x710021ed24

    // The collision step (collision::hit::CollisionStep::run; names invented): the map tests of
    // the items and of Mario's extra pass are skipped (0x8), the tests of the shapes against each
    // other and of the hammers (0x9), the characters' position updates (0xa).
    bool m_NoItemMapHit = false;      // 0x08
    bool m_NoShapeHit = false;        // 0x09
    bool m_NoUpdatePosition = false;  // 0x0a
    u8 pad_00b = 0;
    bool m_00c = false;
    bool m_00d = false;
    s32 m_010 = 0;
    bool m_014 = false;
    bool m_015 = false;
    s32 m_018 = 0;
    s32 m_01c = 0;
    bool m_020 = false;
    f32 m_024 = 0.0f;
    f32 m_028 = 0.0f;
    f32 m_02c = 0.0f;
    f32 m_030 = 0.0f;
    s32 m_034 = 0;
    s32 m_038 = -1;
    f32 m_03c = 0.0f;
    f32 m_040 = 0.0f;
    bool m_044 = false;
    bool m_045 = true;
    bool m_046 = false;
    std::string m_048 = "";  // 0x48
    s32 m_060 = 0;
    s32 m_064 = 0;
    s32 m_068 = 3;
    s32 m_06c = 4;
    s32 m_070 = 2;
    s32 m_074 = 5;
    s32 m_078 = 6;
    // The shape tests go through the step's grid (when it has one) instead of every pair.
    bool m_UseShapeGrid = true;  // 0x7c
    bool m_07d = true;
    bool m_07e = false;
    bool m_07f = false;
    bool m_080 = false;
    f32 m_084 = 0.0f;
    f32 m_088 = 0.0f;
    f32 m_08c = 0.0f;
    f32 m_090 = 0.0f;
    f32 m_094 = 4.0f;
    f32 m_DownDokanWait = 6.0f;  // 0x98
    f32 m_DownDokanMoveScale = 0.4f;  // 0x9c: the ground move over a pipe once the wait is over (updateGroundMove; name invented)
    f32 m_DownDokanStep = 0.45f;  // 0xa0: step size toward downDokanPos (Walk::update; name invented)
    f32 m_0a4 = 1.0f;
    f32 m_0a8 = 0.875f;
    f32 m_0ac = 0.005f;
    f32 m_0b0 = -0.3f;
    bool m_0b4 = true;
    f32 m_0b8 = 114.0f;
    bool m_0bc = true;
    s32 m_0c0 = 0x100;
    // Half the most faces the hammer's swing collects from the map (wld::col::HitHammerMesh).
    u32 m_HammerFaceMax = 0x200;  // 0xc4
    f32 m_0c8 = 60.0f;
    bool m_0cc = false;
    bool m_0cd = false;
    s32 m_0d0 = 0;
    f32 m_0d4 = 1.25f;
    bool m_0d8 = false;
    bool m_0d9 = true;
    bool m_0da = true;
    bool m_0db = true;
    u8 pad_0dc = 0;
    bool m_0dd = false;
    f32 m_0e0 = 56.0f;
    bool m_0e4 = false;
    bool m_0e5 = false;
    bool m_0e6 = false;
    f32 m_0e8 = 1.5f;
    f32 m_0ec = 3.0f;
    // The hammer's swing tests no capsule against the collected faces (0xf0), none of the
    // segments of its head (0xf1), or not the segment across its edge (0xf2)
    // (wld::col::HammerHitCheck::sweep).
    bool m_HammerNoCapsule = false;   // 0xf0
    bool m_HammerNoSegments = false;  // 0xf1
    bool m_HammerNoEdge = false;      // 0xf2
    bool m_0f3 = false;
    s32 m_0f4 = 4;
    f32 m_0f8 = 3.0f;
    f32 m_HammerHeightScale = 0.5f;  // 0xfc: of the heights HammerHitCheck::entryShapeHit compares
    f32 m_100 = 0.001f;
    bool m_104 = true;
    s32 m_108 = 8;
    f32 m_10c = 0.5f;
    f32 m_110 = -0.05f;
    f32 m_114 = 0.01f;
    bool m_118 = false;
    f32 m_11c = -1.0f;
    bool m_120 = false;
    bool m_121 = false;
    bool m_122 = true;
    bool m_123 = false;
    f32 m_124 = 0.01f;
    bool m_128 = true;
    f32 m_12c = 0.4f;
    // The player slides on every ground, not only on ice (0x130), or never (0x131)
    // (PlayerStateManager::postCollisionCommon).
    bool m_SlideAlways = false;  // 0x130
    bool m_NoSlide = false;      // 0x131
    // 0x134: how much of the last slide the player keeps (1 or more: none; Player::updatePosHistory).
    f32 m_SlideInertia = 0.038f;
    f32 m_138 = 1.0f;
    bool m_13c = false;
    nn::util::Vector3fType m_140 = {-1.0f, 0.0f, 0.0f};
    nn::util::Vector3fType m_150 = {-3.0f, 0.0f, 0.0f};
    f32 m_160 = 0.05f;
    bool m_164 = false;
    bool m_165 = true;
    bool m_166 = true;
    f32 m_IceSpeedFrameScale = 6.0f;  // 0x168: scales the frames the move speed takes on ice
    // The slide's friction, below and from m_SlideFastSpeed (postCollisionCommon puts one in
    // m_Friction).
    f32 m_SlideFriction = 6.0f;       // 0x16c
    f32 m_SlideFrictionFast = 14.0f;  // 0x170
    s32 m_174 = 3;
    f32 m_SlideFastSpeed = 0.1f;      // 0x178
    s32 m_IceSpeedCurve = 0;          // 0x17c: the curve the move speed takes on ice (intplGetValue)
    s32 m_MoveHistoryMax = 6;         // 0x180: the frames Player::m_MoveHistory keeps
    f32 m_184 = 30.0f;
    f32 m_188 = 0.25f;
    bool m_18c = true;
    f32 m_190 = 0.3f;
    f32 m_194 = 0.9f;
    f32 m_198 = 4.0f;
    f32 m_19c = 0.45f;
    f32 m_1a0 = 0.72f;
    f32 m_1a4 = 4.3f;
    f32 m_1a8 = 5.0f;
    f32 m_1ac = 1.8000001f;
    bool m_1b0 = true;
    u8 m_1b1 = 0;
    u8 m_1b2 = 0;
    u8 m_1b3 = 0;
    s32 m_1b4 = 0;
    f32 m_1b8 = 40.0f;
    bool m_1bc = true;
    s32 m_1c0 = 0x200;
    bool m_1c4 = false;
    s32 m_1c8 = 0;
    f32 m_1cc = 30.0f;
    f32 m_1d0 = 125.0f;
    f32 m_1d4 = 55.0f;
    u64 m_1d8 = 0;
    bool m_StayFlag = true;  // 0x1e0
    u8 m_1e1 = 0;
    u8 m_1e2 = 0;
    u8 m_1e3 = 0;
    bool m_1e4 = true;
    u64 m_1e8 = 0;
    u64 m_1f0 = 0;
    u64 m_1f8 = 0;
    u64 m_200 = 0;
    u64 m_208 = 0;
    u32 m_210 = 0;
    u32 m_HitInfoCount = 0;  // 0x214: hit records in use (collision::hit::HitInfoList::entry)
    u32 m_218 = 0;
    u64 m_220 = 0;
    u64 m_228 = 0;
    u64 m_230 = 0;
    u32 m_238 = 0;
    bool m_23c = false;
    // The faces the hammer's last swing collected (0x240, 0x244) and tested (0x248).
    u32 m_HammerFaceCount = 0;   // 0x240
    u32 m_HammerFacePeak = 0;    // 0x244
    u32 m_HammerFaceTested = 0;  // 0x248
    u8 pad_24c[0x250 - 0x24c];
    u64 m_250 = 0;
    u64 m_258 = 0;
    u64 m_260 = 0;
    u64 m_268 = 0;
    f32 m_Friction = 0.0f;  // 0x270: the friction of the player's slide this frame
    u32 m_274 = 0;
    u32 m_278 = 0;
    u8 pad_27c = 0;
    // 0x27d: the hammer's capsule points along the swing, not along the head's direction.
    bool m_HammerCapsuleAlongSwing = false;
    bool m_27e = false;
    bool m_27f = false;
    s32 m_280 = 0;
    bool m_284 = false;
    bool m_285 = false;
    s32 m_288 = 7;
    // 0x28c: the end of the roll mode clears the collision object's slope wait (name invented).
    bool m_ResetSlopeAfterRoll = true;
    bool m_28d = false;
    bool m_28e = true;
    // 0x28f: the player's height is not moved to the ground (PlayerStateManager::updateHeight).
    bool m_NoPlayerHeight = false;
    bool m_290 = false;
    u8 pad_291[0x2a0 - 0x291];
    u64 m_2a0 = 0;
    u64 m_2a8 = 0;
    u64 m_2b0 = 0;
    u64 m_2b8 = 0;
    u64 m_2c0 = 0;
    u64 m_2c8 = 0;
    bool m_2d0 = false;
    u8 pad_2d1[0x2e0 - 0x2d1];
    u64 m_2e0 = 0;
    u64 m_2e8 = 0;
    u32 m_2f0 = 0;
    u8 pad_2f4[0x300 - 0x2f4];
    u64 m_300 = 0;
    u64 m_308 = 0;
    u64 m_310 = 0;
    bool m_318 = false;
    bool m_319 = true;
    bool m_31a = true;
    f32 m_31c = 144.0f;
};

static_assert(sizeof(DebugFlag) == 0x320, "DebugFlag size");
static_assert(offsetof(DebugFlag, m_UseShapeGrid) == 0x7c, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_DownDokanWait) == 0x98, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_DownDokanStep) == 0xa0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerFaceMax) == 0xc4, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerNoCapsule) == 0xf0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerHeightScale) == 0xfc, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SlideAlways) == 0x130, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SlideInertia) == 0x134, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_IceSpeedFrameScale) == 0x168, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SlideFastSpeed) == 0x178, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_StayFlag) == 0x1e0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HitInfoCount) == 0x214, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerFaceCount) == 0x240, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_Friction) == 0x270, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerCapsuleAlongSwing) == 0x27d, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_ResetSlopeAfterRoll) == 0x28c, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_NoPlayerHeight) == 0x28f, "DebugFlag layout");

// The settings (0x71025027b0).
extern DebugFlag g_DebugFlag;

}  // namespace dbg
}  // namespace collision
