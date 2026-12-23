#pragma once

// The collision's settings and counters (RTTI: collision::dbg::DebugFlag, derived from
// util::Property<DebugFlag>). One instance, built by the static initialiser of global/c_tree_wii_u. The
// game has no menu for them any more: nothing changes the settings, only the counters are written. The
// member names are invented, from what the readers do with them. Members named reserved_<offset> get a
// starting value and are not read again.

#include <string>

#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace util {

/** A set of values with a name and a group, for the debug menus (only the two virtual functions are known). */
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

    /** The names for the debug menu; both are empty. */
    virtual const char* GetName() const;
    virtual const char* GetGroup() const;

    // The map is not tested: characters stand on y = 0 and items are left out (MoveOnCollision).
    bool m_NoMapHit = false;          // 0x08
    bool m_NoShapeHit = false;        // 0x09: the shapes and hammers are not tested against each other
    bool m_NoUpdatePosition = false;  // 0x0a: the characters' positions are not updated
    u8 m_NoHitInfoUpdate = 0;         // 0x0b: the characters' hit records are not updated
    bool reserved_0c = false;
    bool reserved_0d = false;
    s32 reserved_10 = 0;
    bool reserved_14 = false;
    bool reserved_15 = false;
    s32 reserved_18 = 0;
    s32 reserved_1c = 0;
    bool reserved_20 = false;
    f32 reserved_24 = 0.0f;
    f32 reserved_28 = 0.0f;
    f32 reserved_2c = 0.0f;
    f32 reserved_30 = 0.0f;
    s32 reserved_34 = 0;
    s32 reserved_38 = -1;
    f32 reserved_3c = 0.0f;
    f32 reserved_40 = 0.0f;
    bool reserved_44 = false;
    bool reserved_45 = true;
    bool reserved_46 = false;
    std::string reserved_48 = "";
    s32 reserved_60 = 0;
    s32 reserved_64 = 0;
    s32 reserved_68 = 3;
    s32 reserved_6c = 4;
    s32 reserved_70 = 2;
    s32 reserved_74 = 5;
    s32 reserved_78 = 6;
    // The shape tests go through the step's grid (when it has one) instead of every pair.
    bool m_UseShapeGrid = true;   // 0x7c
    bool reserved_7d = true;
    bool m_SweepAllHits = false;  // 0x7e: the probe sweeps keep every face they hit, not only the first
    bool reserved_7f = false;
    bool reserved_80 = false;

    // The height (Y) of a face's normal that tells floors, walls and ceilings apart: the cosines of
    // the angles below, set by the constructor.
    f32 m_FloorNormalY = 0.0f;      // 0x84: above this a face is a floor (m_SlopeAngleMin)
    f32 m_WalkFloorNormalY = 0.0f;  // 0x88: the same for the walk of the collision object (m_WalkFloorAngle)
    // The walk's face tests keep a face above the move's box whose normal is higher, and the probe
    // sweeps the faces whose normal is not (m_UpperFaceAngle).
    f32 m_UpperFaceNormalY = 0.0f;  // 0x8c
    f32 m_WallMinNormalY = 0.0f;    // 0x90: the lowest a wall may have (m_WallMinAngle)

    // The down pipes the player can sink into (PlayerStateManager::checkArea): the wait when one is
    // found and after a script event, how much the player still moves over one once the wait is
    // over, how fast the player is drawn to its middle, and the distances at which one is found and
    // left.
    f32 m_DownDokanFoundWait = 4.0f;    // 0x94
    f32 m_DownDokanWait = 6.0f;         // 0x98
    f32 m_DownDokanMoveScale = 0.4f;    // 0x9c
    f32 m_DownDokanStep = 0.45f;        // 0xa0
    f32 m_DownDokanRadius = 1.0f;       // 0xa4
    f32 m_DownDokanLeaveRadius = 0.875f;  // 0xa8

    // How much the shape tests without a hit position grow the shapes when placing them.
    f32 m_ShapeMargin = 0.005f;    // 0xac
    f32 reserved_b0 = -0.3f;
    bool m_NoFloorOffset = true;   // 0xb4: the player's floor offset stays 0
    f32 m_UpperFaceAngle = 114.0f;  // 0xb8: degrees, for m_UpperFaceNormalY
    bool reserved_bc = true;
    // Copied to m_NearFaceLimit before each walk of the collision object (CheckCTree::_checkMap).
    s32 m_NearFaceLimitBase = 0x100;  // 0xc0
    u32 m_HammerFaceMax = 0x200;      // 0xc4: half the most faces the hammer's swing collects from the map
    f32 reserved_c8 = 60.0f;
    bool reserved_cc = false;
    bool reserved_cd = false;
    s32 reserved_d0 = 0;
    f32 reserved_d4 = 1.25f;
    bool reserved_d8 = false;
    // The map's scene keeps a grid of its meshes (CCollisionScene::m_FaceLists), rebuilt every frame.
    bool m_UseMeshGrid = true;         // 0xd9
    bool m_EnemyHammerCollide = true;  // 0xda: enemies' "hammerhit" shapes also collide with kind 0x2000
    bool reserved_db = true;
    u8 reserved_dc = 0;
    bool reserved_dd = false;
    f32 m_WalkFloorAngle = 56.0f;      // 0xe0: degrees, for m_WalkFloorNormalY
    bool reserved_e4 = false;
    bool reserved_e5 = false;
    bool reserved_e6 = false;

    // The hammer's hit (Player::updateHammerHit): how far from it background objects are crushed and
    // grass is bent.
    f32 m_HammerCrushRadius = 1.5f;  // 0xe8
    f32 m_HammerGrassRadius = 3.0f;  // 0xec
    // The hammer's swing tests no capsule against the collected faces, none of the segments of its
    // head, or not the segment across its edge (wld::col::HammerHitCheck::sweep).
    bool m_HammerNoCapsule = false;   // 0xf0
    bool m_HammerNoSegments = false;  // 0xf1
    bool m_HammerNoEdge = false;      // 0xf2
    bool reserved_f3 = false;
    s32 m_HammerDamageTime = 4;         // 0xf4: how long the hammer's damage shape stays, in frames
    f32 m_HammerDamageDiameter = 3.0f;  // 0xf8
    f32 m_HammerHeightScale = 0.5f;     // 0xfc: of the heights HammerHitCheck::entryShapeHit compares
    // How many frames before the hit frame a contact already stops the swing.
    f32 m_HammerEarlyHitFrames = 0.001f;  // 0x100

    // The walls of MoveOnCollision: a second pass casts rays all round the character; the rays of a
    // ring, the height between two rings, what is added to the character's half width for the rays'
    // length, and how far it is pushed out beyond the wall.
    bool m_WallRingTest = true;       // 0x104
    s32 m_WallRayCount = 8;           // 0x108
    f32 m_WallRayStepY = 0.5f;        // 0x10c
    f32 m_WallRingMargin = -0.05f;    // 0x110
    f32 m_WallPushMargin = 0.01f;     // 0x114
    bool reserved_118 = false;
    f32 reserved_11c = -1.0f;
    bool reserved_120 = false;
    bool reserved_121 = false;
    bool reserved_122 = true;
    bool reserved_123 = false;
    f32 reserved_124 = 0.01f;
    bool reserved_128 = true;
    f32 reserved_12c = 0.4f;

    // The player slides on every ground, not only on ice, or never (PlayerStateManager::postCollisionCommon).
    bool m_SlideAlways = false;  // 0x130
    bool m_NoSlide = false;      // 0x131
    // How much of the last slide the player keeps (1 or more: none; Player::updatePosHistory).
    f32 m_SlideInertia = 0.038f;  // 0x134
    f32 m_HammerHitMargin = 1.0f;  // 0x138: added to the width and depth of a character's hammer hit shape
    // The floor rays of MoveOnCollision start at the character's whole half width for everyone, as
    // they do for an NPC with MAP_CHECK_LOWER_POS_HIGH.
    u8 m_WideFloorRays = false;    // 0x13c
    nn::util::Vector3fType reserved_140 = {-1.0f, 0.0f, 0.0f};
    nn::util::Vector3fType reserved_150 = {-3.0f, 0.0f, 0.0f};
    // MoveOnCollision: how close a floor's slope must be to the ground's to count as the same.
    f32 m_FloorSlopeTolerance = 0.05f;  // 0x160
    u8 m_AlwaysTestFloor = false;       // 0x164: the floor is tested in the air too
    bool m_FollowMovingGround = true;   // 0x165: the move of moving ground under a character counts
    u8 m_WallRayFromCeiling = true;     // 0x166: the wall rays start under the ceiling above the old position

    f32 m_IceSpeedFrameScale = 6.0f;  // 0x168: scales the frames the move speed takes on ice
    // The slide's friction, below and from m_SlideFastSpeed (postCollisionCommon puts one in m_Friction).
    f32 m_SlideFriction = 6.0f;       // 0x16c
    f32 m_SlideFrictionFast = 14.0f;  // 0x170
    s32 m_SlideHistoryMax = 3;        // 0x174: the frames Player::m_SlideHistory keeps
    f32 m_SlideFastSpeed = 0.1f;      // 0x178
    s32 m_IceSpeedCurve = 0;          // 0x17c: the curve the move speed takes on ice (intplGetValue)
    s32 m_MoveHistoryMax = 6;         // 0x180: the frames Player::m_MoveHistory keeps
    f32 reserved_184 = 30.0f;
    f32 reserved_188 = 0.25f;
    bool reserved_18c = true;

    // The step pass of the collision object's walls (wld::chr::PushOutOfWalls): its sphere is the
    // object's radius times a scale that grows from the least to the most over m_StepGrowTime frames
    // of standing still, and runs from m_StepBottom above the feet to the step height.
    f32 m_StepScaleMin = 0.3f;  // 0x190
    f32 m_StepScaleMax = 0.9f;  // 0x194
    f32 m_StepGrowTime = 4.0f;  // 0x198
    f32 m_StepBottom = 0.45f;   // 0x19c
    f32 reserved_1a0 = 0.72f;
    f32 reserved_1a4 = 4.3f;
    f32 reserved_1a8 = 5.0f;
    f32 reserved_1ac = 1.8000001f;
    bool reserved_1b0 = true;
    u8 reserved_1b1 = 0;
    u8 reserved_1b2 = 0;
    u8 reserved_1b3 = 0;
    u8 reserved_1b4[3] = {};
    u8 m_DrawMapMesh = 0;  // 0x1b7: draws the map mesh of the characters that have one
    f32 reserved_1b8 = 40.0f;
    bool m_UpdateMeshSphere = true;  // 0x1bc: the sphere of a character's "mesh" shape follows its map mesh
    s32 reserved_1c0 = 0x200;
    bool reserved_1c4 = false;
    s32 reserved_1c8 = 0;
    f32 reserved_1cc = 30.0f;
    // The slopes in degrees that count as slopes: steeper than a floor, less steep than a ceiling.
    f32 m_SlopeAngleMax = 125.0f;  // 0x1d0
    f32 m_SlopeAngleMin = 55.0f;   // 0x1d4
    u64 reserved_1d8 = 0;
    bool m_StayFlag = true;  // 0x1e0: the player counts as staying while a script event runs
    // The bodies of the sync bones are hidden: on characters whose map test is off, or on all of them.
    u8 m_HideSyncBonesOffMap = 0;  // 0x1e1
    u8 m_HideSyncBones = 0;        // 0x1e2
    // A body stuck in the walls keeps only the water walls at once (wld::chr::ResolveWalls).
    bool m_StuckWaterOnly = false;  // 0x1e3
    bool reserved_1e4 = true;

    // The collision object's face gathering (wld::chr::HitObj::collectNearFaces): above
    // m_NearFaceLimit faces it gathers again with a smaller box; what its first gathering kept and
    // dropped, and what its last one found and tested.
    s32 m_NearFaceLimit = 0;     // 0x1e8
    u32 reserved_1ec = 0;
    s32 m_NearFacesKept = 0;     // 0x1f0
    s32 m_NearFacesDropped = 0;  // 0x1f4
    u32 m_NearFacesFound = 0;    // 0x1f8
    u32 m_NearFacesTested = 0;   // 0x1fc
    // Frames since the player was last stuck in, or pushed out of, walls of these kinds (CheckCTree::_checkMap).
    s32 m_StuckKind15Timer = 0;   // 0x200
    s32 m_StuckWaterTimer = 0;    // 0x204
    s32 m_WallKind15Timer = 0;    // 0x208
    s32 m_WallWaterTimer = 0;     // 0x20c
    s32 m_StuckInWallsTimer = 0;  // 0x210
    u32 m_HitInfoCount = 0;       // 0x214: hit records in use (collision::hit::HitInfoList::entry)
    u32 reserved_218 = 0;
    u64 reserved_220 = 0;
    u64 reserved_228 = 0;
    u64 reserved_230 = 0;
    u32 reserved_238 = 0;
    bool m_WallsBlocked = false;  // 0x23c: a pass of the collision object's walls was blocked
    // The faces the hammer's last swing collected (twice) and tested.
    u32 m_HammerFaceCount = 0;   // 0x240
    u32 m_HammerFacePeak = 0;    // 0x244
    u32 m_HammerFaceTested = 0;  // 0x248
    u8 pad_24c[0x250 - 0x24c];
    u64 reserved_250 = 0;
    u64 reserved_258 = 0;
    u64 reserved_260 = 0;
    u64 reserved_268 = 0;
    f32 m_Friction = 0.0f;  // 0x270: the friction of the player's slide this frame
    u32 reserved_274 = 0;
    f32 m_ExtraExcludeTime = 0.0f;  // 0x278: frames left of the extra exclusion of the collision object's walls

    // The hammer's capsule turned the other way, and pointing along the swing instead of along the
    // head's direction.
    u8 m_HammerCapsuleFlip = 0;              // 0x27c
    bool m_HammerCapsuleAlongSwing = false;  // 0x27d
    bool reserved_27e = false;
    bool reserved_27f = false;
    s32 reserved_280 = 0;
    bool reserved_284 = false;
    bool reserved_285 = false;
    // Which of the hits HitFaceHitList::calcPush counts and how it takes their directions (1-7, 0
    // for the plain way).
    s32 m_HitSortMode = 7;  // 0x288
    // The ellipse test of the collision object's sphere sweeps (HitFaceHitList::sweepSphere): an
    // object whose sizes across differ is tested as an upright ellipse; m_EllipseRound tests a round
    // one that way too, and m_EllipseFlatPush keeps only the part of the push along the face's
    // normal across, for lists that ask for it. With the test on, the end of the roll and slit modes
    // clears the collision object's slope time.
    bool m_EllipseTest = true;       // 0x28c
    bool m_EllipseRound = false;     // 0x28d
    bool m_EllipseFlatPush = true;   // 0x28e
    bool m_NoPlayerMapHit = false;   // 0x28f: the player is not tested against the map
    bool reserved_290 = false;
    // What the tests did last: the hit and the push of calcPush's last ellipse push.
    math::Vec3 m_SortHitPos;  // 0x2a0
    math::Vec3 m_SortPush;    // 0x2b0
    u64 reserved_2c0 = 0;
    u64 reserved_2c8 = 0;
    bool m_DrawWallEdge = false;  // 0x2d0: draws the edge and the direction the player slides along at a wall
    // What the last ellipse test pushed by, before and after m_EllipseFlatPush, with their lengths,
    // and the second length as a percentage of the first.
    math::Vec3 m_EllipsePush;        // 0x2e0
    f32 m_EllipsePushLength = 0.0f;         // 0x2f0
    math::Vec3 m_EllipseFlatPushed;  // 0x300
    f32 m_EllipseFlatPushedLength = 0.0f;   // 0x310
    f32 m_EllipsePushPercent = 0.0f;        // 0x314

    // MoveOnCollision does not test a character that stands still.
    bool m_SkipStanding = false;      // 0x318
    bool m_PartyFloat = true;         // 0x319: partners can float on water
    bool m_UseWallMinNormalY = true;  // 0x31a: walls must reach m_WallMinNormalY
    f32 m_WallMinAngle = 144.0f;      // 0x31c: degrees, for m_WallMinNormalY
};

static_assert(sizeof(DebugFlag) == 0x320, "DebugFlag size");
static_assert(offsetof(DebugFlag, m_UseShapeGrid) == 0x7c, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_FloorNormalY) == 0x84, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_DownDokanWait) == 0x98, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_NearFaceLimitBase) == 0xc0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerNoCapsule) == 0xf0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerEarlyHitFrames) == 0x100, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SlideAlways) == 0x130, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_FloorSlopeTolerance) == 0x160, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_StepBottom) == 0x19c, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SlopeAngleMax) == 0x1d0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_StayFlag) == 0x1e0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_NearFaceLimit) == 0x1e8, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HitInfoCount) == 0x214, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HammerFaceCount) == 0x240, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_Friction) == 0x270, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_HitSortMode) == 0x288, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_NoPlayerMapHit) == 0x28f, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_SortHitPos) == 0x2a0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_DrawWallEdge) == 0x2d0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_EllipsePush) == 0x2e0, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_EllipsePushPercent) == 0x314, "DebugFlag layout");
static_assert(offsetof(DebugFlag, m_WallMinAngle) == 0x31c, "DebugFlag layout");

// The settings in use.
extern DebugFlag g_DebugFlag;

}  // namespace dbg
}  // namespace collision
