#pragma once

// The battle's audience (no RTTI): the work object behind BattleWork::m_Audience, with a seat for
// each audience member and the items they throw. Members are named after the btl::audience
// natives that read and write them.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
}

const s32 AUDIENCE_MAX = 200;
const s32 AUDIENCE_ITEM_MAX = 100;

// One audience member.
struct AudienceMember {
    // AUDIENCE_FLAG_* (script namespace btl::audience)
    u32 m_Flags;
    s32 m_Seq;
    u8 pad_8[0xc - 0x8];
    f32 m_Count;
    f32 m_Params[4];
    s32 m_Status;
    s32 m_Kind;
    s32 m_ItemOnIndex;
    u8 pad_2c[0x50 - 0x2c];
    f32 m_PolyAnimCount;
    u8 pad_54[0x70 - 0x54];
    math::Vec3 m_Position;
    u8 pad_80[0x90 - 0x80];
    math::Vec3 m_Stretch;
    math::Vec3 m_Skew;
    math::Vec3 m_Move;
    // The script's `_Move`.
    math::Vec3 m_SubMove;
    u8 pad_d0[0xe0 - 0xd0];
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_HomePosition;
    u8 pad_110[0x120 - 0x110];
    math::Vec3 m_OffsetPosition;
    // The script's `_OffsetPosition`.
    math::Vec3 m_SubOffsetPosition;
    f32 m_Gravity;
    f32 m_Dir;
    unit::BTLUNIT* m_Target;
    s32 m_TargetAud;
    s32 m_SleepTurn;
    u8 pad_158[0x159 - 0x158];
    bool m_SoundSignal;
    u8 pad_15a[0x15b - 0x15a];
    bool m_OutOfScreenCtrl;
    u8 pad_15c[0x170 - 0x15c];
    f32 m_WorkCount;
    f32 m_WorkFrame;
    u8 pad_178[0x1b0 - 0x178];
    s32 m_ShellTurn;
    u8 pad_1b4[0x1dc - 0x1b4];
    s32 m_PakkunDstNo;
    u8 pad_1e0[0x234 - 0x1e0];
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    u8 pad_240[0x340 - 0x240];
};

// An item thrown by the audience.
struct AudienceItem {
    u32 m_Flags;
    s32 m_Seq;
    f32 m_Count;
    u8 pad_c[0x10 - 0xc];
    const char* m_ItemNo;
    u8 pad_18[0xe0 - 0x18];
};

class AudienceWork {
public:
    u32 m_BaseFlags;
    u8 pad_4[0x450 - 0x4];
    AudienceMember m_Members[AUDIENCE_MAX];
    u8 pad_28e50[0x29b50 - 0x28e50];
    AudienceItem m_Items[AUDIENCE_ITEM_MAX];
    u8 pad_2f2d0[0x2f300 - 0x2f2d0];
    f32 m_BaseNum;
    f32 m_TargetNum;
    f32 m_TargetExtraNum;
    s32 m_Num;
    u8 pad_2f310[0x2f318 - 0x2f310];
    s32 m_Max;
    u8 pad_2f31c[0x2f354 - 0x2f31c];
    s32 m_UpDownPP;
    u8 pad_2f358[0x2f3ac - 0x2f358];
    s32 m_PresentTargetId;
    u8 pad_2f3b0[0x2f648 - 0x2f3b0];
    // The audience member attacking, and where.
    s32 m_AttackAudienceNo;
    f32 m_AttackAudienceX;
    f32 m_AttackAudienceY;
    f32 m_AttackAudienceZ;
    u8 pad_2f658[0x2f720 - 0x2f658];
    bool m_LevelUpFever;
    u8 pad_2f721[0x2f728 - 0x2f721];
};

}  // namespace btl
}  // namespace wld
