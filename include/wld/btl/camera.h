#pragma once

// The battle camera's requests (no RTTI): the object behind BattleWork::m_Camera that the
// btl::camera natives fill in. A request carries a priority and is ignored below m_PriLimit.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {

// BattleCamera::m_Flags.
const u32 CAMERA_FLAG_SHAKE_W = 1;
const u32 CAMERA_FLAG_SHAKE_H = 2;
const u32 CAMERA_FLAG_NO_MOVE_X = 4;
const u32 CAMERA_FLAG_NO_MOVE_Y = 8;
const u32 CAMERA_FLAG_NO_MOVE_Z = 0x10;
const u32 CAMERA_FLAG_POS_OFFSET = 0x20;

class BattleCamera {
public:
    // CAMERA_FLAG_*
    u32 m_Flags;
    // Cleared when the mode is set.
    s32 m_ModeStep;
    // Requests with a lower priority are ignored.
    s32 m_PriLimit;
    s32 m_Mode;
    u8 pad_10[0x24 - 0x10];
    f32 m_Zoom;
    s32 m_MoveSpeedLv;
    s32 m_ZoomSpeedLv;
    u8 pad_30[0x70 - 0x30];
    math::Vec3 m_PosOffset;
    u8 pad_80[0xa0 - 0x80];
    math::Vec3 m_CameraOffset;
    math::Vec3 m_TargetOffset;
    u8 pad_c0[0xd0 - 0xc0];
    bool m_DirectListener;
    u8 pad_d1[0xe0 - 0xd1];
    math::Vec3 m_DirectListenerPos;
    u8 pad_f0[0x160 - 0xf0];
    s32 m_ShakeTypeW;
    s32 m_ShakeTypeH;
    s32 m_ShakeFrameW;
    s32 m_ShakeFrameH;
    f32 m_ShakeCountW;
    f32 m_ShakeCountH;
    f32 m_ShakeW0;
    f32 m_ShakeW1;
    f32 m_ShakeH0;
    f32 m_ShakeH1;
    u8 pad_188[0x194 - 0x188];
    // Set when the mode is set: the camera jumps to the new mode's position.
    bool m_ModeReset;
    bool m_Limit;
    u8 pad_196[0x1a8 - 0x196];
    f32 m_ViewR;
    u8 pad_1ac[0x1b0 - 0x1ac];
    s32 m_ModeCount;
    u8 pad_1b4[0x1b8 - 0x1b4];
};

}  // namespace btl
}  // namespace wld
