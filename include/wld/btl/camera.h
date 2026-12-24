#pragma once

// The battle camera's requests (no RTTI): the object behind BattleWork::m_Camera that the
// btl::camera natives fill in. A request carries a priority and is ignored below m_PriLimit.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
class UNITPARTS;
}  // namespace unit

// BattleCamera::m_Flags.
const u32 CAMERA_FLAG_SHAKE_W = 1;
const u32 CAMERA_FLAG_SHAKE_H = 2;
const u32 CAMERA_FLAG_NO_MOVE_X = 4;
const u32 CAMERA_FLAG_NO_MOVE_Y = 8;
const u32 CAMERA_FLAG_NO_MOVE_Z = 0x10;
const u32 CAMERA_FLAG_POS_OFFSET = 0x20;
// Without it, a shake clears the pouch's first camera-shake byte (ShakeW, ShakeH).
const u32 CAMERA_FLAG_KEEP_POUCH_SHAKE = 0x40;

// A speed level the scripts have no name for (camera::CAMERA_SPEEDLV_*): each frame an eighth of the way.
const s32 CAMERA_SPEEDLV_EIGHTH = 7;

/** The battle's camera (BattleWork::m_Camera): the mode it moves by and its zoom, limits and shakes. */
class BattleCamera {
public:
    /** Clears the camera's work; BattleInit constructs it again in place. */
    BattleCamera();

    /**
     * The camera's frame: moves the 3D camera towards the position of m_Mode, with the zoom, the axis locks,
     * the offsets and the shakes (after GameCube TTYD's battleCameraMain).
     */
    void main();
    /**
     * Steps the 3D camera towards the eye (x, y, z) looking at (atX, atY, atZ) at the move and zoom speed
     * levels; `applyOffsets` adds the position offset, `clampX` keeps x near the stage; the steps are
     * returned in dX..dAtZ (after battleCameraMoveTo).
     */
    void moveTo(s32 applyOffsets, s32 clampX, f32 x, f32 y, f32 z, f32 atX, f32 atY, f32 atZ, f32* dX, f32* dY,
                f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** Sets the mode `mode` (BTL_CAMERA_MODE_*) for a request of priority `pri` (BTLCAM_PRI_*). */
    void setMode(s32 pri, s32 mode);

    /**
     * The homing modes, each with the camera as `work` too; the units and parts followed are returned in
     * units and parts (null when gone; the mode then falls back to BTL_CAMERA_MODE_DEFAULT at the lowest priority). Each
     * writes its debug name into m_ModeName. Names invented after the debug names. "かめら ゆにっとついび": follows
     * unit m_HomingUnit[0].
     */
    void modeHomingUnit(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                        f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ２ゆにっとかんついび": follows the space between two units. */
    void modeHomingUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                         f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ２ゆにっとかんずーむ": zooms on the middle of two units. */
    void modeZoomUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                       f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ぱーつついび": follows a part of a unit. */
    void modeHomingParts(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                         f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ２ぱーつかんついび": follows the space between parts of two units. */
    void modeHomingParts2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                          f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ゆにっとかんきゃくかんついび": follows the space between a unit and the audience. */
    void modeHomingUnitAudience(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ふつうにはいった": the opening of a battle entered normally. */
    void modeEntry(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY, f32* dZ,
                   f32* dAtX, f32* dAtY, f32* dAtZ);
    /** "かめら ふりー": the free move of SetMoveTo. */
    void modeMoveTo(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY, f32* dZ,
                    f32* dAtX, f32* dAtY, f32* dAtZ);

    // CAMERA_FLAG_*
    u32 m_Flags;
    // The step of the mode, or the frames the battle-entry mode has run (modeEntry); cleared when the mode is
    // set.
    union {
        s32 m_ModeStep;
        f32 m_ModeTimer;
    };
    // Requests with a lower priority are ignored.
    s32 m_PriLimit;
    s32 m_Mode;
    // What the homing modes follow (SetHomingUnit, SetHomingUnitParts, SetHomingUnitAudience):
    // two unit indices, their parts and an audience member.
    s32 m_HomingUnit[2];   // 0x10
    s32 m_HomingParts[2];  // 0x18
    s32 m_HomingAudience;  // 0x20
    f32 m_Zoom;
    // CAMERA_SPEEDLV_*: how fast the camera goes to its place, for x and y and for z.
    s32 m_MoveSpeedLv;
    s32 m_ZoomSpeedLv;
    math::Vec3 m_Pos;      // 0x30
    math::Vec3 m_PrevPos;  // 0x40
    math::Vec3 m_At;       // 0x50
    math::Vec3 m_PrevAt;   // 0x60
    math::Vec3 m_PosOffset;
    // How far the camera moved this frame (the command menu waits until it is under 0.2).
    math::Vec3 m_MoveSpeed;    // 0x80
    math::Vec3 m_AtMoveSpeed;  // 0x90
    math::Vec3 m_CameraOffset;
    math::Vec3 m_TargetOffset;
    math::Vec3 m_ListenerPos;  // 0xc0
    bool m_DirectListener;
    u8 pad_d1[0xe0 - 0xd1];
    math::Vec3 m_DirectListenerPos;
    // The free move of SetMoveTo: its interpolation, the frame count as a float and as an int,
    // the eye and at it starts from (the view's, unscaled) and where they end.
    s32 m_MoveToType;   // 0xf0
    f32 m_MoveToCount;  // 0xf4
    s32 m_MoveToFrame;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    math::Vec3 m_MoveToStartEye;  // 0x100
    math::Vec3 m_MoveToEye;       // 0x110
    math::Vec3 m_MoveToStartAt;   // 0x120
    math::Vec3 m_MoveToAt;        // 0x130
    // The positions the homing modes follow: the first unit's home position and the second's
    // hit position (or the audience member's position).
    math::Vec3 m_HomingPos[2];  // 0x140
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
    f32 m_ShakePosX;  // 0x188
    f32 m_ShakePosY;  // 0x18c
    f32 m_ViewAngle;  // 0x190
    // Set when the mode is set: the camera jumps to the new mode's position.
    bool m_ModeReset;
    bool m_Limit;
    u8 pad_196[0x198 - 0x196];
    // The eye and at heights the two-part homing mode keeps while m_Limit is set: they only go
    // down until the mode is set again.
    f32 m_LimitEyeY;  // 0x198
    f32 m_LimitAtY;   // 0x19c
    // Unknown: only cleared (the constructor, with the limit heights).
    f32 m_LimitSpare[2];  // 0x1a0
    f32 m_ViewR;
    bool m_ViewRSpare;  // Unknown: only cleared (the constructor)
    u8 pad_1ad[0x1b0 - 0x1ad];
    s32 m_ModeCount;
    u8 pad_1b4[0x1c0 - 0x1b4];
    // The mode's debug name (in Japanese, as the GameCube game's), written by the mode each frame.
    char m_ModeName[0x40];  // 0x1c0
    // Where modes 0 and 1 look from and at (mode 1 moves both in by half the zoom).
    f32 m_DefaultAt[3];   // 0x200
    f32 m_DefaultPos[3];  // 0x20c
};
static_assert(sizeof(BattleCamera) == 0x220, "BattleCamera layout");
static_assert(offsetof(BattleCamera, m_ListenerPos) == 0xc0, "BattleCamera layout");
static_assert(offsetof(BattleCamera, m_ShakePosX) == 0x188, "BattleCamera layout");
static_assert(offsetof(BattleCamera, m_DefaultPos) == 0x20c, "BattleCamera layout");

}  // namespace btl
}  // namespace wld
