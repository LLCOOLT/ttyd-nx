#pragma once

// One part of a battle unit (RTTI wld::btl::unit::UNITPARTS, derived from wld::HandlePtr): the
// pieces a unit is hit on. A unit's parts form a list from BTLUNIT::m_Parts.

#include "math/vector.h"
#include "script/game.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"

namespace wld {
namespace btl {
namespace unit {

// The elements a part's defence is kept for (UNITPARTS::m_Defence, m_DefenceAttr).
enum {
    DEFENCE_NORMAL,
    DEFENCE_FIRE,
    DEFENCE_ICE,
    DEFENCE_EXP,
    DEFENCE_THUNDER,
    DEFENCE_MAX,
};

class UNITPARTS : public HandlePtr {
public:
    virtual ~UNITPARTS();

    // The part's id, from its fixed data.
    s32 getId() const { return m_Data->m_Id; }

    UNITPARTS* m_Next;
    const data::UNITPARTSFIXDATA* m_Data;
    u8 pad_20[0x30 - 0x20];
    math::Vec3 m_HomePosition;
    u8 pad_40[0x50 - 0x40];
    math::Vec3 m_OffsetPos;
    math::Vec3 m_DispOffset;
    math::Vec3 m_BaseRotate;
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_Scale;
    math::Vec3 m_BaseScale;
    f32 m_ShadowScale;
    u8 pad_c4[0x100 - 0xc4];
    f32 m_JumpFrame;
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    u8 pad_110[0x11c - 0x110];
    s32 m_MoveDirection;
    s32 m_FaceDirection;
    u8 pad_124[0x400 - 0x124];
    math::Vec3 m_HitOffset;
    u8 pad_410[0x420 - 0x410];
    math::Vec3 m_HitCursorOffset;
    s32 m_HitSortOffset;
    s32 m_Width;
    u8 pad_438[0x440 - 0x438];
    // PARTSATTR_*
    u32 m_Attribute;
    // PARTSATTRCOUNTER_*
    u32 m_CounterAttribute;
    // Indexed by DEFENCE_*.
    s32 m_Defence[DEFENCE_MAX];
    s32 m_DefenceAttr[DEFENCE_MAX];
    u8 pad_470[0x4b8 - 0x470];
    u32 m_AnimeFlags;
    u8 pad_4bc[0x4c4 - 0x4bc];
    f32 m_MotionSpeed;
    f32 m_MotionFrame;
    f32 m_PoseBlend;
    u8 pad_4d0[0x9e3 - 0x4d0];
    u8 m_Alpha;
    u8 m_Red;
    u8 m_Green;
    u8 m_Blue;
    u8 pad_9e7[0x9ed - 0x9e7];
    bool m_SoundSignalDisabled;
    u8 pad_9ee[0x9f4 - 0x9ee];
    f32 m_BarrelBombHitLeft;
    f32 m_BarrelBombHitRight;
    u8 pad_9fc[0xa00 - 0x9fc];
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
