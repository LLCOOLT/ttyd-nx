// The script namespace `cam`: the field camera (wld::cam::Manager and its states), its shakes,
// view, projection and sound listener.

#include <cmath>
#include <cstring>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "math/bezier.h"
#include "math/interp.h"
#include "math/quat.h"
#include "math/rounded_nonuniform_spline.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"
#include "wld/handle_serial_first.h"
#include "wld/base/model.h"
#include "wld/cam/constants.h"
#include "wld/cam/manager.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/manager.h"

using namespace wld::cam;
using wld::chr::ChrHandle;

// Script times in milliseconds become frames (60 per second).
static const f32 MSEC_TO_FRAMES = 0.060000002f;

/** Milliseconds as frames. */
static f32 MsecToFrames(f32 msec) {
    return msec * MSEC_TO_FRAMES;
}

namespace wld {
namespace cam {

/** The direction to the right of the camera, on the ground. */
math::Vec3 GetDirRight() {
    f32 sin;
    f32 cos;
    nn::util::SinCosEst(&sin, &cos, nn::util::DegreeToRadian(-GetCamera()->m_View->m_RotDeg._v[1]));
    return math::Vec3(cos, 0.0f, sin);
}

}  // namespace cam
}  // namespace wld

/** The screen position of `world`, or zero when it is behind the camera. */
static math::Vec3 ScreenPos(const math::Vec3& world, bool* result) {
    math::Vec3 screen;
    bool ok = GetCamera()->calcScreenPos(&screen, world);
    if (result != nullptr) {
        *result = ok;
    }
    if (!ok) {
        screen = math::Vec3();
    }
    as::Context::current()->done();
    return screen;
}

/** Where a place shows on the screen without the camera's effects; the zero vector when it does not. */
static math::Vec3 ScreenPosNoEft(const math::Vec3& world, bool* result) {
    math::Vec3 screen;
    bool ok = GetCamera()->calcScreenPosNoEft(&screen, world);
    if (result != nullptr) {
        *result = ok;
    }
    if (!ok) {
        screen = math::Vec3();
    }
    as::Context::current()->done();
    return screen;
}

/** A rotation from degrees to radians and back, component by component. */
static math::Vec3 DegreeToRadian(const nn::util::Vector3f& deg) {
    math::Vec3 v(deg);
    return math::Vec3(nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(v.get_x()),
                                                     nn::util::DegreeToRadian(v.get_y()),
                                                     nn::util::DegreeToRadian(v.get_z())));
}

/** Turns three angles from radians to degrees. */
static math::Vec3 RadianToDegree(const nn::util::Vector3f& rad) {
    math::Vec3 v(rad);
    return math::Vec3(nn::util::RadianToDegree(v.get_x()), nn::util::RadianToDegree(v.get_y()),
                      nn::util::RadianToDegree(v.get_z()));
}

/**
 * The view the getters read: the current state, or the camera itself before the field has a camera manager.
 */
static gfx::cam::Viewproj* GetViewproj() {
    gfx::Camera* camera = GetCamera();
    Manager* manager = static_cast<Manager*>(camera->m_Controller->m_State);
    if (manager != nullptr) {
        return manager->current();
    }
    return camera;
}

/** The view the scripts look at: that of the camera state in use. */
static gfx::cam::View* GetView() {
    gfx::Camera* camera = GetCamera();
    Manager* manager = static_cast<Manager*>(camera->m_Controller->m_State);
    return manager != nullptr ? manager->current()->m_View : camera->m_View;
}


/** Shakes the camera for a number of frames. */
static void StartShake_Step(f32 w, f32 h, f32 steps, u32 channel) {
    gfx::cam::Shake::Channel& shake = GetCamera()->m_Shake->m_Channels[channel];
    shake.m_Width = w;
    shake.m_Height = h;
    shake.m_Count = steps;
    shake.m_Frames = steps;
    shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
    as::Context::current()->done();
}


/** Shakes the camera for a number of milliseconds. */
static void StartShake_Msec(f32 w, f32 h, f32 msec, u32 channel) {
    gfx::cam::Shake::Channel& shake = GetCamera()->m_Shake->m_Channels[channel];
    f32 frames = msec * MSEC_TO_FRAMES;
    shake.m_Width = w;
    shake.m_Height = h;
    shake.m_Count = frames;
    shake.m_Frames = frames;
    shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
    as::Context::current()->done();
}


/** Lets the shake move the camera. */
static void SetShakeModeDefault() {
    GetCamera()->m_Shake->m_Mode = gfx::cam::Shake::MODE_DEFAULT;
    as::Context::current()->done();
}


/** Lets the shake blur the picture. */
static void SetShakeModeBlur() {
    GetCamera()->m_Shake->m_Mode = gfx::cam::Shake::MODE_BLUR;
    as::Context::current()->done();
}


/** Shakes the camera as in the wind, for a number of frames. */
static void StartShakeTypeWind_Step(f32 w, f32 h, f32 steps, u32 channel) {
    gfx::cam::Shake::Channel& shake = GetCamera()->m_Shake->m_Channels[channel];
    shake.m_Width = w;
    shake.m_Height = h;
    shake.m_Count = steps;
    shake.m_Frames = steps;
    shake.m_Type = gfx::cam::Shake::TYPE_WIND;
    as::Context::current()->done();
}


/** Shakes the camera as in the wind, for a number of milliseconds. */
static void StartShakeTypeWind_Msec(f32 w, f32 h, f32 msec, u32 channel) {
    gfx::cam::Shake::Channel& shake = GetCamera()->m_Shake->m_Channels[channel];
    f32 frames = msec * MSEC_TO_FRAMES;
    shake.m_Width = w;
    shake.m_Height = h;
    shake.m_Count = frames;
    shake.m_Frames = frames;
    shake.m_Type = gfx::cam::Shake::TYPE_WIND;
    as::Context::current()->done();
}


/** Stops the shake of a channel. */
static void StopShake(u32 channel) {
    GetCamera()->m_Shake->m_Channels[channel].m_Count = -1.0f;
    as::Context::current()->done();
}


/** Sets the character whose place mixes the picture's settings. */
static void SetCharacterBlendPhase(ChrHandle handle) {
    GetManager()->m_CharacterBlend->m_Chr.assign(handle.get());
    GetManager()->m_CharacterBlend->m_Changed = true;
    as::Context::current()->done();
}


/** How many camera states lie on the first one. */
static s32 GetStateLevel() {
    as::Context::current()->done();
    return GetManager()->m_Level;
}


/** Names the camera state in use, for RevertState. */
static void SetStateName(as::string name) {
    MainCamera* state = GetManager()->current();
    const char* s = name.c_str();
    size_t length = strlen(s);
    if (length >= sizeof(state->m_Name)) {
        length = sizeof(state->m_Name) - 1;
    }
    memcpy(state->m_Name, s, length);
    state->m_Name[length] = '\0';
    as::Context::current()->done();
}


/** The name of the camera state in use. */
static as::string GetStateName() {
    as::Context::current()->done();
    return as::string(GetManager()->current()->m_Name);
}


/** Lets the camera follow the map's camera roads, or not. */
static void UseRoad(bool use) {
    MainCamera* state = GetManager()->current();
    if (state->m_UseRoad != use) {
        state->m_UseRoad = use;
        if (use) {
            state->reset(-1);
        }
    }
    as::Context::current()->done();
}


/** Sets the character the camera follows. */
static void SetRoadTargetChr(ChrHandle chr) {
    wld::chr::Chr* c = chr.get();
    // A handle to nothing returns without finishing the call.
    if (c == nullptr) {
        return;
    }
    GetManager()->current()->m_Target.assign(c->m_CamTarget.get());
    as::Context::current()->done();
}


/** The character the camera follows. */
static ChrHandle GetRoadTargetChr() {
    MainCamera* state = GetManager()->current();
    Target* target = state->m_Target.get();
    Target* fallback = &state->m_StaticTarget;
    ChrHandle chr(target != nullptr ? target->getChr() : fallback->getChr());
    as::Context::current()->done();
    return chr;
}


/** Lets the camera follow a fixed place. */
static void SetRoadTargetPos(math::Vec3& pos) {
    MainCamera* state = GetManager()->current();
    state->m_Target.assign(nullptr);
    state->m_StaticTarget.m_Pos = pos;
    as::Context::current()->done();
}


/** The place the camera follows. */
static math::Vec3 GetRoadTargetPos() {
    as::Context::current()->done();
    MainCamera* state = GetManager()->current();
    Target* target = state->m_Target.get();
    Target* fallback = &state->m_StaticTarget;
    return target != nullptr ? target->getPos() : fallback->getPos();
}


/** Puts the camera at once where the road wants it. */
static void RoadReset(bool callResetCameraTarget) {
    GetManager()->current()->reset(-1);
    if (callResetCameraTarget) {
        if (wld::fld::player::Player* mario = util::GetRegistered(wld::fld::player::GetMario())) {
            mario->onPosSet();
        }
    }
    as::Context::current()->done();
}


/** The same; `recoverPlaySearch` looks for the road again. */
static void RoadReset(bool callResetCameraTarget, bool recoverPlaySearch) {
    Manager* manager = GetManager();
    manager->current()->reset(-1);
    if (callResetCameraTarget) {
        if (wld::fld::player::Player* mario = util::GetRegistered(wld::fld::player::GetMario())) {
            mario->onPosSet();
        }
    }
    if (recoverPlaySearch) {
        manager->current()->m_Road->m_RecoverPlaySearch = true;
    }
    as::Context::current()->done();
}


/** Puts the camera's target at once where the character is. */
static void ResetCameraTarget(ChrHandle chr_handle) {
    wld::chr::Chr* chr = wld::GetSerialFirst(chr_handle);
    if (chr != nullptr) {
        chr->onPosSet();
    }
    as::Context::current()->done();
}


/** The name of the camera road in use, or "". */
static as::string GetCurrentRoadCurveName() {
    as::Context::current()->done();
    RoadPlay* play = GetManager()->current()->m_Road->m_Play;
    const char* name;
    if (!play->m_Current.m_On || (name = play->m_Current.m_Curve->m_Name) == nullptr) {
        name = "";
    }
    return as::string(name);
}


/** The name of the road the camera leaves, or "". */
static as::string GetCurrentCompStartRoadCurveName() {
    as::Context::current()->done();
    RoadPlay* play = GetManager()->current()->m_Road->m_Play;
    const char* name;
    if (!play->m_Blending || !play[1].m_Target.m_On || (name = play[1].m_Target.m_Curve->m_Name) == nullptr) {
        name = "";
    }
    return as::string(name);
}


/** The name of the road the camera changes to, or "". */
static as::string GetCurrentCompEndRoadCurveName() {
    as::Context::current()->done();
    RoadPlay* play = GetManager()->current()->m_Road->m_Play;
    const char* name;
    if (!play->m_Blending || !play->m_Target.m_On || (name = play->m_Target.m_Curve->m_Name) == nullptr) {
        name = "";
    }
    return as::string(name);
}


/** How far the change between two roads is, -1 without one. */
static f32 GetCurrentCompRate() {
    as::Context::current()->done();
    RoadPlay* play = GetManager()->current()->m_Road->m_Play;
    if (!play->m_Blending) {
        return -1.0f;
    }
    return play->m_BlendT;
}


/** Ends the change between two roads at once. */
static void SetIgnoreCompOnce() {
    GetManager()->current()->m_Road->m_Play->m_FinishBlend = true;
    as::Context::current()->done();
}


/** Whether the scripts' sideways shift is on. */
static bool IsUseShiftTranslateX() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftTranslateX.m_Use;
}


/** Turns the scripts' sideways shift on or off. */
static void SetUseShiftTranslateX(bool v) {
    GetManager()->current()->m_ShiftTranslateX.m_Use = v;
    as::Context::current()->done();
}


/** Whether the sideways shift goes back to the middle by itself. */
static bool IsAutoCenteringShiftTranslateX() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftTranslateX.m_AutoCentering;
}


/** Sets whether the sideways shift goes back to the middle by itself. */
static void SetAutoCenteringShiftTranslateX(bool v) {
    GetManager()->current()->m_ShiftTranslateX.m_AutoCentering = v;
    as::Context::current()->done();
}


/** Ends the sideways shift. */
static void ResetShiftTranslateX() {
    // FAKE: through a reference, which keeps the call virtual.
    Shift& shift = GetManager()->current()->m_ShiftTranslateX;
    shift.reset();
    as::Context::current()->done();
}


/** BUG: gives the greatest acceleration of the sideways shift, not its reserve count. */
static f32 GetShiftXReserveCount() {
    as::Context::current()->done();
    // The game returns the maximum acceleration here.
    return GetManager()->current()->m_ShiftXMaxAccel;
}


/** The greatest speed of the sideways shift. */
static f32 GetShiftXMaxSpeed() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftXMaxSpeed;
}


/** The greatest acceleration of the sideways shift. */
static f32 GetShiftXMaxAccel() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftXMaxAccel;
}


/** Sets the reserve count of the sideways shift. */
static void SetShiftXReserveCount(f32 v) {
    GetManager()->current()->m_ShiftXReserveCount = v;
    as::Context::current()->done();
}


/** Sets the greatest speed of the sideways shift. */
static void SetShiftXMaxSpeed(f32 v) {
    GetManager()->current()->m_ShiftXMaxSpeed = v;
    as::Context::current()->done();
}


/** Sets the greatest acceleration of the sideways shift. */
static void SetShiftXMaxAccel(f32 v) {
    GetManager()->current()->m_ShiftXMaxAccel = v;
    as::Context::current()->done();
}


/** Turns the camera's own sideways shift on or off. */
static void SetUseShiftX(bool v) {
    GetManager()->current()->m_DisableShiftX = !v;
    as::Context::current()->done();
}


/** Whether the camera's own sideways shift is on. */
static bool IsUseShiftX() {
    as::Context::current()->done();
    return !GetManager()->current()->m_DisableShiftX;
}


/** Whether the scripts' shift up and down is on. */
static bool IsUseShiftTranslateY() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftTranslateY.m_Use;
}


/** Turns the scripts' shift up and down on or off. */
static void SetUseShiftTranslateY(bool v) {
    GetManager()->current()->m_ShiftTranslateY.m_Use = v;
    as::Context::current()->done();
}


/** Whether the shift up and down goes back to the middle by itself. */
static bool IsAutoCenteringShiftTranslateY() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftTranslateY.m_AutoCentering;
}


/** Sets whether the shift up and down goes back to the middle by itself. */
static void SetAutoCenteringShiftTranslateY(bool v) {
    GetManager()->current()->m_ShiftTranslateY.m_AutoCentering = v;
    as::Context::current()->done();
}


/** Ends the shift up and down. */
static void ResetShiftTranslateY() {
    // FAKE: through a reference, which keeps the call virtual.
    Shift& shift = GetManager()->current()->m_ShiftTranslateY;
    shift.reset();
    as::Context::current()->done();
}


/** How strong the shift up and down is. */
static f32 GetShiftYRate() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftYRate;
}


/** How much the distance counts in the shift up and down. */
static f32 GetShiftYRateZScale() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftYRateZScale;
}


/** BUG: gives the greatest acceleration of the shift up and down, not its reserve count. */
static f32 GetShiftYReserveCount() {
    as::Context::current()->done();
    // The game returns the maximum acceleration here.
    return GetManager()->current()->m_ShiftYMaxAccel;
}


/** The greatest speed of the shift up and down. */
static f32 GetShiftYMaxSpeed() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftYMaxSpeed;
}


/** The greatest acceleration of the shift up and down. */
static f32 GetShiftYMaxAccel() {
    as::Context::current()->done();
    return GetManager()->current()->m_ShiftYMaxAccel;
}


/** Sets how strong the shift up and down is. */
static void SetShiftYRate(f32 v) {
    GetManager()->current()->m_ShiftYRate = v;
    as::Context::current()->done();
}


/** Sets how much the distance counts in the shift up and down. */
static void SetShiftYRateZScale(f32 v) {
    GetManager()->current()->m_ShiftYRateZScale = v;
    as::Context::current()->done();
}


/** Sets the reserve count of the shift up and down. */
static void SetShiftYReserveCount(f32 v) {
    GetManager()->current()->m_ShiftYReserveCount = v;
    as::Context::current()->done();
}


/** Sets the greatest speed of the shift up and down. */
static void SetShiftYMaxSpeed(f32 v) {
    GetManager()->current()->m_ShiftYMaxSpeed = v;
    as::Context::current()->done();
}


/** Sets the greatest acceleration of the shift up and down. */
static void SetShiftYMaxAccel(f32 v) {
    GetManager()->current()->m_ShiftYMaxAccel = v;
    as::Context::current()->done();
}


/** Turns the camera's own shift up and down on or off. */
static void SetUseShiftY(bool v) {
    GetManager()->current()->m_DisableShiftY = !v;
    as::Context::current()->done();
}


/** Whether the camera's own shift up and down is on. */
static bool IsUseShiftY() {
    as::Context::current()->done();
    return !GetManager()->current()->m_DisableShiftY;
}


/** How far the camera is shifted sideways, by the partner and by the scripts. */
static f32 GetShiftPartyTranslateX() {
    as::Context::current()->done();
    MainCamera* state = GetManager()->current();
    // FAKE: the shifts are named through references, which keeps the calls virtual.
    Shift& party = state->m_PartyShift;
    f32 x = party.getValue();
    Shift& translate = state->m_ShiftTranslateX;
    return x + translate.getValue();
}


/** Sets how near the first camera state still draws. */
static void SetRoadProjectionNearForBg(f32 v) {
    GetManager()->m_States[0]->m_RoadProjectionNear = v;
    as::Context::current()->done();
}


/** Sets how near things are still drawn on the camera road back to 1. */
static void ResetRoadProjectionNear() {
    GetManager()->m_States[0]->m_RoadProjectionNear = 1.0f;
    as::Context::current()->done();
}

/** Clears the offsets on top of the view and the zoom: the event cameras below start from a plain view. */
static inline void ClearViewExt(gfx::cam::View* view) {
    view->m_ExtTargetRotDegOffset = math::Vec3();
    view->m_ExtPosOffset = math::Vec3();
    view->m_ExtTargetDistanceScale = 1.0f;
}

/** Quat::FromEulerianAngle (yaw z, pitch y, roll x, halves in double precision). */
static math::Quat EulerQuat(const math::Vec3& rot) {
    f32 yaw = rot.get_z(), pitch = rot.get_y(), roll = rot.get_x();
    f64 cosYaw = std::cos(yaw * 0.5);
    f64 sinYaw = std::sin(yaw * 0.5);
    f64 cosRoll = std::cos(roll * 0.5);
    f64 sinRoll = std::sin(roll * 0.5);
    f64 cosPitch = std::cos(pitch * 0.5);
    f64 sinPitch = std::sin(pitch * 0.5);
    f32 fx = static_cast<f32>(cosYaw * sinRoll * cosPitch - sinYaw * cosRoll * sinPitch);
    f32 fy = static_cast<f32>(cosYaw * cosRoll * sinPitch + sinYaw * sinRoll * cosPitch);
    f32 fw = static_cast<f32>(cosYaw * cosRoll * cosPitch + sinYaw * sinRoll * sinPitch);
    f32 fz = static_cast<f32>(sinYaw * cosRoll * cosPitch - cosYaw * sinRoll * sinPitch);
    float32x4_t v;
    v = vsetq_lane_f32(fx, v, 0);
    v = vsetq_lane_f32(fy, v, 1);
    v = vsetq_lane_f32(fz, v, 2);
    v = vsetq_lane_f32(fw, v, 3);
    return math::Quat(v);
}

/**
 * A camera exported from Maya: its position, its rotation in degrees and its vertical field of view. The
 * point it looks at lies the current target distance ahead of it. `near` and `far` are not read.
 */
static void SetMayaParam(f32 x, f32 y, f32 z, f32 rx, f32 ry, f32 rz, f32 fovy, f32 near, f32 far) {
    f32 distance = GetManager()->current()->m_View->m_TargetDistance;
    math::Vec3 back(0.0f, 0.0f, -distance);
    math::Vec3 pos(x, y, z);
    math::Vec3 rotDeg(rx, ry, rz);
    math::Quat rot = EulerQuat(rotDeg * (math::PI / 180.0f));
    math::Vec3 ahead = rot.Rotate(back);
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_TargetDistance = distance;
    view->m_At = pos + ahead;
    view->m_TargetRotDeg = math::Vec3(-rx, ry, -rz);
    view->m_TargetRotRad = DegreeToRadian(view->m_TargetRotDeg);
    view->calcTarget();
    ClearViewExt(view);
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_FovyDeg = fovy;
    projection->clearZoom();
    as::Context::current()->done();
}

/** The older form: (x, y, z) is the point looked at, at the current target distance. */
static void SetMayaParam_old(f32 x, f32 y, f32 z, f32 rx, f32 ry, f32 rz, f32 fovy, f32 near, f32 far) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    math::Vec3 at(x, y, z);
    math::Vec3 rot(-rx, ry, -rz);
    view->m_At = at;
    view->m_TargetRotDeg = rot;
    view->m_TargetRotRad = DegreeToRadian(rot);
    view->calcTarget();
    ClearViewExt(view);
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_FovyDeg = fovy;
    projection->clearZoom();
    as::Context::current()->done();
}

/** The view from `eye` to `at`, upright. */
static void SetEventParam(const math::Vec3& eye, const math::Vec3& at) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_At = at;
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_Eye = eye;
    view->calcLookAt();
    ClearViewExt(view);
    GetManager()->current()->m_Projection->clearZoom();
    as::Context::current()->done();
}

/**
 * SetEventParam with `at` moved along the line of sight to the point nearest `target_pos` (kept as is when
 * that point lies behind the eye).
 */
static void SetEventParamRecastAt(const math::Vec3& eye, const math::Vec3& at, const math::Vec3& target_pos) {
    math::Vec3 dir = at - eye;
    if (dir == math::Vec3::Zero()) {
        gfx::cam::View* view = GetManager()->current()->m_View;
        view->m_At = at;
        view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
        view->m_Eye = eye;
        view->calcLookAt();
        ClearViewExt(view);
        GetManager()->current()->m_Projection->clearZoom();
        as::Context::current()->done();
        return;
    }
    f32 t = dir.Dot(target_pos - eye) / dir.Dot(dir);
    gfx::cam::View* view;
    if (t <= 0.0f) {
        view = GetManager()->current()->m_View;
        view->m_At = at;
    } else {
        math::Vec3 newAt = eye + dir * t;
        newAt._v = vsetq_lane_f32(0.0f, newAt._v, 3);
        view = GetManager()->current()->m_View;
        view->m_At = newAt;
    }
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_Eye = eye;
    view->calcLookAt();
    ClearViewExt(view);
    GetManager()->current()->m_Projection->clearZoom();
    as::Context::current()->done();
}

/** Works out the event camera's look at `target_pos` from the view of now. */
static void RecastAt(const math::Vec3& target_pos) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    SetEventParamRecastAt(math::Vec3(view->m_Eye), math::Vec3(view->m_At), target_pos);
}
/** Looks at `at`, moving the eye `zoom` percent of the way towards it. */
static void SetEventAtParam(const math::Vec3& at, f32 zoom) {
    math::Vec3 target(at);
    gfx::cam::View* view = GetManager()->current()->m_View;
    math::Vec3 eye(view->m_Eye);
    f32 rate = zoom / 100.0f;
    view->m_At = at;
    math::Vec3 newEye = eye + (target - eye) * rate;
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_Eye = newEye;
    view->calcLookAt();
    ClearViewExt(view);
    GetManager()->current()->m_Projection->clearZoom();
    as::Context::current()->done();
}

/** Sets whether the place sounds are heard from moves smoothly. */
static void SetListenerSmoothMove(bool v) {
    GetManager()->current()->m_Listener.m_SmoothMove = v;
    as::Context::current()->done();
}


/** Sounds are heard from the usual place. */
static void SetListenerMode_Default() {
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_DEFAULT;
    listener.m_Param[0] = 0.0f;
    listener.m_Param[1] = 0.0f;
    listener.m_Param[2] = 0.0f;
    listener.m_AlwaysHomingPlayer = false;
    listener.m_SmoothMove = false;
    as::Context::current()->done();
}


/** The place sounds are heard from follows the height. */
static void SetListenerMode_HomingY() {
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_HOMING_Y;
    listener.m_Param[2] = 0.0f;
    listener.m_Param[0] = 0.0f;
    listener.m_Param[1] = 0.0f;
    listener.m_SmoothMove = false;
    as::Context::current()->done();
}


/** The place sounds are heard from is scaled. */
static void SetListenerMode_Scale(f32 scale) {
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_SCALE;
    listener.m_Param[0] = scale;
    listener.m_Param[1] = 0.0f;
    listener.m_Param[2] = 0.0f;
    listener.m_SmoothMove = false;
    as::Context::current()->done();
}


/** The place sounds are heard from stays near a point of the ground. */
static void SetListenerMode_NearXZ(f32 x, f32 z) {
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_NEAR_XZ;
    listener.m_Param[0] = x;
    listener.m_Param[1] = z;
    listener.m_Param[2] = 0.0f;
    listener.m_SmoothMove = false;
    as::Context::current()->done();
}


/** Sounds are heard from a fixed place. */
static void SetListenerMode_FixXYZ(f32 x, f32 y, f32 z) {
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_FIX_XYZ;
    listener.m_Param[0] = x;
    listener.m_Param[1] = y;
    listener.m_Param[2] = z;
    listener.m_SmoothMove = false;
    as::Context::current()->done();
}


/** Sets whether the usual place always follows the player. */
static void SetModeDefaultAlwaysHomingPlayer(bool v) {
    GetManager()->current()->m_Listener.m_AlwaysHomingPlayer = v;
    as::Context::current()->done();
}

/**
 * Moves the listener from (x0, y0, z0) to (x1, y1, z1) over `ms` milliseconds by the curve `type`
 * (intplGetValue). The native work holds the frame count, the second work the length.
 */
static void MoveListener(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, f32 ms, s32 type) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(0);
        f32 frames = ms / 16.666666f;
        as::Context::current()->m_NativeWork2.setInt(static_cast<s32>(frames));
    }
    s32 count = as::Context::current()->m_NativeWork.getInt();
    s32 frames = as::Context::current()->m_NativeWork2.getInt();
    f32 x = intplGetValue(type, x0, x1, count, frames);
    f32 y = intplGetValue(type, y0, y1, count, frames);
    f32 z = intplGetValue(type, z0, z1, count, frames);
    Listener& listener = GetManager()->current()->m_Listener;
    listener.m_Mode = LISTENER_MODE_FIX_XYZ;
    listener.m_Param[0] = x;
    listener.m_Param[1] = y;
    listener.m_Param[2] = z;
    listener.m_SmoothMove = false;
    count += static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
    as::Context* ctx = as::Context::current();
    if (count >= frames) {
        ctx->done();
        return;
    }
    ctx->m_NativeWork.setInt(count);
    as::Context::current()->wait();
}

/** Lets the camera set where sounds are heard from. */
static void EnableListener() {
    GetManager()->current()->m_Listener.m_Disable = false;
    as::Context::current()->done();
}


/** Where sounds are heard from. */
static math::Vec3 GetListenerPos() {
    as::Context::current()->done();
    return GetManager()->m_ListenerPos;
}


/** Lets a camera animation move the camera, or not. */
static void UseAnim(bool use) {
    MainCamera* state = GetManager()->current();
    state->m_UseAnim = use;
    if (use) {
        state->m_View->m_ExtTargetRotDegOffset = math::Vec3();
        state->m_View->m_ExtPosOffset = math::Vec3();
        state->m_View->m_ExtTargetDistanceScale = 1.0f;
        state->m_Projection->clearZoom();
    }
    as::Context::current()->done();
}

/**
 * The camera animation `sceneAnimCameraName` of the character's current model, from frame `animIdx`
 * (Manager::playAnim reads it back).
 */
static void SetAnim(ChrHandle asChrHandle, s32 animIdx, as::string sceneAnimCameraName) {
    gfx::models::DefaultObj* model = asChrHandle->m_ModelLoads.m_Model->getCurrentObj();
    MainCamera* state = GetManager()->current();
    const char* name = sceneAnimCameraName.c_str();
    u64 serial = 0;
    u32 type = util::HANDLE_TYPE_NONE;
    u32 index = util::HANDLE_INDEX_NONE;
    if (model != nullptr && (index = model->m_Index) != util::HANDLE_INDEX_NONE &&
        util::g_HandleSlots[type = model->m_Type][index].object == model) {
        serial = util::g_HandleSlots[type][index].serial;
    } else {
        model = nullptr;
        index = util::HANDLE_INDEX_NONE;
        type = util::HANDLE_TYPE_NONE;
    }
    state->m_AnimTarget.m_Serial = serial;
    state->m_AnimTarget.m_Index = index;
    state->m_AnimTarget.m_Type = type;
    state->m_AnimTarget.m_Object = model;
    state->m_AnimFrame = animIdx;
    if (name != nullptr) {
        strcpy(state->m_AnimName, name);
    } else {
        state->m_AnimName[0] = '\0';
    }
    as::Context::current()->done();
}

/** The view: the eye. */
static math::Vec3 GetViewEye() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_Eye);
}


/** The view: the place looked at. */
static math::Vec3 GetViewAt() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_At);
}


/** The view: the direction up. */
static math::Vec3 GetViewUp() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_Up);
}


/** The view: the twist, in degrees. */
static f32 GetViewTwistDeg() {
    as::Context::current()->done();
    return GetViewproj()->m_View->m_TwistDeg;
}


/** The view: the twist, in radians. */
static f32 GetViewTwistRad() {
    as::Context::current()->done();
    return GetViewproj()->m_View->m_TwistRad;
}


/** The view: the angles, in degrees. */
static math::Vec3 GetRotDeg() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_RotDeg);
}


/** The view: the angles, in radians. */
static math::Vec3 GetRotRad() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_RotRad);
}


/** The view: the angles around the place looked at, in degrees. */
static math::Vec3 GetViewTargetRotDeg() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_TargetRotDeg);
}


/** The view: the angles around the place looked at, in radians. */
static math::Vec3 GetViewTargetRotRad() {
    as::Context::current()->done();
    return math::Vec3(GetView()->m_TargetRotRad);
}


/** The view: the distance to the place looked at. */
static f32 GetViewTargetDistance() {
    as::Context::current()->done();
    return GetViewproj()->m_View->m_TargetDistance;
}


/** The view: the extra offset of the place. */
static math::Vec3 GetViewExtPosOffset() {
    as::Context::current()->done();
    return GetView()->m_ExtPosOffset;
}


/** The view: the extra scale of the distance. */
static f32 GetViewExtTargetDistanceScale() {
    as::Context::current()->done();
    return GetViewproj()->m_View->m_ExtTargetDistanceScale;
}


/** The view: the extra angles around the place looked at, in degrees. */
static math::Vec3 GetViewExtTargetRotDegOffset() {
    as::Context::current()->done();
    return GetView()->m_ExtTargetRotDegOffset;
}


/** Sets the view by the eye, the direction up and the place looked at. */
static void SetViewLookAt(math::Vec3 eye, math::Vec3 up, math::Vec3 at) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_At = at;
    view->m_Up = up;
    view->m_Eye = eye;
    view->calcLookAt();
    as::Context::current()->done();
}


/** Sets the view by the eye, the place looked at and the twist, in degrees. */
static void SetViewAimDeg(math::Vec3 eye, math::Vec3 at, f32 twistDeg) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_Eye = eye;
    view->m_At = at;
    view->m_TwistDeg = twistDeg;
    view->m_TwistRad = nn::util::DegreeToRadian(twistDeg);
    view->calcAim();
    as::Context::current()->done();
}


/** The same in radians. */
static void SetViewAimRad(math::Vec3 eye, math::Vec3 at, f32 twistRad) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_Eye = eye;
    view->m_At = at;
    view->m_TwistRad = twistRad;
    view->m_TwistDeg = nn::util::RadianToDegree(twistRad);
    view->calcAim();
    as::Context::current()->done();
}


/** Sets the view by the eye and its angles, in degrees. */
static void SetViewRotCamDeg(math::Vec3 eye, math::Vec3 rotDeg) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_Eye = eye;
    view->m_RotDeg = rotDeg;
    view->m_RotRad = DegreeToRadian(view->m_RotDeg);
    view->calcRotCam();
    as::Context::current()->done();
}


/** The same in radians. */
static void SetViewRotCamRad(math::Vec3 eye, math::Vec3 rotRad) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_Eye = eye;
    view->m_RotRad = rotRad;
    view->m_RotDeg = RadianToDegree(view->m_RotRad);
    view->calcRotCam();
    as::Context::current()->done();
}


/** Sets the view by the place looked at, the angles around it and the distance, in degrees. */
static void SetViewTargetDeg(math::Vec3 at, math::Vec3 targetRotDeg, f32 targetDistance) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_At = at;
    view->m_TargetRotDeg = targetRotDeg;
    view->m_TargetDistance = targetDistance;
    view->m_TargetRotRad = DegreeToRadian(view->m_TargetRotDeg);
    view->calcTarget();
    as::Context::current()->done();
}


/** The same in radians. */
static void SetViewTargetRad(math::Vec3 at, math::Vec3 targetRotRad, f32 targetDistance) {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_At = at;
    view->m_TargetRotRad = targetRotRad;
    view->m_TargetDistance = targetDistance;
    view->m_TargetRotDeg = RadianToDegree(view->m_TargetRotRad);
    view->calcTarget();
    as::Context::current()->done();
}


/** Sets the eye of the view. */
static void SetViewEye(math::Vec3 eye) {
    GetManager()->current()->m_View->m_Eye = eye;
    as::Context::current()->done();
}


/** Sets the place looked at of the view. */
static void SetViewAt(math::Vec3 at) {
    GetManager()->current()->m_View->m_At = at;
    as::Context::current()->done();
}


/** Sets the direction up of the view. */
static void SetViewUp(math::Vec3 up) {
    GetManager()->current()->m_View->m_Up = up;
    as::Context::current()->done();
}


/** Sets the view: the twist, in degrees. */
static void SetViewTwistDeg(f32 deg) {
    GetManager()->current()->m_View->m_TwistDeg = deg;
    as::Context::current()->done();
}


/** Sets the view: the twist, in radians. */
static void SetViewTwistRad(f32 rad) {
    GetManager()->current()->m_View->m_TwistRad = rad;
    as::Context::current()->done();
}


/** Sets the view: the angles, in degrees. */
static void SetViewRotDeg(math::Vec3 deg) {
    GetManager()->current()->m_View->m_RotDeg = deg;
    as::Context::current()->done();
}


/** Sets the view: the angles, in radians. */
static void SetViewRotRad(math::Vec3 rad) {
    GetManager()->current()->m_View->m_RotRad = rad;
    as::Context::current()->done();
}


/** Sets the view: the angles around the place looked at, in degrees. */
static void SetViewTargetRotDeg(math::Vec3 deg) {
    GetManager()->current()->m_View->m_TargetRotDeg = deg;
    as::Context::current()->done();
}


/** Sets the view: the angles around the place looked at, in radians. */
static void SetViewTargetRotRad(math::Vec3 rad) {
    GetManager()->current()->m_View->m_TargetRotRad = rad;
    as::Context::current()->done();
}


/** Sets the distance to the place looked at of the view. */
static void SetViewTargetDistance(f32 distance) {
    GetManager()->current()->m_View->m_TargetDistance = distance;
    as::Context::current()->done();
}


/** Sets the extra offset of the place of the view. */
static void SetViewExtPosOffset(math::Vec3 offset) {
    MainCamera* camera = GetManager()->current();
    camera->m_View->m_ExtPosOffset._v = offset._v;
    as::Context::current()->done();
}


/** Sets the extra scale of the distance of the view. */
static void SetViewExtTargetDistanceScale(f32 scale) {
    GetManager()->current()->m_View->m_ExtTargetDistanceScale = scale;
    as::Context::current()->done();
}


/** Sets the view: the extra angles around the place looked at, in degrees. */
static void SetViewExtTargetRotDegOffset(math::Vec3 offsetDeg) {
    MainCamera* camera = GetManager()->current();
    camera->m_View->m_ExtTargetRotDegOffset._v = offsetDeg._v;
    as::Context::current()->done();
}


/** Works out the rest of the view from the eye, the direction up and the place looked at. */
static void CalcViewLookAt() {
    GetManager()->current()->m_View->calcLookAt();
    as::Context::current()->done();
}


/** Works out the rest of the view from the eye, the place looked at and the twist in degrees. */
static void CalcViewAimDeg() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_TwistRad = nn::util::DegreeToRadian(view->m_TwistDeg);
    view->calcAim();
    as::Context::current()->done();
}


/** The same from the twist in radians. */
static void CalcViewAimRad() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_TwistDeg = nn::util::RadianToDegree(view->m_TwistRad);
    view->calcAim();
    as::Context::current()->done();
}


/** Works out the rest of the view from the eye and its angles in degrees. */
static void CalcViewRotCamDeg() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_RotRad = DegreeToRadian(view->m_RotDeg);
    view->calcRotCam();
    as::Context::current()->done();
}


/** The same from the angles in radians. */
static void CalcViewRotCamRad() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_RotDeg = RadianToDegree(view->m_RotRad);
    view->calcRotCam();
    as::Context::current()->done();
}


/** Works out the rest of the view from the place looked at, the distance and the angles in degrees. */
static void CalcViewTargetDeg() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_TargetRotRad = DegreeToRadian(view->m_TargetRotDeg);
    view->calcTarget();
    as::Context::current()->done();
}


/** The same from the angles in radians. */
static void CalcViewTargetRad() {
    gfx::cam::View* view = GetManager()->current()->m_View;
    view->m_TargetRotDeg = RadianToDegree(view->m_TargetRotRad);
    view->calcTarget();
    as::Context::current()->done();
}


/** The projection: the angle of view, in degrees. */
static f32 GetProjectionFovyDeg() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_FovyDeg;
}


/** The projection: the angle of view, in radians. */
static f32 GetProjectionFovyRad() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_FovyRad;
}


/** The projection: how near things are still drawn. */
static f32 GetProjectionNear() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_Near;
}


/** The projection: how far things are still drawn. */
static f32 GetProjectionFar() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_Far;
}


/** The projection: the x around which the picture is enlarged. */
static f32 GetProjectionZoomCenterX() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_ZoomCenterX;
}


/** The projection: the y around which the picture is enlarged. */
static f32 GetProjectionZoomCenterY() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_ZoomCenterY;
}


/** The projection: how much the picture is enlarged. */
static f32 GetProjectionZoomScale() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_ZoomScale;
}


/** The projection: how solid the enlarged picture is. */
static f32 GetProjectionZoomAlpha() {
    as::Context::current()->done();
    return GetManager()->current()->m_Projection->m_ZoomAlpha;
}


/** Sets the projection: the angle of view, in degrees. */
static void SetProjectionFovyDeg(f32 deg) {
    GetManager()->current()->m_Projection->m_FovyDeg = deg;
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_FovyRad = nn::util::DegreeToRadian(projection->m_FovyDeg);
    projection->setTypeToPerspective(false);
    as::Context::current()->done();
}


/** Sets the projection: the angle of view, in radians. */
static void SetProjectionFovyRad(f32 rad) {
    GetManager()->current()->m_Projection->m_FovyRad = rad;
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_FovyDeg = nn::util::RadianToDegree(projection->m_FovyRad);
    projection->setTypeToPerspective(false);
    as::Context::current()->done();
}


/** Sets how near things are still drawn of the projection. */
static void SetProjectionNear(f32 v) {
    GetManager()->current()->m_Projection->m_Near = v;
    as::Context::current()->done();
}


/** Sets how far things are still drawn of the projection. */
static void SetProjectionFar(f32 v) {
    GetManager()->current()->m_Projection->m_Far = v;
    as::Context::current()->done();
}


/** Enlarges the picture around a point of the screen. */
static void SetProjectionZoom(f32 centerX, f32 centerY, f32 scale, f32 alpha, bool clipping) {
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_ZoomCenterX = centerX;
    projection->m_ZoomCenterY = centerY;
    projection->m_ZoomScale = scale;
    projection->m_ZoomAlpha = alpha;
    projection->m_ZoomClipping = clipping;
    as::Context::current()->done();
}


/** Ends the enlargement of the picture. */
static void ClearProjectionZoom() {
    GetManager()->current()->m_Projection->clearZoom();
    as::Context::current()->done();
}


/** Lets the camera show no perspective. */
static void SetProjectionTypeToOrtho() {
    GetManager()->current()->m_Projection->setTypeToOrtho(true);
    as::Context::current()->done();
}


/** Sets how much a camera without perspective shows, by the height. */
static void SetProjectionOrthoParamByHeight(f32 h) {
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    f32 w = projection->m_Aspect * h;
    projection->m_OrthoBottom = h * -0.5f;
    projection->m_OrthoTop = h * 0.5f;
    projection->m_OrthoLeft = w * -0.5f;
    projection->m_OrthoRight = w * 0.5f;
    as::Context::current()->done();
}


/** Lets the camera show perspective. */
static void SetProjectionTypeToPersepective() {
    gfx::cam::Projection* projection = GetManager()->current()->m_Projection;
    projection->m_FovyRad = nn::util::DegreeToRadian(projection->m_FovyDeg);
    projection->setTypeToPerspective(false);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it by the kind of move `moveType`, in milliseconds.
 */
static void PushState_Msec(f32 changeMsec, u32 moveType, f32 moveTypePow) {
    GetManager()->pushState(MsecToFrames(changeMsec), moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it by the kind of move `moveType`, the turn by one
 * of its own, in milliseconds.
 */
static void PushState_Msec(f32 changeMsec, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->pushState(MsecToFrames(changeMsec), moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Puts a new camera state on the one in use and moves to it with the timing of a spline, in milliseconds. */
static void PushState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a spline, the turn by one of
 * its own, in milliseconds.
 */
static void PushState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a list of curves, in
 * milliseconds.
 */
static void PushState_Msec(f32 changeMsec, CScriptArray& bezier_array) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a list of curves, the turn by
 * one of its own, in milliseconds.
 */
static void PushState_Msec(f32 changeMsec, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Puts a new camera state on the one in use and moves to it with the timing of a curve, in milliseconds. */
static void PushState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, bezier);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a curve, the turn by one of
 * its own, in milliseconds.
 */
static void PushState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->pushState(MsecToFrames(changeMsec), 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Puts a new camera state on the one in use and moves to it by the kind of move `moveType`, in frames. */
static void PushState_Step(f32 changeStep, u32 moveType, f32 moveTypePow) {
    GetManager()->pushState(changeStep, moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it by the kind of move `moveType`, the turn by one
 * of its own, in frames.
 */
static void PushState_Step(f32 changeStep, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->pushState(changeStep, moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Puts a new camera state on the one in use and moves to it with the timing of a spline, in frames. */
static void PushState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns) {
    GetManager()->pushState(changeStep, 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a spline, the turn by one of
 * its own, in frames.
 */
static void PushState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->pushState(changeStep, 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a list of curves, in frames.
 */
static void PushState_Step(f32 changeStep, CScriptArray& bezier_array) {
    GetManager()->pushState(changeStep, 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a list of curves, the turn by
 * one of its own, in frames.
 */
static void PushState_Step(f32 changeStep, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->pushState(changeStep, 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Puts a new camera state on the one in use and moves to it with the timing of a curve, in frames. */
static void PushState_Step(f32 changeStep, math::bezier::EasingParam& bezier) {
    GetManager()->pushState(changeStep, 0.0f, bezier);
    as::Context::current()->done();
}


/**
 * Puts a new camera state on the one in use and moves to it with the timing of a curve, the turn by one of
 * its own, in frames.
 */
static void PushState_Step(f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->pushState(changeStep, 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below by the kind of move `moveType`, in milliseconds. */
static void PopState_Msec(f32 changeMsec, u32 moveType, f32 moveTypePow) {
    GetManager()->popState(MsecToFrames(changeMsec), moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below by the kind of move `moveType`, the turn by one of its own, in
 * milliseconds.
 */
static void PopState_Msec(f32 changeMsec, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->popState(MsecToFrames(changeMsec), moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a spline, in milliseconds. */
static void PopState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below with the timing of a spline, the turn by one of its own, in
 * milliseconds.
 */
static void PopState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a list of curves, in milliseconds. */
static void PopState_Msec(f32 changeMsec, CScriptArray& bezier_array) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below with the timing of a list of curves, the turn by one of its own, in
 * milliseconds.
 */
static void PopState_Msec(f32 changeMsec, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a curve, in milliseconds. */
static void PopState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, bezier);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below with the timing of a curve, the turn by one of its own, in
 * milliseconds.
 */
static void PopState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->popState(MsecToFrames(changeMsec), 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below by the kind of move `moveType`, in frames. */
static void PopState_Step(f32 changeStep, u32 moveType, f32 moveTypePow) {
    GetManager()->popState(changeStep, moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below by the kind of move `moveType`, the turn by one of its own, in
 * frames.
 */
static void PopState_Step(f32 changeStep, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->popState(changeStep, moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a spline, in frames. */
static void PopState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns) {
    GetManager()->popState(changeStep, 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below with the timing of a spline, the turn by one of its own, in frames.
 */
static void PopState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->popState(changeStep, 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a list of curves, in frames. */
static void PopState_Step(f32 changeStep, CScriptArray& bezier_array) {
    GetManager()->popState(changeStep, 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state below with the timing of a list of curves, the turn by one of its own, in
 * frames.
 */
static void PopState_Step(f32 changeStep, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->popState(changeStep, 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a curve, in frames. */
static void PopState_Step(f32 changeStep, math::bezier::EasingParam& bezier) {
    GetManager()->popState(changeStep, 0.0f, bezier);
    as::Context::current()->done();
}


/** Moves back to the camera state below with the timing of a curve, the turn by one of its own, in frames. */
static void PopState_Step(f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->popState(changeStep, 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` by the kind of move `moveType`, in milliseconds. */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, u32 moveType, f32 moveTypePow) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` by the kind of move `moveType`, the turn by one of its own,
 * in milliseconds.
 */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a spline, in milliseconds. */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, math::RoundedNonuniformSpline& rns) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a spline, the turn by one of its own, in
 * milliseconds.
 */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a list of curves, in milliseconds. */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, CScriptArray& bezier_array) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a list of curves, the turn by one of its
 * own, in milliseconds.
 */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a curve, in milliseconds. */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, math::bezier::EasingParam& bezier) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, bezier);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a curve, the turn by one of its own, in
 * milliseconds.
 */
static void RevertState_Msec(s32 stateLevel, f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->revertState(stateLevel, MsecToFrames(changeMsec), 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` by the kind of move `moveType`, in frames. */
static void RevertState_Step(s32 stateLevel, f32 changeStep, u32 moveType, f32 moveTypePow) {
    GetManager()->revertState(stateLevel, changeStep, moveTypePow, moveType);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` by the kind of move `moveType`, the turn by one of its own,
 * in frames.
 */
static void RevertState_Step(s32 stateLevel, f32 changeStep, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    GetManager()->revertState(stateLevel, changeStep, moveTypePow, moveType, moveTypeRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a spline, in frames. */
static void RevertState_Step(s32 stateLevel, f32 changeStep, math::RoundedNonuniformSpline& rns) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, rns);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a spline, the turn by one of its own, in
 * frames.
 */
static void RevertState_Step(s32 stateLevel, f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, rns, rnsRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a list of curves, in frames. */
static void RevertState_Step(s32 stateLevel, f32 changeStep, CScriptArray& bezier_array) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, bezier_array);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a list of curves, the turn by one of its
 * own, in frames.
 */
static void RevertState_Step(s32 stateLevel, f32 changeStep, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, bezier_array, bezier_arrayRot);
    as::Context::current()->done();
}


/** Moves back to the camera state at `stateLevel` with the timing of a curve, in frames. */
static void RevertState_Step(s32 stateLevel, f32 changeStep, math::bezier::EasingParam& bezier) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, bezier);
    as::Context::current()->done();
}


/**
 * Moves back to the camera state at `stateLevel` with the timing of a curve, the turn by one of its own, in
 * frames.
 */
static void RevertState_Step(s32 stateLevel, f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    GetManager()->revertState(stateLevel, changeStep, 0.0f, bezier, bezierRot);
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` by the kind of move `moveType`, in milliseconds. */
static void RevertState_Msec(as::string stateName, f32 changeMsec, u32 moveType, f32 moveTypePow) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, moveTypePow, moveType);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` by the kind of move `moveType`, the turn by one of its
 * own, in milliseconds.
 */
static void RevertState_Msec(as::string stateName, f32 changeMsec, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            // The game passes 1 for the power here.
            manager->revertState(level, frames, 1.0f, moveType, moveTypeRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a spline, in milliseconds. */
static void RevertState_Msec(as::string stateName, f32 changeMsec, math::RoundedNonuniformSpline& rns) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, rns);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a spline, the turn by one of its own,
 * in milliseconds.
 */
static void RevertState_Msec(as::string stateName, f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, rns, rnsRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a list of curves, in milliseconds. */
static void RevertState_Msec(as::string stateName, f32 changeMsec, CScriptArray& bezier_array) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, bezier_array);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a list of curves, the turn by one of
 * its own, in milliseconds.
 */
static void RevertState_Msec(as::string stateName, f32 changeMsec, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, bezier_array, bezier_arrayRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a curve, in milliseconds. */
static void RevertState_Msec(as::string stateName, f32 changeMsec, math::bezier::EasingParam& bezier) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, bezier);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a curve, the turn by one of its own,
 * in milliseconds.
 */
static void RevertState_Msec(as::string stateName, f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    f32 frames = MsecToFrames(changeMsec);
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, frames, 0.0f, bezier, bezierRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` by the kind of move `moveType`, in frames. */
static void RevertState_Step(as::string stateName, f32 changeStep, u32 moveType, f32 moveTypePow) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, moveTypePow, moveType);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` by the kind of move `moveType`, the turn by one of its
 * own, in frames.
 */
static void RevertState_Step(as::string stateName, f32 changeStep, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            // The game passes 1 for the power here.
            manager->revertState(level, changeStep, 1.0f, moveType, moveTypeRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a spline, in frames. */
static void RevertState_Step(as::string stateName, f32 changeStep, math::RoundedNonuniformSpline& rns) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, 0.0f, rns);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a spline, the turn by one of its own,
 * in frames.
 */
static void RevertState_Step(as::string stateName, f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            // The game reverts with `rns` alone here.
            manager->revertState(level, changeStep, 0.0f, rns);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a list of curves, in frames. */
static void RevertState_Step(as::string stateName, f32 changeStep, CScriptArray& bezier_array) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, 0.0f, bezier_array);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a list of curves, the turn by one of
 * its own, in frames.
 */
static void RevertState_Step(as::string stateName, f32 changeStep, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, 0.0f, bezier_array, bezier_arrayRot);
            break;
        }
    }
    as::Context::current()->done();
}


/** Moves back to the camera state called `stateName` with the timing of a curve, in frames. */
static void RevertState_Step(as::string stateName, f32 changeStep, math::bezier::EasingParam& bezier) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, 0.0f, bezier);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Moves back to the camera state called `stateName` with the timing of a curve, the turn by one of its own,
 * in frames.
 */
static void RevertState_Step(as::string stateName, f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    Manager* manager = GetManager();
    const char* name = stateName.c_str();
    for (s32 level = 0; level < manager->m_Level; level++) {
        if (strcmp(name, manager->m_States[level]->m_Name) == 0) {
            manager->revertState(level, changeStep, 0.0f, bezier, bezierRot);
            break;
        }
    }
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves by the kind of move `moveType`, in
 * milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, u32 moveType, f32 moveTypePow) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, moveTypePow, moveType);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves by the kind of move `moveType`, the
 * turn by one of its own, in milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, moveTypePow, moveType, moveTypeRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a spline, in
 * milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, rns);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a spline, the
 * turn by one of its own, in milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, rns, rnsRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a list of curves,
 * in milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, CScriptArray& bezier_array) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier_array);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a list of curves,
 * the turn by one of its own, in milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier_array, bezier_arrayRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a curve, in
 * milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a curve, the turn
 * by one of its own, in milliseconds.
 */
static void PeriodState_Msec(f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    Manager* manager = GetManager();
    f32 frames = MsecToFrames(changeMsec);
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier, bezierRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves by the kind of move `moveType`, in
 * frames.
 */
static void PeriodState_Step(f32 changeStep, u32 moveType, f32 moveTypePow) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, moveTypePow, moveType);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves by the kind of move `moveType`, the
 * turn by one of its own, in frames.
 */
static void PeriodState_Step(f32 changeStep, u32 moveType, u32 moveTypeRot, f32 moveTypePow) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, moveTypePow, moveType, moveTypeRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a spline, in
 * frames.
 */
static void PeriodState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, rns);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a spline, the
 * turn by one of its own, in frames.
 */
static void PeriodState_Step(f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, rns, rnsRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a list of curves,
 * in frames.
 */
static void PeriodState_Step(f32 changeStep, CScriptArray& bezier_array) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier_array);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a list of curves,
 * the turn by one of its own, in frames.
 */
static void PeriodState_Step(f32 changeStep, CScriptArray& bezier_array, CScriptArray& bezier_arrayRot) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier_array, bezier_arrayRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a curve, in
 * frames.
 */
static void PeriodState_Step(f32 changeStep, math::bezier::EasingParam& bezier) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/**
 * Sets anew how long the move between two states still takes, and moves with the timing of a curve, the turn
 * by one of its own, in frames.
 */
static void PeriodState_Step(f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot) {
    Manager* manager = GetManager();
    f32 frames = changeStep;
    f32 count = manager->m_ChangeCount;
    f32 length = manager->m_ChangeFrames;
    manager->periodState(frames, 0.0f, bezier, bezierRot);
    manager->endChange(count < length, frames);
    as::Context::current()->done();
}


/** Whether the camera moves from one state to another. */
static bool IsChangeState() {
    as::Context::current()->done();
    return GetManager()->isChanging();
}


/** Waits until the camera has reached its state. */
static void WaitChangeState() {
    bool changing = GetManager()->isChanging();
    as::Context* context = as::Context::current();
    if (changing) {
        context->wait();
    } else {
        context->done();
    }
}

/** How far apart two angles in degrees are (0 to 180). */
static inline f32 AngleDistance(f32 a, f32 b) {
    f32 d = a - b;
    if (d < 0.0f) {
        d = -d;
    }
    if (d > 180.0f) {
        d -= 360.0f;
    }
    if (d < 0.0f) {
        d = -d;
    }
    return d;
}

// Frames the camera must stay still for, after the first one, before the wait ends.
static const s32 CHANGE_MOVE_STILL_FRAMES = 0;

/**
 * Waits until the camera stops moving: its eye, target rotation and field of view stay within 0.01 of the
 * last frame's. The native works keep the last frame's values and how many frames in a row they held still.
 */
static void WaitChangeMove() {
    as::Context::current()->done();
    math::Vec3 eye(GetCamera()->m_View->m_Eye);
    as::Context::current()->done();
    math::Vec3 rot(GetCamera()->m_View->m_TargetRotDeg);
    f32 fovy = GetManager()->current()->m_Projection->m_FovyDeg;
    if (as::Context::current()->isFirstCall()) {
        f32 rotY = rot.get_y();
        f32 rotZ = rot.get_z();
        as::Context::current()->m_NativeWork.setFloat(eye.get_x());
        as::Context::current()->m_NativeWork2.setFloat(eye.get_y());
        as::Context::current()->m_NativeWorks[0].setFloat(eye.get_z());
        as::Context::current()->m_NativeWorks[1].setFloat(rot.get_x());
        as::Context::current()->m_NativeWorks[2].setFloat(rotY);
        as::Context::current()->m_NativeWorks[3].setFloat(rotZ);
        as::Context::current()->m_NativeWorks[4].setFloat(fovy);
        as::Context::current()->m_NativeWorks[5].setInt(0);
        as::Context::current()->wait();
        return;
    } else {
        f32 rotZ = rot.get_z();
        f32 rotY = rot.get_y();
        f32 lastEyeX = as::Context::current()->m_NativeWork.getFloat();
        f32 lastEyeY = as::Context::current()->m_NativeWork2.getFloat();
        f32 lastEyeZ = as::Context::current()->m_NativeWorks[0].getFloat();
        math::Vec3 lastEye(lastEyeX, lastEyeY, lastEyeZ);
        f32 lastRotX = as::Context::current()->m_NativeWorks[1].getFloat();
        f32 lastRotY = as::Context::current()->m_NativeWorks[2].getFloat();
        f32 lastRotZ = as::Context::current()->m_NativeWorks[3].getFloat();
        f32 lastFovy = as::Context::current()->m_NativeWorks[4].getFloat();
        s32 stillFrames = as::Context::current()->m_NativeWorks[5].getInt();
        f32 moved = (eye - lastEye).Length();
        s32 count = 0;
        bool ok = true;
        if (moved > 0.01f) {
            ok = false;
        }
        if (AngleDistance(rot.get_x(), lastRotX) > 0.01f) {
            ok = false;
        }
        if (AngleDistance(rotY, lastRotY) > 0.01f) {
            ok = false;
        }
        if (AngleDistance(rotZ, lastRotZ) > 0.01f) {
            ok = false;
        }
        if (AngleDistance(fovy, lastFovy) > 0.01f) {
            ok = false;
        }
        if (ok) {
            if (stillFrames >= CHANGE_MOVE_STILL_FRAMES) {
                as::Context* context = as::Context::current();
                // FAKE: no code; keeps the thread proxy's address live to here, which gives it
                // main's register.
                FAKE_USE_VOLATILE(&as::g_ProxyAS);
                context->done();
                return;
            }
            count = stillFrames + 1;
        }
        as::Context::current()->m_NativeWork.setFloat(eye.get_x());
        as::Context::current()->m_NativeWork2.setFloat(eye.get_y());
        as::Context::current()->m_NativeWorks[0].setFloat(eye.get_z());
        as::Context::current()->m_NativeWorks[1].setFloat(rot.get_x());
        as::Context::current()->m_NativeWorks[2].setFloat(rotY);
        as::Context::current()->m_NativeWorks[3].setFloat(rotZ);
        as::Context::current()->m_NativeWorks[4].setFloat(fovy);
        as::Context::current()->m_NativeWorks[5].setInt(count);
    }
    as::Context::current()->wait();
}

/** Lets the paper characters turn to the camera in any case. */
static void ForceUpdatePera() {
    GetManager()->m_ForceUpdatePera = true;
    as::Context::current()->done();
}


/** The direction in which the shown camera looks, in degrees. */
static f32 GetResultDir() {
    as::Context::current()->done();
    return -GetCamera()->m_View->m_RotDeg._v[1];
}

/** The direction to the right of the shown camera. */
static math::Vec3 GetResultDirRight() {
    as::Context::current()->done();
    return GetDirRight();
}
/** The camera's forward direction on the ground. */
static math::Vec3 GetResultDirFoward() {
    as::Context::current()->done();
    f32 sin;
    f32 cos;
    nn::util::SinCosEst(&sin, &cos, nn::util::DegreeToRadian(-GetCamera()->m_View->m_RotDeg._v[1]));
    return math::Vec3(-sin, 0.0f, cos);
}

// The table the octant arctangent below scales by.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

/**
 * The angle (0 to 360 degrees) of the direction (dx, dz) on the ground, by the octant approximation the
 * field uses (the same as wld::base's).
 */
static f32 GetAngleXZ(f32 dx, f32 dz) {
    f32 ax = __builtin_fabsf(dx);
    f32 az = __builtin_fabsf(dz);
    f32 angle;
    f32 base;
    if (ax > az) {
        angle = (az / ax) * 45.0f;
        f32 t = angle + angle;
        s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
        angle *= g_AtanOctantTable[index];
        if (dx >= 0.0f) {
            base = 90.0f;
            if (!(dz >= 0.0f)) {
                return base - angle;
            }
            return angle + base;
        }
        base = 270.0f;
        if (!(dz >= 0.0f)) {
            return angle + base;
        }
        return base - angle;
    }
    if (dz == 0.0f) {
        return 0.0f;
    }
    angle = (ax / az) * 45.0f;
    f32 t = angle + angle;
    s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
    angle *= g_AtanOctantTable[index];
    if (!(dz >= 0.0f)) {
        if (dx >= 0.0f) {
            return angle;
        }
        return 360.0f - angle;
    }
    base = 180.0f;
    if (!(dx >= 0.0f)) {
        return angle + base;
    }
    return base - angle;
}

/**
 * Which of the eight directions (1 to 8) `vec` points in, seen from a camera turned `dir` degrees. The
 * vector is first scaled across (`scale_whidth`) and along (`scale_depth`) the view; `diagonal_dir` (0 to 90
 * degrees) is how wide the diagonal directions are. 0 for a zero vector.
 */
static s32 GetVectorLook(f32 dir, math::Vec3 vec, f32 diagonal_dir, f32 scale_whidth, f32 scale_depth) {
    as::Context::current()->done();
    f32 clamped = diagonal_dir > 90.0f ? 90.0f : diagonal_dir;
    math::Vec3 v = vec;
    f32 rad = nn::util::DegreeToRadian(-dir);
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    f32 across = cos * v.get_x() - sin * v.get_z();
    f32 along = sin * v.get_x() + cos * v.get_z();
    across *= scale_whidth;
    along *= scale_depth;
    rad = nn::util::DegreeToRadian(dir);
    sin = std::sin(rad);
    cos = std::cos(rad);
    math::Vec3 look;
    look.set_x(cos * across - sin * along);
    look.set_z(sin * across + cos * along);
    if (!look.Normalize()) {
        return 0;
    }
    if (look == math::Vec3::Zero()) {
        return 0;
    }
    f32 diagonal = 0.0f;
    if (!(diagonal_dir < 0.0f)) {
        diagonal = clamped / 90.0f;
    }
    f32 angle = std::fmod(180.0f - GetAngleXZ(look.get_x(), look.get_z()) + dir, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f) + 0.0f;
    f32 octant = angle / 45.0f;
    s32 index = static_cast<s32>(octant);
    f32 width = (index & 1) ? diagonal : 1.0f - diagonal;
    width *= 45.0f;
    // FAKE: a second truncation of `octant` (kept apart from `index`'s) so the start of the
    // octant is computed with fcvtzs/scvtf in s registers and its 45 shared with the divide.
    FAKE_VALUE_FP(octant);
    f32 base = static_cast<s32>(octant) * 45.0f;
    // Past the middle of a diagonal (or straight) section, the next direction.
    if (width <= 0.0f) {
        index++;
    } else if (!(width >= 45.0f)) {
        index += !(angle - base <= width);
    }
    return (index & 7) + 1;
}

/** How far the shown camera looks up or down, in degrees. */
static f32 GetResultRoll() {
    as::Context::current()->done();
    return GetCamera()->m_View->m_RotDeg._v[0];
}


/** The shown view: the eye. */
static math::Vec3 GetResultViewEye() {
    as::Context::current()->done();
    // The game ends the native twice here.
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_Eye);
}


/** The shown view: the place looked at. */
static math::Vec3 GetResultViewAt() {
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_At);
}


/** The shown view: the direction up. */
static math::Vec3 GetResultViewUp() {
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_Up);
}


/** The shown view: the twist, in degrees. */
static f32 GetResultViewTwistDeg() {
    as::Context::current()->done();
    return GetCamera()->m_View->m_TwistDeg;
}


/** The shown view: the twist, in radians. */
static f32 GetResultViewTwistRad() {
    as::Context::current()->done();
    return GetCamera()->m_View->m_TwistRad;
}


/** The shown view: the angles, in degrees. */
static math::Vec3 GetResultViewRotDeg() {
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_RotDeg);
}


/** The shown view: the angles, in radians. */
static math::Vec3 GetResultViewRotRad() {
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_RotRad);
}


/** The shown view: the angles around the place looked at, in degrees. */
static math::Vec3 GetResultViewTargetRotDeg() {
    as::Context::current()->done();
    // The game ends the native twice here.
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_TargetRotDeg);
}


/** The shown view: the angles around the place looked at, in radians. */
static math::Vec3 GetResultViewTargetRotRad() {
    as::Context::current()->done();
    return math::Vec3(GetCamera()->m_View->m_TargetRotRad);
}


/** The shown view: the distance to the place looked at. */
static f32 GetResultViewTargetDistance() {
    as::Context::current()->done();
    return GetCamera()->m_View->m_TargetDistance;
}


/** The shown view: the extra offset of the place. */
static math::Vec3 GetResultViewExtPosOffset(math::Vec3 offset) {
    as::Context::current()->done();
    return GetCamera()->m_View->m_ExtPosOffset;
}


/** The shown view: the extra scale of the distance. */
static f32 GetResultViewExtTargetDistanceScale(f32 scale) {
    as::Context::current()->done();
    return GetCamera()->m_View->m_ExtTargetDistanceScale;
}


/** The shown view: the extra angles around the place looked at, in degrees. */
static math::Vec3 GetResultViewExtTargetRotDegOffset() {
    as::Context::current()->done();
    return GetCamera()->m_View->m_ExtTargetRotDegOffset;
}


/** The shown projection: the angle of view, in degrees. */
static f32 GetResultProjectionFovyDeg() {
    as::Context::current()->done();
    return GetCamera()->m_Projection->m_FovyDeg;
}


/** The shown projection: the angle of view, in radians. */
static f32 GetResultProjectionFovyRad() {
    as::Context::current()->done();
    return GetCamera()->m_Projection->m_FovyRad;
}


/** The shown projection: how near things are still drawn. */
static f32 GetResultProjectionNear() {
    as::Context::current()->done();
    return GetCamera()->m_Projection->m_Near;
}


/** The shown projection: how far things are still drawn. */
static f32 GetResultProjectionFar() {
    as::Context::current()->done();
    return GetCamera()->m_Projection->m_Far;
}


/** Where a place shows on the screen; `result`, when given, tells whether it does. */
static math::Vec3 GetScreenPos(const math::Vec3& world, bool* result) {
    return ScreenPos(world, result);
}


/** Where a place shows on the screen. */
static math::Vec3 GetScreenPos(const math::Vec3& world) {
    return ScreenPos(world, nullptr);
}


/** Where a place shows on the screen without the camera's effects; `result` tells whether it does. */
static math::Vec3 GetScreenPosNoEft(const math::Vec3& world, bool* result) {
    return ScreenPosNoEft(world, result);
}


/** Where a place shows on the screen without the camera's effects. */
static math::Vec3 GetScreenPosNoEft(const math::Vec3& world) {
    return ScreenPosNoEft(world, nullptr);
}


/** Whether a place is on the screen. */
static bool IsScreenPos(const math::Vec3& world) {
    math::Vec3 screen;
    bool result = GetCamera()->calcScreenPos(&screen, world);
    if (screen.get_x() < -1.0f || screen.get_x() > 1.0f) {
        return false;
    }
    if (screen.get_y() < -1.0f || screen.get_y() > 1.0f) {
        return false;
    }
    as::Context::current()->done();
    return result;
}


/** Whether a place is on the screen without the camera's effects. */
static bool IsScreenPosNoEft(const math::Vec3& world) {
    math::Vec3 screen;
    bool result = GetCamera()->calcScreenPosNoEft(&screen, world);
    if (screen.get_x() < -1.0f || screen.get_x() > 1.0f) {
        return false;
    }
    if (screen.get_y() < -1.0f || screen.get_y() > 1.0f) {
        return false;
    }
    as::Context::current()->done();
    return result;
}

/**
 * The world position at screen point `screen` moved by `offset`, at the depth where the character, drawn
 * `scale` times as large, fills half the screen's height (the offset is scaled by its hit size and the 16:9
 * screen).
 */
// FAKE: `always_inline` helper holding unnamed `(height / scale) * 0.5f` suppresses its DBG_VALUE
// across SinCos (so A57FPLoadBalancing merges all FP chains); `s0` and `x2` arguments preserve `s * x2`
// operand order; non-anonymous scope prevents ArgumentPromotion from hoisting `chr->m_HitWidth` and `offset`.
struct ScreenToWorldHelper {
    f32 m_HalfHeight;

    /** The place of the map under a point of the screen, for a character of this height. */
    __attribute__((always_inline)) inline math::Vec3 calc(f32 s0, f32 x2, wld::Manager* wld,
                                                          const wld::chr::Chr* chr, f32 height,
                                                          const math::Vec3& screen, const math::Vec3& offset, f32 scale,
                                                          f32 x, f32 sign) const {
        f32 s = nn::util::detail::SinCoefficients[1] - s0 * x2;
        s = x2 * s - nn::util::detail::SinCoefficients[2];
        s = nn::util::detail::SinCoefficients[3] + x2 * s;
        s = x2 * s - nn::util::detail::SinCoefficients[4];
        s = x2 * s + 1.0f;
        s = x * s;
        f32 c = nn::util::detail::CosCoefficients[0];
        c = nn::util::detail::CosCoefficients[1] - c * x2;
        c = x2 * c - nn::util::detail::CosCoefficients[2];
        c = nn::util::detail::CosCoefficients[3] + x2 * c;
        c = x2 * c - nn::util::detail::CosCoefficients[4];
        f32 width = chr->m_HitWidth;
        math::Vec3 world;
        f32 aspect = width / height;
        c = x2 * c + 1.0f;
        f32 offsetY = offset.get_y() * scale;
        f32 offsetY2 = offsetY + offsetY;
        f32 offsetX = offset.get_x() * scale;
        f32 offsetX2 = offsetX + offsetX;
        c = sign * c;
        f32 tan = s / c;
        FAKE_VALUE_FP(tan);  // FAKE: pin tan before screen load
        FAKE_BARRIER();      // FAKE: keep `screen` load after `tan`
        f32 sx = screen.get_x();
        f32 sy = screen.get_y();
        FAKE_BARRIER();      // FAKE: keep Pre-RA schedule before `point`
        // FAKE: raise Reassociate rank of `offsetY2` above `sy` (`sy + offsetY2`), x3 preserves mod-3 Cortex-A57 uop slot at `@19c`
        FAKE_VALUE_FP(offsetY2);
        FAKE_VALUE_FP(offsetY2);
        FAKE_VALUE_FP(offsetY2);
        math::Vec3 point;
        point.set_x(sx + (aspect * offsetX2 * (16.0f / 9.0f)));
        point.set_y(sy + offsetY2);
        wld->m_GfxObj->getCamera3d()->calcWorldPos(&world, point, m_HalfHeight / tan);
        return world;
    }
};

/** The place of the map where the character `handle` would show at a point of the screen. */
static math::Vec3 GetScreenToWorldPos(const math::Vec3& screen, ChrHandle handle, const math::Vec3& offset, f32 scale) {
    wld::chr::Chr* chr = handle.operator->();
    f32 height = chr->m_HitHeight;
    wld::Manager* wld = ::g_Wld;
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, nn::util::DegreeToRadian(wld->m_GfxObj->getCamera3d()->m_Projection->m_FovyDeg * 0.5f));
    math::Vec3 world = ScreenToWorldHelper{(height / scale) * 0.5f}.calc(
        nn::util::detail::SinCoefficients[0], x * x, wld, chr, height, screen, offset, scale, x, sign);
    as::Context::current()->done();
    return world;
}

/** Moves the camera on by one step without time passing. */
static void MainProcess() {
    GetCamera()->m_Controller->m_State->update(0.0f);
    GetCamera()->m_Controller->update(0.0f);
    GetManager()->current()->update(0.0f);
    as::Context::current()->done();
}


/** Stops the shift of the camera towards the partner. */
static void PausePartyShift() {
    GetManager()->current()->m_PartyShift.m_Paused = true;
    as::Context::current()->done();
}


/** Lets the camera shift towards the partner again. */
static void ResumePartyShift() {
    GetManager()->current()->m_PartyShift.m_Paused = false;
    as::Context::current()->done();
}


static as::RegisterGlobalProperty s_VECTOR_LOOK_NONE("cam", "const as_s32 VECTOR_LOOK_NONE", &VECTOR_LOOK_NONE);
static as::RegisterGlobalProperty s_VECTOR_LOOK_BACK("cam", "const as_s32 VECTOR_LOOK_BACK", &VECTOR_LOOK_BACK);
static as::RegisterGlobalProperty s_VECTOR_LOOK_RIGHT_BACK("cam", "const as_s32 VECTOR_LOOK_RIGHT_BACK", &VECTOR_LOOK_RIGHT_BACK);
static as::RegisterGlobalProperty s_VECTOR_LOOK_RIGHT("cam", "const as_s32 VECTOR_LOOK_RIGHT", &VECTOR_LOOK_RIGHT);
static as::RegisterGlobalProperty s_VECTOR_LOOK_RIGHT_FRONT("cam", "const as_s32 VECTOR_LOOK_RIGHT_FRONT", &VECTOR_LOOK_RIGHT_FRONT);
static as::RegisterGlobalProperty s_VECTOR_LOOK_FRONT("cam", "const as_s32 VECTOR_LOOK_FRONT", &VECTOR_LOOK_FRONT);
static as::RegisterGlobalProperty s_VECTOR_LOOK_LEFT_FRONT("cam", "const as_s32 VECTOR_LOOK_LEFT_FRONT", &VECTOR_LOOK_LEFT_FRONT);
static as::RegisterGlobalProperty s_VECTOR_LOOK_LEFT("cam", "const as_s32 VECTOR_LOOK_LEFT", &VECTOR_LOOK_LEFT);
static as::RegisterGlobalProperty s_VECTOR_LOOK_LEFT_BACK("cam", "const as_s32 VECTOR_LOOK_LEFT_BACK", &VECTOR_LOOK_LEFT_BACK);
static as::RegisterGlobalProperty s_VECTOR_LOOK_num("cam", "const as_s32 VECTOR_LOOK_num", &VECTOR_LOOK_num);
static as::RegisterGlobalFunction s_StartShake_Step("cam", asFUNCTION(StartShake_Step), "void StartShake_Step(as_f32 w, as_f32 h, as_f32 steps, u32 channel=0)");
static as::RegisterGlobalFunction s_StartShake_Msec("cam", asFUNCTION(StartShake_Msec), "void StartShake_Msec(as_f32 w, as_f32 h, as_f32 msec, u32 channel=0)");
static as::RegisterGlobalFunction s_SetShakeModeDefault("cam", asFUNCTION(SetShakeModeDefault), "void SetShakeModeDefault()");
static as::RegisterGlobalFunction s_SetShakeModeBlur("cam", asFUNCTION(SetShakeModeBlur), "void SetShakeModeBlur()");
static as::RegisterGlobalFunction s_StartShakeTypeWind_Step("cam", asFUNCTION(StartShakeTypeWind_Step), "void StartShakeTypeWind_Step(as_f32 w, as_f32 h, as_f32 steps, u32 channel=0)");
static as::RegisterGlobalFunction s_StartShakeTypeWind_Msec("cam", asFUNCTION(StartShakeTypeWind_Msec), "void StartShakeTypeWind_Msec(as_f32 w, as_f32 h, as_f32 msec, u32 channel=0)");
static as::RegisterGlobalFunction s_StopShake("cam", asFUNCTION(StopShake), "void StopShake(u32 channel=0)");
static as::RegisterGlobalFunction s_SetCharacterBlendPhase("cam", asFUNCTION(SetCharacterBlendPhase), "void SetCharacterBlendPhase(chr::Handle handle)");
static as::RegisterGlobalFunction s_GetStateLevel("cam", asFUNCTION(GetStateLevel), "int GetStateLevel()");
static as::RegisterGlobalFunction s_SetStateName("cam", asFUNCTION(SetStateName), "void SetStateName(::string name)");
static as::RegisterGlobalFunction s_GetStateName("cam", asFUNCTION(GetStateName), "::string GetStateName()");
static as::RegisterGlobalFunction s_UseRoad("cam", asFUNCTION(UseRoad), "void UseRoad(bool use)");
static as::RegisterGlobalFunction s_SetRoadTargetChr("cam", asFUNCTION(SetRoadTargetChr), "void SetRoadTargetChr(chr::Handle chr)");
static as::RegisterGlobalFunction s_GetRoadTargetChr("cam", asFUNCTION(GetRoadTargetChr), "chr::Handle GetRoadTargetChr()");
static as::RegisterGlobalFunction s_SetRoadTargetPos("cam", asFUNCTION(SetRoadTargetPos), "void SetRoadTargetPos( math::Vec3 &pos )");
static as::RegisterGlobalFunction s_GetRoadTargetPos("cam", asFUNCTION(GetRoadTargetPos), "math::Vec3 GetRoadTargetPos( void )");
static as::RegisterGlobalFunction s_RoadReset("cam", asFUNCTIONPR(RoadReset, (bool), void), "void RoadReset(bool callResetCameraTarget = true)");
static as::RegisterGlobalFunction s_RoadReset2("cam", asFUNCTIONPR(RoadReset, (bool, bool), void), "void RoadReset(bool callResetCameraTarget, bool recoverPlaySearch)");
static as::RegisterGlobalFunction s_ResetCameraTarget("cam", asFUNCTION(ResetCameraTarget), "void ResetCameraTarget(chr::Handle chr_handle = player::GetHandle())");
static as::RegisterGlobalFunction s_GetCurrentRoadCurveName("cam", asFUNCTION(GetCurrentRoadCurveName), "::string GetCurrentRoadCurveName()");
static as::RegisterGlobalFunction s_GetCurrentCompStartRoadCurveName("cam", asFUNCTION(GetCurrentCompStartRoadCurveName), "::string GetCurrentCompStartRoadCurveName()");
static as::RegisterGlobalFunction s_GetCurrentCompEndRoadCurveName("cam", asFUNCTION(GetCurrentCompEndRoadCurveName), "::string GetCurrentCompEndRoadCurveName()");
static as::RegisterGlobalFunction s_GetCurrentCompRate("cam", asFUNCTION(GetCurrentCompRate), "as_f32 GetCurrentCompRate()");
static as::RegisterGlobalFunction s_SetIgnoreCompOnce("cam", asFUNCTION(SetIgnoreCompOnce), "void SetIgnoreCompOnce()");
static as::RegisterGlobalFunction s_IsUseShiftTranslateX("cam", asFUNCTION(IsUseShiftTranslateX), "bool IsUseShiftTranslateX()");
static as::RegisterGlobalFunction s_SetUseShiftTranslateX("cam", asFUNCTION(SetUseShiftTranslateX), "void SetUseShiftTranslateX(bool v)");
static as::RegisterGlobalFunction s_IsAutoCenteringShiftTranslateX("cam", asFUNCTION(IsAutoCenteringShiftTranslateX), "bool IsAutoCenteringShiftTranslateX()");
static as::RegisterGlobalFunction s_SetAutoCenteringShiftTranslateX("cam", asFUNCTION(SetAutoCenteringShiftTranslateX), "void SetAutoCenteringShiftTranslateX(bool v)");
static as::RegisterGlobalFunction s_ResetShiftTranslateX("cam", asFUNCTION(ResetShiftTranslateX), "void ResetShiftTranslateX()");
static as::RegisterGlobalFunction s_GetShiftXReserveCount("cam", asFUNCTION(GetShiftXReserveCount), "float GetShiftXReserveCount()");
static as::RegisterGlobalFunction s_GetShiftXMaxSpeed("cam", asFUNCTION(GetShiftXMaxSpeed), "float GetShiftXMaxSpeed()");
static as::RegisterGlobalFunction s_GetShiftXMaxAccel("cam", asFUNCTION(GetShiftXMaxAccel), "float GetShiftXMaxAccel()");
static as::RegisterGlobalFunction s_SetShiftXReserveCount("cam", asFUNCTION(SetShiftXReserveCount), "void SetShiftXReserveCount(float v)");
static as::RegisterGlobalFunction s_SetShiftXMaxSpeed("cam", asFUNCTION(SetShiftXMaxSpeed), "void SetShiftXMaxSpeed(float v)");
static as::RegisterGlobalFunction s_SetShiftXMaxAccel("cam", asFUNCTION(SetShiftXMaxAccel), "void SetShiftXMaxAccel(float v)");
static as::RegisterGlobalFunction s_SetUseShiftX("cam", asFUNCTION(SetUseShiftX), "void SetUseShiftX(bool v)");
static as::RegisterGlobalFunction s_IsUseShiftX("cam", asFUNCTION(IsUseShiftX), "bool IsUseShiftX()");
static as::RegisterGlobalFunction s_IsUseShiftTranslateY("cam", asFUNCTION(IsUseShiftTranslateY), "bool IsUseShiftTranslateY()");
static as::RegisterGlobalFunction s_SetUseShiftTranslateY("cam", asFUNCTION(SetUseShiftTranslateY), "void SetUseShiftTranslateY(bool v)");
static as::RegisterGlobalFunction s_IsAutoCenteringShiftTranslateY("cam", asFUNCTION(IsAutoCenteringShiftTranslateY), "bool IsAutoCenteringShiftTranslateY()");
static as::RegisterGlobalFunction s_SetAutoCenteringShiftTranslateY("cam", asFUNCTION(SetAutoCenteringShiftTranslateY), "void SetAutoCenteringShiftTranslateY(bool v)");
static as::RegisterGlobalFunction s_ResetShiftTranslateY("cam", asFUNCTION(ResetShiftTranslateY), "void ResetShiftTranslateY()");
static as::RegisterGlobalFunction s_GetShiftYRate("cam", asFUNCTION(GetShiftYRate), "float GetShiftYRate()");
static as::RegisterGlobalFunction s_GetShiftYRateZScale("cam", asFUNCTION(GetShiftYRateZScale), "float GetShiftYRateZScale()");
static as::RegisterGlobalFunction s_GetShiftYReserveCount("cam", asFUNCTION(GetShiftYReserveCount), "float GetShiftYReserveCount()");
static as::RegisterGlobalFunction s_GetShiftYMaxSpeed("cam", asFUNCTION(GetShiftYMaxSpeed), "float GetShiftYMaxSpeed()");
static as::RegisterGlobalFunction s_GetShiftYMaxAccel("cam", asFUNCTION(GetShiftYMaxAccel), "float GetShiftYMaxAccel()");
static as::RegisterGlobalFunction s_SetShiftYRate("cam", asFUNCTION(SetShiftYRate), "void SetShiftYRate(float v)");
static as::RegisterGlobalFunction s_SetShiftYRateZScale("cam", asFUNCTION(SetShiftYRateZScale), "void SetShiftYRateZScale(float v)");
static as::RegisterGlobalFunction s_SetShiftYReserveCount("cam", asFUNCTION(SetShiftYReserveCount), "void SetShiftYReserveCount(float v)");
static as::RegisterGlobalFunction s_SetShiftYMaxSpeed("cam", asFUNCTION(SetShiftYMaxSpeed), "void SetShiftYMaxSpeed(float v)");
static as::RegisterGlobalFunction s_SetShiftYMaxAccel("cam", asFUNCTION(SetShiftYMaxAccel), "void SetShiftYMaxAccel(float v)");
static as::RegisterGlobalFunction s_SetUseShiftY("cam", asFUNCTION(SetUseShiftY), "void SetUseShiftY(bool v)");
static as::RegisterGlobalFunction s_IsUseShiftY("cam", asFUNCTION(IsUseShiftY), "bool IsUseShiftY()");
static as::RegisterGlobalFunction s_GetShiftPartyTranslateX("cam", asFUNCTION(GetShiftPartyTranslateX), "float GetShiftPartyTranslateX()");
static as::RegisterGlobalFunction s_SetRoadProjectionNearForBg("cam", asFUNCTION(SetRoadProjectionNearForBg), "void SetRoadProjectionNearForBg(as_f32 v = 10.f)");
static as::RegisterGlobalFunction s_ResetRoadProjectionNear("cam", asFUNCTION(ResetRoadProjectionNear), "void ResetRoadProjectionNear()");
static as::RegisterGlobalFunction s_SetMayaParam("cam", asFUNCTION(SetMayaParam), "void SetMayaParam(as_f32 x, as_f32 y, as_f32 z, as_f32 rx, as_f32 ry, as_f32 rz, as_f32 fovy=0.0f, as_f32 near=0.0f, as_f32 far=0.0f)");
static as::RegisterGlobalFunction s_SetMayaParam_old("cam", asFUNCTION(SetMayaParam_old), "void SetMayaParam_old(as_f32 x, as_f32 y, as_f32 z, as_f32 rx, as_f32 ry, as_f32 rz, as_f32 fovy=0.0f, as_f32 near=0.0f, as_f32 far=0.0f)");
static as::RegisterGlobalFunction s_SetEventParam("cam", asFUNCTION(SetEventParam), "void SetEventParam(const math::Vec3& eye, const math::Vec3& at)");
static as::RegisterGlobalFunction s_SetEventParamRecastAt("cam", asFUNCTION(SetEventParamRecastAt), "void SetEventParamRecastAt(const math::Vec3& eye, const math::Vec3& at, const math::Vec3& target_pos)");
static as::RegisterGlobalFunction s_RecastAt("cam", asFUNCTION(RecastAt), "void RecastAt(const math::Vec3& target_pos)");
static as::RegisterGlobalFunction s_SetEventAtParam("cam", asFUNCTION(SetEventAtParam), "void SetEventAtParam(const math::Vec3& at, float zoom)");
static as::RegisterGlobalFunction s_SetListenerSmoothMove("cam", asFUNCTION(SetListenerSmoothMove), "void SetListenerSmoothMove(bool v)");
static as::RegisterGlobalFunction s_SetListenerMode_Default("cam", asFUNCTION(SetListenerMode_Default), "void SetListenerMode_Default()");
static as::RegisterGlobalFunction s_SetListenerMode_HomingY("cam", asFUNCTION(SetListenerMode_HomingY), "void SetListenerMode_HomingY()");
static as::RegisterGlobalFunction s_SetListenerMode_Scale("cam", asFUNCTION(SetListenerMode_Scale), "void SetListenerMode_Scale( as_f32 scale )");
static as::RegisterGlobalFunction s_SetListenerMode_NearXZ("cam", asFUNCTION(SetListenerMode_NearXZ), "void SetListenerMode_NearXZ( as_f32 x, as_f32 z )");
static as::RegisterGlobalFunction s_SetListenerMode_FixXYZ("cam", asFUNCTION(SetListenerMode_FixXYZ), "void SetListenerMode_FixXYZ( as_f32 x, as_f32 y, as_f32 z )");
static as::RegisterGlobalFunction s_SetModeDefaultAlwaysHomingPlayer("cam", asFUNCTION(SetModeDefaultAlwaysHomingPlayer), "void SetModeDefaultAlwaysHomingPlayer(bool v)");
static as::RegisterGlobalFunction s_MoveListener("cam", asFUNCTION(MoveListener), "void MoveListener( as_f32 x0, as_f32 y0, as_f32 z0, as_f32 x1, as_f32 y1, as_f32 z1, as_f32 ms, int type )");
static as::RegisterGlobalFunction s_EnableListener("cam", asFUNCTION(EnableListener), "void EnableListener()");
static as::RegisterGlobalFunction s_GetListenerPos("cam", asFUNCTION(GetListenerPos), "math::Vec3 GetListenerPos()");
static as::RegisterGlobalFunction s_UseAnim("cam", asFUNCTION(UseAnim), "void UseAnim(bool use)");
static as::RegisterGlobalFunction s_SetAnim("cam", asFUNCTION(SetAnim), "void SetAnim(chr::Handle asChrHandle, int animIdx=0, ::string sceneAnimCameraName=\"\")");
static as::RegisterGlobalFunction s_GetViewEye("cam", asFUNCTION(GetViewEye), "math::Vec3 GetViewEye()");
static as::RegisterGlobalFunction s_GetViewAt("cam", asFUNCTION(GetViewAt), "math::Vec3 GetViewAt()");
static as::RegisterGlobalFunction s_GetViewUp("cam", asFUNCTION(GetViewUp), "math::Vec3 GetViewUp()");
static as::RegisterGlobalFunction s_GetViewTwistDeg("cam", asFUNCTION(GetViewTwistDeg), "as_f32 GetViewTwistDeg()");
static as::RegisterGlobalFunction s_GetViewTwistRad("cam", asFUNCTION(GetViewTwistRad), "as_f32 GetViewTwistRad()");
static as::RegisterGlobalFunction s_GetRotDeg("cam", asFUNCTION(GetRotDeg), "math::Vec3 GetRotDeg()");
static as::RegisterGlobalFunction s_GetRotRad("cam", asFUNCTION(GetRotRad), "math::Vec3 GetRotRad()");
static as::RegisterGlobalFunction s_GetViewTargetRotDeg("cam", asFUNCTION(GetViewTargetRotDeg), "math::Vec3 GetViewTargetRotDeg()");
static as::RegisterGlobalFunction s_GetViewTargetRotRad("cam", asFUNCTION(GetViewTargetRotRad), "math::Vec3 GetViewTargetRotRad()");
static as::RegisterGlobalFunction s_GetViewTargetDistance("cam", asFUNCTION(GetViewTargetDistance), "as_f32 GetViewTargetDistance()");
static as::RegisterGlobalFunction s_GetViewExtPosOffset("cam", asFUNCTION(GetViewExtPosOffset), "math::Vec3 GetViewExtPosOffset()");
static as::RegisterGlobalFunction s_GetViewExtTargetDistanceScale("cam", asFUNCTION(GetViewExtTargetDistanceScale), "as_f32 GetViewExtTargetDistanceScale()");
static as::RegisterGlobalFunction s_GetViewExtTargetRotDegOffset("cam", asFUNCTION(GetViewExtTargetRotDegOffset), "math::Vec3 GetViewExtTargetRotDegOffset(void)");
static as::RegisterGlobalFunction s_SetViewLookAt("cam", asFUNCTION(SetViewLookAt), "void SetViewLookAt( const math::Vec3 eye, const math::Vec3 up, const math::Vec3 at )");
static as::RegisterGlobalFunction s_SetViewAimDeg("cam", asFUNCTION(SetViewAimDeg), "void SetViewAimDeg( const math::Vec3 eye, const math::Vec3 at, as_f32 twistDeg )");
static as::RegisterGlobalFunction s_SetViewAimRad("cam", asFUNCTION(SetViewAimRad), "void SetViewAimRad( const math::Vec3 eye, const math::Vec3 at, as_f32 twistRad )");
static as::RegisterGlobalFunction s_SetViewRotCamDeg("cam", asFUNCTION(SetViewRotCamDeg), "void SetViewRotCamDeg( const math::Vec3 eye, const math::Vec3 rotDeg )");
static as::RegisterGlobalFunction s_SetViewRotCamRad("cam", asFUNCTION(SetViewRotCamRad), "void SetViewRotCamRad( const math::Vec3 eye, const math::Vec3 rotRad )");
static as::RegisterGlobalFunction s_SetViewTargetDeg("cam", asFUNCTION(SetViewTargetDeg), "void SetViewTargetDeg( const math::Vec3 at, const math::Vec3 targetRotDeg, as_f32 targetDistance )");
static as::RegisterGlobalFunction s_SetViewTargetRad("cam", asFUNCTION(SetViewTargetRad), "void SetViewTargetRad( const math::Vec3 at, const math::Vec3 targetRotRad, as_f32 targetDistance )");
static as::RegisterGlobalFunction s_SetViewEye("cam", asFUNCTION(SetViewEye), "void SetViewEye(math::Vec3 eye)");
static as::RegisterGlobalFunction s_SetViewAt("cam", asFUNCTION(SetViewAt), "void SetViewAt(math::Vec3 at)");
static as::RegisterGlobalFunction s_SetViewUp("cam", asFUNCTION(SetViewUp), "void SetViewUp(math::Vec3 up)");
static as::RegisterGlobalFunction s_SetViewTwistDeg("cam", asFUNCTION(SetViewTwistDeg), "void SetViewTwistDeg(as_f32 deg)");
static as::RegisterGlobalFunction s_SetViewTwistRad("cam", asFUNCTION(SetViewTwistRad), "void SetViewTwistRad(as_f32 rad)");
static as::RegisterGlobalFunction s_SetViewRotDeg("cam", asFUNCTION(SetViewRotDeg), "void SetViewRotDeg(math::Vec3 deg)");
static as::RegisterGlobalFunction s_SetViewRotRad("cam", asFUNCTION(SetViewRotRad), "void SetViewRotRad(math::Vec3 rad)");
static as::RegisterGlobalFunction s_SetViewTargetRotDeg("cam", asFUNCTION(SetViewTargetRotDeg), "void SetViewTargetRotDeg(math::Vec3 deg)");
static as::RegisterGlobalFunction s_SetViewTargetRotRad("cam", asFUNCTION(SetViewTargetRotRad), "void SetViewTargetRotRad(math::Vec3 rad)");
static as::RegisterGlobalFunction s_SetViewTargetDistance("cam", asFUNCTION(SetViewTargetDistance), "void SetViewTargetDistance(as_f32 distance)");
static as::RegisterGlobalFunction s_SetViewExtPosOffset("cam", asFUNCTION(SetViewExtPosOffset), "void SetViewExtPosOffset(math::Vec3 offset)");
static as::RegisterGlobalFunction s_SetViewExtTargetDistanceScale("cam", asFUNCTION(SetViewExtTargetDistanceScale), "void SetViewExtTargetDistanceScale(as_f32 scale)");
static as::RegisterGlobalFunction s_SetViewExtTargetRotDegOffset("cam", asFUNCTION(SetViewExtTargetRotDegOffset), "void SetViewExtTargetRotDegOffset(math::Vec3 offsetDeg)");
static as::RegisterGlobalFunction s_CalcViewLookAt("cam", asFUNCTION(CalcViewLookAt), "void CalcViewLookAt()");
static as::RegisterGlobalFunction s_CalcViewAimDeg("cam", asFUNCTION(CalcViewAimDeg), "void CalcViewAimDeg()");
static as::RegisterGlobalFunction s_CalcViewAimRad("cam", asFUNCTION(CalcViewAimRad), "void CalcViewAimRad()");
static as::RegisterGlobalFunction s_CalcViewRotCamDeg("cam", asFUNCTION(CalcViewRotCamDeg), "void CalcViewRotCamDeg()");
static as::RegisterGlobalFunction s_CalcViewRotCamRad("cam", asFUNCTION(CalcViewRotCamRad), "void CalcViewRotCamRad()");
static as::RegisterGlobalFunction s_CalcViewTargetDeg("cam", asFUNCTION(CalcViewTargetDeg), "void CalcViewTargetDeg()");
static as::RegisterGlobalFunction s_CalcViewTargetRad("cam", asFUNCTION(CalcViewTargetRad), "void CalcViewTargetRad()");
static as::RegisterGlobalFunction s_GetProjectionFovyDeg("cam", asFUNCTION(GetProjectionFovyDeg), "as_f32 GetProjectionFovyDeg()");
static as::RegisterGlobalFunction s_GetProjectionFovyRad("cam", asFUNCTION(GetProjectionFovyRad), "as_f32 GetProjectionFovyRad()");
static as::RegisterGlobalFunction s_GetProjectionNear("cam", asFUNCTION(GetProjectionNear), "as_f32 GetProjectionNear()");
static as::RegisterGlobalFunction s_GetProjectionFar("cam", asFUNCTION(GetProjectionFar), "as_f32 GetProjectionFar()");
static as::RegisterGlobalFunction s_GetProjectionZoomCenterX("cam", asFUNCTION(GetProjectionZoomCenterX), "as_f32 GetProjectionZoomCenterX( void )");
static as::RegisterGlobalFunction s_GetProjectionZoomCenterY("cam", asFUNCTION(GetProjectionZoomCenterY), "as_f32 GetProjectionZoomCenterY( void )");
static as::RegisterGlobalFunction s_GetProjectionZoomScale("cam", asFUNCTION(GetProjectionZoomScale), "as_f32 GetProjectionZoomScale( void )");
static as::RegisterGlobalFunction s_GetProjectionZoomAlpha("cam", asFUNCTION(GetProjectionZoomAlpha), "as_f32 GetProjectionZoomAlpha( void )");
static as::RegisterGlobalFunction s_SetProjectionFovyDeg("cam", asFUNCTION(SetProjectionFovyDeg), "void SetProjectionFovyDeg(as_f32 deg)");
static as::RegisterGlobalFunction s_SetProjectionFovyRad("cam", asFUNCTION(SetProjectionFovyRad), "void SetProjectionFovyRad(as_f32 rad)");
static as::RegisterGlobalFunction s_SetProjectionNear("cam", asFUNCTION(SetProjectionNear), "void SetProjectionNear(as_f32 v)");
static as::RegisterGlobalFunction s_SetProjectionFar("cam", asFUNCTION(SetProjectionFar), "void SetProjectionFar(as_f32 v)");
static as::RegisterGlobalFunction s_SetProjectionZoom("cam", asFUNCTION(SetProjectionZoom), "void SetProjectionZoom(as_f32 centerX, as_f32 centerY, as_f32 scale, as_f32 alpha, bool clipping )");
static as::RegisterGlobalFunction s_ClearProjectionZoom("cam", asFUNCTION(ClearProjectionZoom), "void ClearProjectionZoom( void )");
static as::RegisterGlobalFunction s_SetProjectionTypeToOrtho("cam", asFUNCTION(SetProjectionTypeToOrtho), "void SetProjectionTypeToOrtho()");
static as::RegisterGlobalFunction s_SetProjectionOrthoParamByHeight("cam", asFUNCTION(SetProjectionOrthoParamByHeight), "void SetProjectionOrthoParamByHeight(as_f32 h)");
static as::RegisterGlobalFunction s_SetProjectionTypeToPersepective("cam", asFUNCTION(SetProjectionTypeToPersepective), "void SetProjectionTypeToPersepective()");
static as::RegisterGlobalFunction s_PushState_Msec("cam", asFUNCTIONPR(PushState_Msec, (f32, u32, f32), void), "void PushState_Msec(as_f32 changeMsec=0.0f, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PushState_Msec2("cam", asFUNCTIONPR(PushState_Msec, (f32, u32, u32, f32), void), "void PushState_Msec(as_f32 changeMsec, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PushState_Msec3("cam", asFUNCTIONPR(PushState_Msec, (f32, math::RoundedNonuniformSpline&), void), "void PushState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PushState_Msec4("cam", asFUNCTIONPR(PushState_Msec, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PushState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PushState_Msec5("cam", asFUNCTIONPR(PushState_Msec, (f32, CScriptArray&), void), "void PushState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PushState_Msec6("cam", asFUNCTIONPR(PushState_Msec, (f32, CScriptArray&, CScriptArray&), void), "void PushState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PushState_Msec7("cam", asFUNCTIONPR(PushState_Msec, (f32, math::bezier::EasingParam&), void), "void PushState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PushState_Msec8("cam", asFUNCTIONPR(PushState_Msec, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PushState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_PushState_Step("cam", asFUNCTIONPR(PushState_Step, (f32, u32, f32), void), "void PushState_Step(as_f32 changeStep=0.0f, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PushState_Step2("cam", asFUNCTIONPR(PushState_Step, (f32, u32, u32, f32), void), "void PushState_Step(as_f32 changeStep, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PushState_Step3("cam", asFUNCTIONPR(PushState_Step, (f32, math::RoundedNonuniformSpline&), void), "void PushState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PushState_Step4("cam", asFUNCTIONPR(PushState_Step, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PushState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PushState_Step5("cam", asFUNCTIONPR(PushState_Step, (f32, CScriptArray&), void), "void PushState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PushState_Step6("cam", asFUNCTIONPR(PushState_Step, (f32, CScriptArray&, CScriptArray&), void), "void PushState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PushState_Step7("cam", asFUNCTIONPR(PushState_Step, (f32, math::bezier::EasingParam&), void), "void PushState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PushState_Step8("cam", asFUNCTIONPR(PushState_Step, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PushState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_PopState_Msec("cam", asFUNCTIONPR(PopState_Msec, (f32, u32, f32), void), "void PopState_Msec(as_f32 changeMsec, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PopState_Msec2("cam", asFUNCTIONPR(PopState_Msec, (f32, u32, u32, f32), void), "void PopState_Msec(as_f32 changeMsec, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PopState_Msec3("cam", asFUNCTIONPR(PopState_Msec, (f32, math::RoundedNonuniformSpline&), void), "void PopState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PopState_Msec4("cam", asFUNCTIONPR(PopState_Msec, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PopState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PopState_Msec5("cam", asFUNCTIONPR(PopState_Msec, (f32, CScriptArray&), void), "void PopState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PopState_Msec6("cam", asFUNCTIONPR(PopState_Msec, (f32, CScriptArray&, CScriptArray&), void), "void PopState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PopState_Msec7("cam", asFUNCTIONPR(PopState_Msec, (f32, math::bezier::EasingParam&), void), "void PopState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PopState_Msec8("cam", asFUNCTIONPR(PopState_Msec, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PopState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_PopState_Step("cam", asFUNCTIONPR(PopState_Step, (f32, u32, f32), void), "void PopState_Step(as_f32 changeStep, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PopState_Step2("cam", asFUNCTIONPR(PopState_Step, (f32, u32, u32, f32), void), "void PopState_Step(as_f32 changeStep, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PopState_Step3("cam", asFUNCTIONPR(PopState_Step, (f32, math::RoundedNonuniformSpline&), void), "void PopState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PopState_Step4("cam", asFUNCTIONPR(PopState_Step, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PopState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PopState_Step5("cam", asFUNCTIONPR(PopState_Step, (f32, CScriptArray&), void), "void PopState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PopState_Step6("cam", asFUNCTIONPR(PopState_Step, (f32, CScriptArray&, CScriptArray&), void), "void PopState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PopState_Step7("cam", asFUNCTIONPR(PopState_Step, (f32, math::bezier::EasingParam&), void), "void PopState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PopState_Step8("cam", asFUNCTIONPR(PopState_Step, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PopState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_RevertState_Msec("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, u32, f32), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Msec2("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, u32, u32, f32), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Msec3("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, math::RoundedNonuniformSpline&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_RevertState_Msec4("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_RevertState_Msec5("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, CScriptArray&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_RevertState_Msec6("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, CScriptArray&, CScriptArray&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_RevertState_Msec7("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, math::bezier::EasingParam&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_RevertState_Msec8("cam", asFUNCTIONPR(RevertState_Msec, (s32, f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void RevertState_Msec(int stateLevel, as_f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_RevertState_Step("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, u32, f32), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, u32 moveType=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Step2("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, u32, u32, f32), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, u32 moveType, u32 moveTypeRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Step3("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, math::RoundedNonuniformSpline&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_RevertState_Step4("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_RevertState_Step5("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, CScriptArray&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_RevertState_Step6("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, CScriptArray&, CScriptArray&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_RevertState_Step7("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, math::bezier::EasingParam&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_RevertState_Step8("cam", asFUNCTIONPR(RevertState_Step, (s32, f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void RevertState_Step(int stateLevel, as_f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_RevertState_Msec9("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, u32, f32), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, u32 channel=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Msec10("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, u32, u32, f32), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, u32 channel, u32 channelRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Msec11("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, math::RoundedNonuniformSpline&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_RevertState_Msec12("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_RevertState_Msec13("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, CScriptArray&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_RevertState_Msec14("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, CScriptArray&, CScriptArray&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_RevertState_Msec15("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, math::bezier::EasingParam&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_RevertState_Msec16("cam", asFUNCTIONPR(RevertState_Msec, (as::string, f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void RevertState_Msec(::string stateName, as_f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_RevertState_Step9("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, u32, f32), void), "void RevertState_Step(::string stateName, as_f32 changeStep, u32 channel=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Step10("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, u32, u32, f32), void), "void RevertState_Step(::string stateName, as_f32 changeStep, u32 channel, u32 channelRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_RevertState_Step11("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, math::RoundedNonuniformSpline&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_RevertState_Step12("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_RevertState_Step13("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, CScriptArray&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_RevertState_Step14("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, CScriptArray&, CScriptArray&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_RevertState_Step15("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, math::bezier::EasingParam&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_RevertState_Step16("cam", asFUNCTIONPR(RevertState_Step, (as::string, f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void RevertState_Step(::string stateName, as_f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_PeriodState_Msec("cam", asFUNCTIONPR(PeriodState_Msec, (f32, u32, f32), void), "void PeriodState_Msec(as_f32 changeMsec, u32 channel=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PeriodState_Msec2("cam", asFUNCTIONPR(PeriodState_Msec, (f32, u32, u32, f32), void), "void PeriodState_Msec(as_f32 changeMsec, u32 channel, u32 channelRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PeriodState_Msec3("cam", asFUNCTIONPR(PeriodState_Msec, (f32, math::RoundedNonuniformSpline&), void), "void PeriodState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PeriodState_Msec4("cam", asFUNCTIONPR(PeriodState_Msec, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PeriodState_Msec(as_f32 changeMsec, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PeriodState_Msec5("cam", asFUNCTIONPR(PeriodState_Msec, (f32, CScriptArray&), void), "void PeriodState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PeriodState_Msec6("cam", asFUNCTIONPR(PeriodState_Msec, (f32, CScriptArray&, CScriptArray&), void), "void PeriodState_Msec(as_f32 changeMsec, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PeriodState_Msec7("cam", asFUNCTIONPR(PeriodState_Msec, (f32, math::bezier::EasingParam&), void), "void PeriodState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PeriodState_Msec8("cam", asFUNCTIONPR(PeriodState_Msec, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PeriodState_Msec(as_f32 changeMsec, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_PeriodState_Step("cam", asFUNCTIONPR(PeriodState_Step, (f32, u32, f32), void), "void PeriodState_Step(as_f32 changeStep, u32 channel=math::MOVE_TYPE_SIN, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PeriodState_Step2("cam", asFUNCTIONPR(PeriodState_Step, (f32, u32, u32, f32), void), "void PeriodState_Step(as_f32 changeStep, u32 channel, u32 channelRot, as_f32 moveTypePow=1.0f)");
static as::RegisterGlobalFunction s_PeriodState_Step3("cam", asFUNCTIONPR(PeriodState_Step, (f32, math::RoundedNonuniformSpline&), void), "void PeriodState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_PeriodState_Step4("cam", asFUNCTIONPR(PeriodState_Step, (f32, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void PeriodState_Step(as_f32 changeStep, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot)");
static as::RegisterGlobalFunction s_PeriodState_Step5("cam", asFUNCTIONPR(PeriodState_Step, (f32, CScriptArray&), void), "void PeriodState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_PeriodState_Step6("cam", asFUNCTIONPR(PeriodState_Step, (f32, CScriptArray&, CScriptArray&), void), "void PeriodState_Step(as_f32 changeStep, array<math::bezier::EasingParam>& bezier_array, array<math::bezier::EasingParam>& bezier_arrayRot)");
static as::RegisterGlobalFunction s_PeriodState_Step7("cam", asFUNCTIONPR(PeriodState_Step, (f32, math::bezier::EasingParam&), void), "void PeriodState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_PeriodState_Step8("cam", asFUNCTIONPR(PeriodState_Step, (f32, math::bezier::EasingParam&, math::bezier::EasingParam&), void), "void PeriodState_Step(as_f32 changeStep, math::bezier::EasingParam& bezier, math::bezier::EasingParam& bezierRot)");
static as::RegisterGlobalFunction s_IsChangeState("cam", asFUNCTION(IsChangeState), "bool IsChangeState()");
static as::RegisterGlobalFunction s_WaitChangeState("cam", asFUNCTION(WaitChangeState), "void WaitChangeState()");
static as::RegisterGlobalFunction s_WaitChangeMove("cam", asFUNCTION(WaitChangeMove), "void WaitChangeMove()");
static as::RegisterGlobalFunction s_ForceUpdatePera("cam", asFUNCTION(ForceUpdatePera), "void ForceUpdatePera()");
static as::RegisterGlobalFunction s_GetResultDir("cam", asFUNCTION(GetResultDir), "as_f32 GetResultDir()");
static as::RegisterGlobalFunction s_GetResultDirRight("cam", asFUNCTION(GetResultDirRight), "math::Vec3 GetResultDirRight()");
static as::RegisterGlobalFunction s_GetResultDirFoward("cam", asFUNCTION(GetResultDirFoward), "math::Vec3 GetResultDirFoward()");
static as::RegisterGlobalFunction s_GetVectorLook("cam", asFUNCTION(GetVectorLook), "as_s32 GetVectorLook(as_f32 dir, math::Vec3 vec, as_f32 diagonal_dir = 45.0f, as_f32 scale_whidth = 1.0f, as_f32 scale_depth = 1.0f)");
static as::RegisterGlobalFunction s_GetResultRoll("cam", asFUNCTION(GetResultRoll), "as_f32 GetResultRoll()");
static as::RegisterGlobalFunction s_GetResultViewEye("cam", asFUNCTION(GetResultViewEye), "math::Vec3 GetResultViewEye()");
static as::RegisterGlobalFunction s_GetResultViewAt("cam", asFUNCTION(GetResultViewAt), "math::Vec3 GetResultViewAt()");
static as::RegisterGlobalFunction s_GetResultViewUp("cam", asFUNCTION(GetResultViewUp), "math::Vec3 GetResultViewUp()");
static as::RegisterGlobalFunction s_GetResultViewTwistDeg("cam", asFUNCTION(GetResultViewTwistDeg), "as_f32 GetResultViewTwistDeg()");
static as::RegisterGlobalFunction s_GetResultViewTwistRad("cam", asFUNCTION(GetResultViewTwistRad), "as_f32 GetResultViewTwistRad()");
static as::RegisterGlobalFunction s_GetResultViewRotDeg("cam", asFUNCTION(GetResultViewRotDeg), "math::Vec3 GetResultViewRotDeg()");
static as::RegisterGlobalFunction s_GetResultViewRotRad("cam", asFUNCTION(GetResultViewRotRad), "math::Vec3 GetResultViewRotRad()");
static as::RegisterGlobalFunction s_GetResultViewTargetRotDeg("cam", asFUNCTION(GetResultViewTargetRotDeg), "math::Vec3 GetResultViewTargetRotDeg()");
static as::RegisterGlobalFunction s_GetResultViewTargetRotRad("cam", asFUNCTION(GetResultViewTargetRotRad), "math::Vec3 GetResultViewTargetRotRad()");
static as::RegisterGlobalFunction s_GetResultViewTargetDistance("cam", asFUNCTION(GetResultViewTargetDistance), "as_f32 GetResultViewTargetDistance()");
static as::RegisterGlobalFunction s_GetResultViewExtPosOffset("cam", asFUNCTION(GetResultViewExtPosOffset), "math::Vec3 GetResultViewExtPosOffset(math::Vec3 offset)");
static as::RegisterGlobalFunction s_GetResultViewExtTargetDistanceScale("cam", asFUNCTION(GetResultViewExtTargetDistanceScale), "as_f32 GetResultViewExtTargetDistanceScale(as_f32 scale)");
static as::RegisterGlobalFunction s_GetResultViewExtTargetRotDegOffset("cam", asFUNCTION(GetResultViewExtTargetRotDegOffset), "math::Vec3 GetResultViewExtTargetRotDegOffset(void)");
static as::RegisterGlobalFunction s_GetResultProjectionFovyDeg("cam", asFUNCTION(GetResultProjectionFovyDeg), "as_f32 GetResultProjectionFovyDeg()");
static as::RegisterGlobalFunction s_GetResultProjectionFovyRad("cam", asFUNCTION(GetResultProjectionFovyRad), "as_f32 GetResultProjectionFovyRad()");
static as::RegisterGlobalFunction s_GetResultProjectionNear("cam", asFUNCTION(GetResultProjectionNear), "as_f32 GetResultProjectionNear()");
static as::RegisterGlobalFunction s_GetResultProjectionFar("cam", asFUNCTION(GetResultProjectionFar), "as_f32 GetResultProjectionFar()");
static as::RegisterGlobalFunction s_GetScreenPos("cam", asFUNCTIONPR(GetScreenPos, (const math::Vec3&, bool*), math::Vec3), "math::Vec3 GetScreenPos(const math::Vec3& world, bool& result)");
static as::RegisterGlobalFunction s_GetScreenPos2("cam", asFUNCTIONPR(GetScreenPos, (const math::Vec3&), math::Vec3), "math::Vec3 GetScreenPos(const math::Vec3& world)");
static as::RegisterGlobalFunction s_GetScreenPosNoEft("cam", asFUNCTIONPR(GetScreenPosNoEft, (const math::Vec3&, bool*), math::Vec3), "math::Vec3 GetScreenPosNoEft(const math::Vec3& world, bool& result)");
static as::RegisterGlobalFunction s_GetScreenPosNoEft2("cam", asFUNCTIONPR(GetScreenPosNoEft, (const math::Vec3&), math::Vec3), "math::Vec3 GetScreenPosNoEft(const math::Vec3& world)");
static as::RegisterGlobalFunction s_IsScreenPos("cam", asFUNCTION(IsScreenPos), "bool IsScreenPos(const math::Vec3& world)");
static as::RegisterGlobalFunction s_IsScreenPosNoEft("cam", asFUNCTION(IsScreenPosNoEft), "bool IsScreenPosNoEft(const math::Vec3& world)");
static as::RegisterGlobalFunction s_GetScreenToWorldPos("cam", asFUNCTION(GetScreenToWorldPos), "math::Vec3 GetScreenToWorldPos(const math::Vec3& screen, chr::Handle handle, const math::Vec3& offset, as_f32 scale )");
static as::RegisterGlobalFunction s_MainProcess("cam", asFUNCTION(MainProcess), "void MainProcess()");
static as::RegisterGlobalFunction s_PausePartyShift("cam", asFUNCTION(PausePartyShift), "void PausePartyShift()");
static as::RegisterGlobalFunction s_ResumePartyShift("cam", asFUNCTION(ResumePartyShift), "void ResumePartyShift()");
static as::RegisterGlobalProperty s_M_FULL_RENDER_WIDTH("cam", "int M_FULL_RENDER_WIDTH", &M_FULL_RENDER_WIDTH);
static as::RegisterGlobalProperty s_M_FULL_RENDER_HEIGHT("cam", "int M_FULL_RENDER_HEIGHT", &M_FULL_RENDER_HEIGHT);
static as::RegisterGlobalProperty s_M_UI_RENDER_WIDTH("cam", "int M_UI_RENDER_WIDTH", &M_UI_RENDER_WIDTH);
static as::RegisterGlobalProperty s_M_UI_RENDER_HEIGHT("cam", "int M_UI_RENDER_HEIGHT", &M_UI_RENDER_HEIGHT);

// FAKE: the cases natives (src/script/cases.cpp) reach the vtable of their trigger parameters
// through the GOT, as from a vtable another unit also emits; this use stands in for that other unit.
#include "script/game.h"
__attribute__((used)) static void UseHitObjTriggerParam(wld::fld::cases::any_unique& any) {
    any.m_Ptr = new wld::fld::cases::any_unique::any_ptr<wld::fld::cases::Check_HitObjTrigger::Param>(nullptr);
}
