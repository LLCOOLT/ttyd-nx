#pragma once

// The field camera. wld::cam::Manager (RTTI name, 0x320 bytes) drives the field's 3D camera
// (gfx::Camera, through its controller) from a stack of camera states, each a
// wld::cam::MainCamera (RTTI name, 0x630 bytes); the cam script natives read and write the
// current one. Both derive from gfx::cam::CameraState (RTTI name), which adds nothing to
// gfx::cam::Viewproj. Member names are invented from what the natives do with them
// (NAME_PROVENANCE.md); only the members the natives use are spelled out.

#include "gfx/cam/viewproj.h"
#include "math/bezier.h"
#include "math/rounded_nonuniform_spline.h"
#include "gfx/camera.h"
#include "math/vector.h"
#include "types.h"
#include "wld/cam/target.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

class CScriptArray;

namespace gfx {
namespace cam {

class CameraState : public Viewproj {
public:
    // Slot 2: the per-frame update, by `step` frames (the natives pass 0).
    virtual void update(f32 step) = 0;
};

}  // namespace cam
}  // namespace gfx

namespace wld {
namespace cam {

// A horizontal or vertical camera shift (RTTI wld::cam::Shift, 0x60 bytes; no virtual
// destructor).
class Shift {
public:
    // Slot 0: back to no shift.
    virtual void reset();
    virtual void update();
    // Slot 2: the current shift.
    virtual f32 getValue();
    virtual void calc();

    u8 pad_8;
    bool m_Use;
    u8 pad_a[0x50 - 0xa];
    bool m_AutoCentering;
    u8 pad_51[0x60 - 0x51];
};

// The listener modes (Listener::m_Mode).
enum ListenerMode {
    LISTENER_MODE_DEFAULT = 0,
    LISTENER_MODE_SCALE = 1,
    LISTENER_MODE_NEAR_XZ = 2,
    LISTENER_MODE_FIX_XYZ = 3,
    LISTENER_MODE_HOMING_Y = 4,
};

// Where a state puts the sound listener (0x24 bytes).
struct Listener {
    s32 m_Mode;
    f32 m_Param[3];
    // Where the listener was when the state was left.
    nn::util::Vector3f m_Pos;
    bool m_Disable;
    u8 pad_21;
    bool m_AlwaysHomingPlayer;
    bool m_SmoothMove;
};

// A curve of the road the camera follows, as the road player refers to it.
struct RoadCurveRef {
    bool m_Valid;
    const char* m_Name;
};

// Where the camera is on its road (no RTTI).
class RoadPlay {
public:
    u8 pad_0[0x18];
    // The curves of a compensation (a blend between two curves) and the current curve.
    RoadCurveRef m_CompEnd;
    u8 pad_28[0x80 - 0x28];
    RoadCurveRef m_Curve;
    u8 pad_90[0xd0 - 0x90];
    bool m_InComp;
    u8 pad_d1;
    bool m_IgnoreCompOnce;
    u8 pad_d3;
    f32 m_CompRate;
    u8 pad_d8[0x148 - 0xd8];
    RoadCurveRef m_CompStart;
};

// A state's road camera (no RTTI).
class RoadCamera {
public:
    u8 pad_0[8];
    RoadPlay* m_Play;
    u8 pad_10[0x1316 - 0x10];
    bool m_RecoverPlaySearch;
};

class MainCamera : public gfx::cam::CameraState {
public:
    void update(f32 step) override;  // 0x71003cb4dc
    // Slot 3: back to the state's defaults; the natives pass -1 (0x71003cad98).
    virtual void reset(s32 option);

    char m_Name[0x80];
    bool m_UseRoad;
    bool m_UseAnim;
    u8 pad_29a[0x2a0 - 0x29a];
    // The point the road camera looks at when m_Target names nothing.
    StaticTarget m_StaticTarget;
    u8 pad_2c0[0x2c4 - 0x2c0];
    // The shift of the view towards where the player moves.
    bool m_DisableShiftX;
    u8 pad_2c5[0x2d4 - 0x2c5];
    f32 m_ShiftXReserveCount;
    f32 m_ShiftXMaxSpeed;
    f32 m_ShiftXMaxAccel;
    bool m_DisableShiftY;
    u8 pad_2e1[0x2e4 - 0x2e1];
    f32 m_ShiftYRate;
    f32 m_ShiftYRateZScale;
    u8 pad_2ec[0x2f0 - 0x2ec];
    f32 m_ShiftYReserveCount;
    f32 m_ShiftYMaxSpeed;
    f32 m_ShiftYMaxAccel;
    u8 pad_2fc[0x300 - 0x2fc];
    Shift m_ShiftTranslateX;
    Shift m_ShiftTranslateY;
    u8 pad_3c0[0x480 - 0x3c0];
    // The shift that follows the party (RTTI wld::cam::PartyShift).
    Shift m_PartyShift;
    u8 pad_4e0[0x4e4 - 0x4e0];
    bool m_PausePartyShift;
    u8 pad_4e5[0x508 - 0x4e5];
    // What the road camera looks at.
    TargetHandle m_Target;
    u8 pad_528[0x5d0 - 0x528];
    // The near plane for the background while on a road; only the bottom state's is used.
    f32 m_RoadProjectionNear;
    u8 pad_5d4[0x5d8 - 0x5d4];
    RoadCamera* m_Road;
    // Set while the camera is changing to this state.
    bool m_Active;
    u8 pad_5e1[0x5f0 - 0x5e1];
    Listener m_Listener;
    u8 pad_614[0x630 - 0x614];
};

// The character whose blend phase the camera follows (0x180 bytes, no RTTI; built by
// 0x710056b4c8).
class CharacterBlend {
public:
    chr::ChrHandle m_Chr;
    u8 pad_20[0xbe - 0x20];
    bool m_Changed;
};

class Manager : public gfx::cam::CameraState {
public:
    // Slot 3: resets the current state (0x71003cdee0).
    virtual void reset(s32 option);

    // The state the natives work on.
    MainCamera* current() const { return m_States[m_Level]; }
    // True while the camera changes from the previous state to the current one.
    bool isChanging() const { return m_ChangeCount < m_ChangeFrames; }

    // Pushes a copy of the current state and changes to it over `frames` frames, the move given
    // as a type and power (math::MOVE_TYPE_*), a spline or easing curves; the curve overloads do
    // not read `pow` (the natives pass 0).
    void pushState(f32 frames, f32 pow, u32 moveType);  // 0x71003cf174
    void pushState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);  // 0x71003cf24c
    void pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);  // 0x71003cf324
    void pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);  // 0x71003cf3fc
    void pushState(f32 frames, f32 pow, CScriptArray& easing);  // 0x71003cf4d4
    void pushState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);  // 0x71003cf5ac
    void pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing);  // 0x71003cf684
    void pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);  // 0x71003cf75c
    // Pops the current state and changes back to the one below.
    void popState(f32 frames, f32 pow, u32 moveType);  // 0x71003cf834
    void popState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);  // 0x71003cf8f8
    void popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);  // 0x71003cf9bc
    void popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);  // 0x71003cfa80
    void popState(f32 frames, f32 pow, CScriptArray& easing);  // 0x71003cfb44
    void popState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);  // 0x71003cfc08
    void popState(f32 frames, f32 pow, math::bezier::EasingParam& easing);  // 0x71003cfccc
    void popState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);  // 0x71003cfd90
    // Pushes a state and starts a change to it that goes back and forth (the Period natives).
    void periodState(f32 frames, f32 pow, u32 moveType);  // 0x71003d0544
    void periodState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);  // 0x71003d06d0
    void periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);  // 0x71003d0ef4
    void periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);  // 0x71003d1070
    void periodState(f32 frames, f32 pow, CScriptArray& easing);  // 0x71003d11f4
    void periodState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);  // 0x71003d1370
    void periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing);  // 0x71003d14f4
    void periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);  // 0x71003d1670
    // After a change has started: a change still running before it leaves the previous state as
    // it was shown, and a change of no frames happens at once.
    void endChange(bool wasChanging, f32 frames) {
        if (wasChanging) {
            m_States[m_PrevLevel]->m_Active = false;
            m_States[m_PrevLevel]->copyTo(m_Camera);
            m_States[m_PrevLevel]->m_Listener.m_Pos = m_ListenerPos;
        }
        if (frames == 0.0f) {
            m_ChangeAtOnce = true;
        }
    }
    // Drops the states above `level` and changes back to it.
    void revertState(s32 level, f32 frames, f32 pow, u32 moveType);  // 0x71003cfe54
    void revertState(s32 level, f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);  // 0x71003cff4c
    void revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);  // 0x71003d0010
    void revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);  // 0x71003d0108
    void revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing);  // 0x71003d01cc
    void revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);  // 0x71003d02c4
    void revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing);  // 0x71003d0388
    void revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);  // 0x71003d0480

    gfx::CameraController* m_Controller;
    gfx::Camera* m_Camera;
    CharacterBlend* m_CharacterBlend;
    u8 pad_230[0x238 - 0x230];
    MainCamera** m_States;
    s32 m_StateCapacity;
    // The length of the change between two states, in frames, and how far it is.
    f32 m_ChangeFrames;
    u8 pad_248[0x2cc - 0x248];
    f32 m_ChangeCount;
    s32 m_PrevLevel;
    // The current state's index in m_States.
    s32 m_Level;
    u8 pad_2d8[0x2e0 - 0x2d8];
    nn::util::Vector3f m_ListenerPos;
    bool m_ChangeAtOnce;
    bool m_ForceUpdatePera;
    u8 pad_2f2[0x320 - 0x2f2];
};

// The direction to the right of the field camera, on the ground (0x71002b7d20).
math::Vec3 GetDirRight();

// The field's 3D camera.
inline gfx::Camera* GetCamera() {
    return ::g_Wld->m_GfxObj->getCamera3d();
}

// Its manager (set once the field has started).
inline Manager* GetManager() {
    return static_cast<Manager*>(GetCamera()->m_Controller->m_State);
}

}  // namespace cam
}  // namespace wld
