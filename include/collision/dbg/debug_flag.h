#pragma once

// The collision's debug settings and counters (RTTI: collision::dbg::DebugFlag, derived from
// util::Property<DebugFlag>). One instance, built by the static initialiser of
// global/c_tree_wii_u (0x710021ed30). Only the count of hit records in use is mapped.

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
    bool m_NoItemMapHit;       // 0x08
    bool m_NoShapeHit;         // 0x09
    bool m_NoUpdatePosition;   // 0x0a
    u8 pad_00b[0x7c - 0x00b];
    // The shape tests go through the step's grid (when it has one) instead of every pair.
    bool m_UseShapeGrid;  // 0x7c
    u8 pad_07d[0xa0 - 0x07d];
    f32 m_DownDokanStep;  // 0xa0: step size toward downDokanPos (Walk::update; name invented)
    u8 pad_0a4[0xc4 - 0x0a4];
    // Half the most faces the hammer's swing collects from the map (wld::col::HitHammerMesh).
    u32 m_HammerFaceMax;  // 0xc4
    u8 pad_0c8[0xf0 - 0x0c8];
    // The hammer's swing tests no capsule against the collected faces (0xf0), none of the
    // segments of its head (0xf1), or not the segment across its edge (0xf2)
    // (wld::col::HammerHitCheck::sweep).
    bool m_HammerNoCapsule;   // 0xf0
    bool m_HammerNoSegments;  // 0xf1
    bool m_HammerNoEdge;      // 0xf2
    u8 pad_0f3[0xfc - 0x0f3];
    f32 m_HammerHeightScale;  // 0xfc: of the heights HammerHitCheck::entryShapeHit compares
    u8 pad_100[0x130 - 0x100];
    // The player slides on every ground, not only on ice (0x130), or never (0x131)
    // (PlayerStateManager::postCollisionCommon).
    bool m_SlideAlways;  // 0x130
    bool m_NoSlide;      // 0x131
    u8 pad_132[0x134 - 0x132];
    // 0x134: how much of the last slide the player keeps (1 or more: none; Player::updatePosHistory).
    f32 m_SlideInertia;
    u8 pad_138[0x168 - 0x138];
    f32 m_IceSpeedFrameScale;  // 0x168: scales the frames the move speed takes on ice
    // The slide's friction, below and from m_SlideFastSpeed (postCollisionCommon puts one in
    // m_Friction).
    f32 m_SlideFriction;      // 0x16c
    f32 m_SlideFrictionFast;  // 0x170
    u8 pad_174[0x178 - 0x174];
    f32 m_SlideFastSpeed;     // 0x178
    s32 m_IceSpeedCurve;  // 0x17c: the curve the move speed takes on ice (intplGetValue)
    s32 m_MoveHistoryMax;  // 0x180: the frames Player::m_MoveHistory keeps
    u8 pad_184[0x214 - 0x184];
    u32 m_HitInfoCount;  // 0x214: hit records in use (collision::hit::HitInfoList::entry)
    u8 pad_218[0x240 - 0x218];
    // The faces the hammer's last swing collected (0x240, 0x244) and tested (0x248).
    u32 m_HammerFaceCount;   // 0x240
    u32 m_HammerFacePeak;    // 0x244
    u32 m_HammerFaceTested;  // 0x248
    u8 pad_24c[0x270 - 0x24c];
    f32 m_Friction;  // 0x270: the friction of the player's slide this frame
    u8 pad_274[0x27d - 0x274];
    // 0x27d: the hammer's capsule points along the swing, not along the head's direction.
    bool m_HammerCapsuleAlongSwing;
    u8 pad_27e[0x28c - 0x27e];
    // 0x28c: the end of the roll mode clears the collision object's slope wait (name invented).
    bool m_ResetSlopeAfterRoll;
    u8 pad_28d[0x28f - 0x28d];
    // 0x28f: the player's height is not moved to the ground (PlayerStateManager::updateHeight).
    bool m_NoPlayerHeight;
};

// The settings (0x71025027b0).
extern DebugFlag g_DebugFlag;

}  // namespace dbg
}  // namespace collision
