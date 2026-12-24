// wld::cam::MainCamera, a state of the field camera, with its fixed target and its sound listener.

#include "wld/cam/manager.h"

#include <string.h>

#include "gfx/anim/anim_set.h"
#include "gfx/cam/viewproj.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_MathEst.h"
#include "as/context.h"
#include "math/angle.h"
#include "math/math.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace cam {

// The defaults of a new state's shifts.
extern bool g_DefaultDisableShiftX;
extern f32 g_DefaultShiftXRate;
extern f32 g_DefaultShiftXViewRate;
extern f32 g_DefaultShiftReserveCount;
extern f32 g_DefaultShiftMaxSpeed;
extern f32 g_DefaultShiftMaxAccel;
extern bool g_DefaultDisableShiftY;
extern f32 g_DefaultShiftYRate;
extern f32 g_DefaultShiftYViewRate;
// Set, the X and Y shifts do not move the view in a room without a road.
extern bool g_NoRoadShiftXOff;
extern bool g_NoRoadShiftYOff;

namespace {

/** Sets the speed limits of `shift` and starts it over, as MainCamera::reset does. */
inline void ResetShift(Shift& shift, f32 reserveCount, f32 maxSpeed, f32 maxAccel) {
    shift.Shift::reset();
    shift.m_ReserveCount = reserveCount;
    shift.m_Max = maxSpeed;
    shift.m_Accel = maxAccel;
}

/** Where a camera animation of a model puts the camera at its current frame (nn::g3d::CameraAnimResult). */
struct CameraAnimResult {
    f32 m_Near;
    f32 m_Far;
    f32 m_Aspect;
    f32 m_FovyRad;
    f32 m_Pos[3];
    /** An aim camera's look-at, or a rotate camera's rotation (radians). */
    f32 m_AimOrRotate[3];
    f32 m_TwistRad;
};

/** A user data entry of an animation resource. */
struct AnimUserData {
    const char* m_Name;    // 0x00
    const s32* m_Values;   // 0x08
    s32 m_Count;           // 0x10
    u8 m_Type;             // 0x14: 0 for integers
    u8 pad_15[0x40 - 0x15];
};

/** The file data of a camera animation. */
struct CameraAnimRes {
    u8 pad_0[4];
    u16 m_Flags;  // 0x04
    u8 pad_6[0x20 - 0x6];
    const AnimUserData* m_UserData;     // 0x20
    const nn::g3d::ResDic* m_UserDataDic;  // 0x28
};

/** A camera animation being played. */
struct CameraAnimObj {
    u8 pad_0[0x48];
    const CameraAnimResult* m_Result;  // 0x48
    u8 pad_50[0x60 - 0x50];
    const CameraAnimRes* m_Res;  // 0x60
};

/** The file data of a scene animation: here only the names of its camera animations. */
struct SceneAnimRes {
    u8 pad_0[0x20];
    const nn::g3d::ResDic* m_CameraAnimDic;  // 0x20
};

/** An animation channel of a model (gfx::ModelAnim), seen as the owner of camera animations. */
struct AnimSlotCameras {
    u8 pad_0[0x2c0];
    CameraAnimObj* m_CameraAnims;  // 0x2c0
    u8 pad_2c8[0x2d8 - 0x2c8];
    const SceneAnimRes* m_SceneAnim;  // 0x2d8
    s32 m_CameraAnimCount;  // 0x2e0
};

// Bit of CameraAnimRes::m_Flags: the animation gives the camera's rotation, not a point to look at.
const u16 CAMERA_ANIM_ROTATE = 1 << 8;

}  // namespace

nn::util::Vector3f StaticTarget::getPos() {
    return m_Pos;
}

nn::util::Vector3f StaticTarget::getRaisedPos() {
    nn::util::Vector3f pos;
    pos._v = nn::util::neon::VectorSet(m_Pos._v[0], m_Pos._v[1] + 0.1f, m_Pos._v[2]);
    return pos;
}

f32 StaticTarget::getOffsetY() {
    return 0.0f;
}

f32 StaticTarget::getOffsetZ() {
    return 0.0f;
}

chr::Chr* StaticTarget::getChr() {
    return nullptr;
}

TargetHandle::~TargetHandle() {}

void Listener::update(const gfx::cam::View* view) {
    if (m_Disable) {
        return;
    }
    // The new position of the modes that share the final store.
    float32x4_t newPos;
    switch (m_Mode) {
    case LISTENER_MODE_DEFAULT: {
        const nn::util::Vector3f& at = view->m_At;
        // The newest point the view looked at replaces the oldest; the view has settled when
        // they are all the same.
        m_History.pop_front();
        m_History.push_back(at);
        bool settled = true;
        for (const MainCameraHistoryEntry& old : m_History) {
            if (old.GetX() != at.GetX() || old.GetY() != at.GetY() ||
                old.GetZ() != at.GetZ()) {
                settled = false;
                break;
            }
        }
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr) {
            if (m_SmoothMove) {
                // A third of the way to the point looked at each frame.
                math::Vec3 to(at._v);
                math::Vec3 pos(m_Pos);
                pos += (to - pos) / 3.0f;
                m_Pos._v = pos._v;
            } else {
                m_Pos = at;
            }
            m_Settled = false;
            return;
        }
        math::Vec3 target;
        if (!m_AlwaysHomingPlayer) {
            // Over the point looked at: at Mario's height while he is not stopped by a script,
            // else at the view's while he is hidden or the view moves (unless a door is being
            // gone through).
            float32x4_t over = {at.GetX(), 0.0f, at.GetZ(), 0.0f};
            target._v = over;
            bool home = true;
            if (!mario->m_StopWait->isStop()) {
                target.set_y(mario->m_Position.get_y() + mario->m_HitHeight);
                m_Settled = settled;
            } else {
                target.set_y(at.GetY());
                if (!mario->isVisible() ||
                    ((!settled || !m_Settled) && !(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO))) {
                    m_Settled = false;
                    home = false;
                }
            }
            if (home) {
                // Moved towards the eye until it is as far from it as Mario is, at his height.
                math::Vec3 eye(view->m_Eye);
                math::Vec3 point(target);
                f32 far = (eye - point).Length();
                f32 near = (eye - mario->m_Position).Length();
                if (far != far) {
                    far = 0.0f;
                }
                if (near != near) {
                    near = 0.0f;
                }
                f32 dir = math::AngleABf(point, eye);
                math::MoveDir(point, far - near, dir);
                float32x4_t moved = {point.get_x(), mario->m_Position.get_y() + mario->m_HitHeight, point.get_z(),
                                     0.0f};
                target._v = moved;
            }
        } else {
            // On Mario, at his height unless his fall script is running.
            float32x4_t on = {mario->m_Position.get_x(), 0.0f, mario->m_Position.get_z(), 0.0f};
            target._v = on;
            as::Context* event = mario->m_SystemCtrlEvent.get();
            if (event == nullptr || event->m_State != as::Context::STATE_RUNNING) {
                target.set_y(mario->m_Position.get_y() + mario->m_HitHeight);
            }
        }
        if (!m_SmoothMove) {
            m_Pos = target;
            return;
        }
        math::Vec3 cur(m_Pos);
        cur += (target - cur) / 3.0f;
        newPos = cur._v;
        break;
    }
    case LISTENER_MODE_SCALE: {
        // Between the eye and the point looked at, by m_Param[0].
        math::Vec3 diff(vsubq_f32(view->m_At._v, view->m_Eye._v));
        f32 rate = m_Param[0];
        m_Pos._v = vsetq_lane_f32(view->m_Eye.GetX() + rate * diff.get_x(), m_Pos._v, 0);
        m_Pos._v = vsetq_lane_f32(view->m_Eye.GetY() + rate * diff.get_y(), m_Pos._v, 1);
        m_Pos._v = vsetq_lane_f32(view->m_Eye.GetZ() + rate * diff.get_z(), m_Pos._v, 2);
        m_Pos._v = vsetq_lane_f32(0.0f, m_Pos._v, 3);
        return;
    }
    case LISTENER_MODE_NEAR_XZ: {
        // The point of the line of sight nearest to (m_Param[0], m_Param[1]) on the XZ plane,
        // at the height of the point looked at.
        math::Vec3 param(m_Param[0], view->m_At.GetY(), m_Param[1]);
        math::Vec3 eye(view->m_Eye);
        math::Vec3 dir(vsubq_f32(view->m_At._v, view->m_Eye._v));
        math::Vec3 toParam = param - eye;
        dir.Normalize();
        newPos = (eye + dir * toParam.Dot(dir))._v;
        break;
    }
    case LISTENER_MODE_FIX_XYZ: {
        float32x4_t param = {m_Param[0], m_Param[1], m_Param[2], 0.0f};
        newPos = param;
        break;
    }
    case LISTENER_MODE_HOMING_Y: {
        // Under the point looked at, at Mario's height.
        const nn::util::Vector3f& at = view->m_At;
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr) {
            m_Pos = at;
        } else {
            m_Pos._v = vsetq_lane_f32(mario->m_Position.get_y() + mario->m_HitHeight, m_Pos._v, 1);
            m_Pos._v = vsetq_lane_f32(at.GetX(), m_Pos._v, 0);
            m_Pos._v = vsetq_lane_f32(at.GetZ(), m_Pos._v, 2);
            m_Pos._v = vsetq_lane_f32(0.0f, m_Pos._v, 3);
        }
        return;
    }
    default:
        return;
    }
    m_Pos._v = newPos;
}

MainCamera::MainCamera(gfx::CameraController* controller)
    : m_Name(),
      m_UseRoad(true),
      m_UseAnim(false),
      m_ViewAngleY(0.0f),
      m_DisableShiftX(g_DefaultDisableShiftX),
      m_ShiftXRate(g_DefaultShiftXRate),
      m_ShiftXRateZScale(1.0f),
      m_ShiftXViewRate(g_DefaultShiftXViewRate),
      m_ShiftXReserveCount(g_DefaultShiftReserveCount),
      m_ShiftXMaxSpeed(g_DefaultShiftMaxSpeed),
      m_ShiftXMaxAccel(g_DefaultShiftMaxAccel),
      m_DisableShiftY(g_DefaultDisableShiftY),
      m_ShiftYRate(g_DefaultShiftYRate),
      m_ShiftYRateZScale(1.0f),
      m_ShiftYViewRate(g_DefaultShiftYViewRate),
      m_ShiftYReserveCount(g_DefaultShiftReserveCount),
      m_ShiftYMaxSpeed(g_DefaultShiftMaxSpeed),
      m_ShiftYMaxAccel(g_DefaultShiftMaxAccel),
      m_ShiftTranslateX(false, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel),
      m_ShiftTranslateY(true, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel),
      m_ShiftX(false, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel),
      m_ShiftY(true, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel),
      m_PartyShift(m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel),
      m_AnimOffset(),
      m_AnimRotateY(0.0f),
      m_AnimFrame(0),
      m_ResetRoad(false),
      m_RoadProjectionNear(1.0f),
      m_Road(nullptr),
      m_Active(true),
      m_AnimTarget(),
      m_Controller(controller) {
    m_Name[0] = '\0';
    m_Road = new RoadCamera();
    m_AnimName[0] = '\0';
}

MainCamera::~MainCamera() {
    delete m_Road;
}

void MainCamera::reset(s32 option) {
    if ((option >> 1) & 1) {
        m_ShiftTranslateX.Shift::reset();
        m_ShiftX.Shift::reset();
        m_PartyShift.reset();
        m_ShiftTranslateX.m_ReserveCount = m_ShiftXReserveCount;
        m_ShiftTranslateX.m_Max = m_ShiftXMaxSpeed;
        m_ShiftTranslateX.m_Accel = m_ShiftXMaxAccel;
        m_ShiftX.m_ReserveCount = m_ShiftXReserveCount;
        m_ShiftX.m_Max = m_ShiftXMaxSpeed;
        m_ShiftX.m_Accel = m_ShiftXMaxAccel;
        m_PartyShift.m_ReserveCount = m_ShiftXReserveCount;
        m_PartyShift.m_Max = m_ShiftXMaxSpeed;
        m_PartyShift.m_Accel = m_ShiftXMaxAccel;
    }
    if ((option >> 2) & 1) {
        m_ShiftTranslateY.Shift::reset();
        m_ShiftY.Shift::reset();
        m_ShiftTranslateY.m_ReserveCount = m_ShiftYReserveCount;
        m_ShiftTranslateY.m_Max = m_ShiftYMaxSpeed;
        m_ShiftTranslateY.m_Accel = m_ShiftYMaxAccel;
        m_ShiftY.m_ReserveCount = m_ShiftYReserveCount;
        m_ShiftY.m_Max = m_ShiftYMaxSpeed;
        m_ShiftY.m_Accel = m_ShiftYMaxAccel;
    }
    if ((option >> 3) & 1) {
        m_ResetRoad = true;
    }
    m_Listener.m_Disable = false;
}

namespace {

/** The settings of a horizontal or vertical shift, which lie one after the other in a MainCamera. */
struct ShiftParam {
    bool disable;
    f32 rate;
    f32 rateZScale;
    f32 viewRate;
    f32 reserveCount;
    f32 maxSpeed;
    f32 maxAccel;
};

/** The members of a Listener before its history. */
struct ListenerPrefix {
    s32 mode;
    f32 param[3];
    nn::util::Vector3f pos;
    bool disable;
    bool settled;
    bool alwaysHomingPlayer;
    bool smoothMove;
};
}  // namespace

void MainCamera::copyState(const MainCamera& source) {
    // The view (eye, target, up, angles, offsets) and the projection.
    static_cast<nn::util::MatrixRowMajor4x3fType&>(m_ViewMtx) = source.m_ViewMtx;
    static_cast<nn::util::MatrixRowMajor4x3fType&>(m_InvViewMtx) = source.m_InvViewMtx;
    static_cast<nn::util::MatrixRowMajor4x4fType&>(m_ProjMtx) = source.m_ProjMtx;
    static_cast<nn::util::MatrixRowMajor4x4fType&>(m_ViewProjMtx) = source.m_ViewProjMtx;
    m_RenderView = source.m_RenderView;
    copyTo(const_cast<MainCamera*>(&source));
    m_Name[0] = '\0';
    m_UseRoad = source.m_UseRoad;
    m_UseAnim = source.m_UseAnim;
    m_StaticTarget.m_Pos = source.m_StaticTarget.m_Pos;
    memcpy(&m_DisableShiftX, &source.m_DisableShiftX, sizeof(ShiftParam));
    memcpy(&m_DisableShiftY, &source.m_DisableShiftY, sizeof(ShiftParam));
    memcpy(&m_ShiftTranslateX.m_Inverted, &source.m_ShiftTranslateX.m_Inverted, 0x49);
    memcpy(&m_ShiftTranslateY.m_Inverted, &source.m_ShiftTranslateY.m_Inverted, 0x49);
    memcpy(&m_ShiftX.m_Inverted, &source.m_ShiftX.m_Inverted, 0x49);
    // BUG: m_ShiftX again, where m_ShiftY must be meant.
    memcpy(&m_ShiftX.m_Inverted, &source.m_ShiftX.m_Inverted, 0x49);
    memcpy(&m_PartyShift.m_Inverted, &source.m_PartyShift.m_Inverted, 0x49);
    memcpy(&m_PartyShift.m_Damp, &source.m_PartyShift.m_Damp, 0x11);
    m_AnimOffset = source.m_AnimOffset;
    m_AnimRotateY = source.m_AnimRotateY;
    Target* target = const_cast<Target*>(source.m_Target.get());
    m_Target.reset();
    if (target != nullptr) {
        m_Target.set(target);
    }
    m_ResetRoad = source.m_ResetRoad;
    strcpy(m_AnimName, source.m_AnimName);
    m_AnimTarget = source.m_AnimTarget;
    m_AnimFrame = source.m_AnimFrame;
    m_Road->copyState(*source.m_Road);
    m_Active = true;
    *reinterpret_cast<ListenerPrefix*>(&m_Listener.m_Mode) =
        *reinterpret_cast<const ListenerPrefix*>(&source.m_Listener.m_Mode);
    if (this != &source) {
        m_Listener.m_History = source.m_Listener.m_History;
    }
    m_ViewAngleY = source.m_ViewAngleY;
}

/** The index of the camera animation called `name`, or a negative number. */
static s32 FindCameraAnimIndex(const nn::g3d::ResDic* dic, const char* name) {
    return dic->FindIndex(name);
}

/**
 * Places the view (and the projection) of `camera` from the sampled camera animation, in the
 * frame of the animated model turned by m_AnimRotateY and moved by m_AnimOffset.
 */
static void ApplyCameraAnim(MainCamera* camera, const CameraAnimResult* result, f32 px,
                            f32 py, f32 pz, u16 flags, bool keepNearFar) {
    gfx::models::DefaultObj* model = static_cast<gfx::models::DefaultObj*>(camera->m_AnimTarget.get());
    math::Vec3 facing;
    facing._v = model->m_Srt->m_WorldMatrix._m.val[2];
    facing._v = vsetq_lane_f32(0.0f, facing._v, 1);
    facing.Normalize();
    f32 facingX = facing.get_x();
    f32 facingZ = facing.get_z();
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(camera->m_AnimRotateY));
    const f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    const f32 radToDeg = nn::util::detail::FloatDegree180 / nn::util::detail::FloatPi;
    f32 turnS = facingX * c + facingZ * s;
    f32 turnC = facingZ * c - facingX * s;
    float32x4_t base = model->m_Translate->m_Vec;
    float32x4_t zero = vdupq_n_f32(0.0f);
    float32x4_t origin = vaddq_f32(vaddq_f32(base, zero), camera->m_AnimOffset._v);
    float32x4_t localEye = nn::util::neon::VectorSet(px * turnC + pz * turnS, py, pz * turnC - px * turnS);
    float32x4_t eyePos = vaddq_f32(origin, localEye);
    gfx::cam::View* view;
    f32 twistDeg;
    if ((flags & CAMERA_ANIM_ROTATE) == 0) {
        f32 ax = result->m_AimOrRotate[0] - px;
        f32 ay = result->m_AimOrRotate[1] - py;
        f32 az = result->m_AimOrRotate[2] - pz;
        f32 twistRad = result->m_TwistRad;
        view = camera->m_View;
        float32x4_t localAt = nn::util::neon::VectorSet(turnC * ax + turnS * az, ay, turnC * az - turnS * ax);
        view->m_Eye._v = eyePos;
        view->m_At._v = vaddq_f32(eyePos, localAt);
        twistDeg = radToDeg * twistRad;
        view->m_TwistDeg = twistDeg;
    } else {
        math::Vec3 eye(px, py, pz);
        math::Vec3 rotate(result->m_AimOrRotate[0], result->m_AimOrRotate[1], result->m_AimOrRotate[2]);
        view = camera->m_View;
        view->setRotCamRad(eye, rotate);
        view = camera->m_View;
        float32x4_t look = vsubq_f32(view->m_At._v, view->m_Eye._v);
        float32x4_t rotLook = nn::util::neon::VectorSet(
            turnC * look[0] + turnS * look[2], look[1], turnC * look[2] - turnS * look[0]);
        twistDeg = view->m_TwistDeg;
        view->m_Eye._v = eyePos;
        view->m_At._v = vaddq_f32(eyePos, rotLook);
    }
    view->m_TwistRad = degToRad * twistDeg;
    view->calcAim();

    gfx::cam::Projection* projection = camera->m_Projection;
    if (projection->m_IsPerspective) {
        const f32* farFrom = keepNearFar ? &projection->m_Far : &result->m_Far;
        const f32* nearFrom = keepNearFar ? &projection->m_Near : &result->m_Near;
        f32 far = *farFrom;
        f32 near = *nearFrom;
        f32 fovyRad = result->m_FovyRad;
        f32 aspect = result->m_Aspect;
        projection->m_FovyRad = fovyRad;
        projection->m_Aspect = aspect;
        projection->m_Near = near;
        projection->m_Far = far;
        projection->m_FovyDeg = radToDeg * fovyRad;
        projection->setTypeToPerspective(false);
        camera->m_View->calcTargetDeg(true);
        projection = camera->m_Projection;
        projection->m_FovyRad = degToRad * projection->m_FovyDeg;
        projection->setTypeToPerspective(false);
    }
}

/**
 * The first of the three ways a state runs: the view comes from a camera animation. The animation's user data
 * "NearFarOff" keeps the near and far planes the state has.
 */
void UpdateAnim(MainCamera* camera) {
    util::HandlePtr* handle = camera->m_AnimTarget.get();
    if (handle != nullptr && camera->m_AnimFrame <= 15) {
        gfx::models::DefaultObj* model = static_cast<gfx::models::DefaultObj*>(handle);
        const AnimSlotCameras* slot =
            reinterpret_cast<const AnimSlotCameras*>(model->m_AnimSet->m_Anims[camera->m_AnimFrame].get());
        if (slot != nullptr && slot->m_SceneAnim != nullptr) {
            s32 index = 0;
            bool ok = true;
            if (camera->m_AnimName[0] != '\0') {
                const nn::g3d::ResDic* dic = slot->m_SceneAnim->m_CameraAnimDic;
                if (dic == nullptr) {
                    ok = false;
                } else {
                    index = FindCameraAnimIndex(dic, camera->m_AnimName);
                    if (index < 0) {
                        ok = false;
                    }
                }
            }
            if (ok && index < slot->m_CameraAnimCount) {
                model->calcAnimOnce();
                const CameraAnimObj& anim = slot->m_CameraAnims[index];
                const CameraAnimResult* result = anim.m_Result;
                const CameraAnimRes* res = anim.m_Res;
                f32 px = result->m_Pos[0];
                f32 py = result->m_Pos[1];
                f32 pz = result->m_Pos[2];
                u16 flags = res->m_Flags;
                bool keepNearFar = false;
                if (res->m_UserDataDic != nullptr) {
                    std::string_view nearFarOff("NearFarOff", 10);
                    s32 data = res->m_UserDataDic->FindIndex(nearFarOff);
                    if (data != -1 && res->m_UserData != nullptr) {
                        const AnimUserData& entry = res->m_UserData[data];
                        if (entry.m_Type == 0 && entry.m_Count >= 1) {
                            keepNearFar = entry.m_Values[0] != 0;
                        }
                    }
                }
                ApplyCameraAnim(camera, result, px, py, pz, flags, keepNearFar);
            }
        }
    }
}

/** The view in a room with a road: the road camera follows `target`. */
void UpdateRoad(MainCamera* camera, Target* target, f32 step, f32 viewAngleY,
                gfx::Camera* cam) {
    // On a road: the X shift may move the view as far as the current curve allows.
    RoadPlay* play = camera->m_Road->m_Play;
    camera->m_ShiftTranslateX.update(play->m_Target.m_On ? play->m_Target.m_ShiftXRate : 0.0f, 1.0f,
                                     step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);
    camera->m_ShiftTranslateY.update(camera->m_ShiftYRate, 1.0f,
                                     step, target, camera->m_DisableShiftY, camera->m_View->m_ViewMtx);
    camera->m_ShiftX.update(camera->m_ShiftXViewRate, 1.0f,
                            step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);
    camera->m_ShiftY.update(camera->m_ShiftYViewRate, 1.0f,
                            step, target, camera->m_DisableShiftY, camera->m_View->m_ViewMtx);
    camera->m_PartyShift.update(camera->m_Road->m_Play->m_Target.m_On ? camera->m_Road->m_Play->m_Target.m_ShiftXRate : 0.0f, 1.0f,
                                step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);

    // The road camera from the target's position, its floor probe a little above it.
    RoadCamera* road = camera->m_Road;
    RoadView view;
    math::Vec3 pos = target->getPos();
    math::Vec3 probe = target->getRaisedPos();
    road->calc(&pos, &probe, camera->m_Projection->m_Aspect, camera->m_RoadProjectionNear,
               camera->m_ShiftTranslateX.m_Value - camera->m_PartyShift.m_Value, step, &view, true);
    camera->m_Projection->m_FovyDeg = view.m_FovY;
    camera->m_Projection->m_Near = view.m_Near;
    camera->m_Projection->m_Far = view.m_Far;
    gfx::cam::Projection* projection = camera->m_Projection;
    if (!projection->m_IsPerspective) {
        projection->setTypeToOrtho(false);
    } else {
        projection->m_FovyRad =
            projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        projection->setTypeToPerspective(false);
    }
    f32 atX = view.m_At[0];
    f32 atY = view.m_At[1];
    f32 atZ = view.m_At[2];
    f32 eyeX = view.m_Eye[0];
    f32 eyeY = view.m_Eye[1];
    f32 eyeZ = view.m_Eye[2];
    float32x4_t at = nn::util::neon::VectorSet(atX, atY, atZ);
    float32x4_t eye = nn::util::neon::VectorSet(eyeX, eyeY, eyeZ);
    if (!camera->m_DisableShiftY) {
        // The Y shift, as a share of how far the view reaches.
        f32 ratio = camera->m_ShiftTranslateY.m_Value / camera->m_ShiftYRate;
        f32 shift = camera->m_ShiftTranslateY.m_Value;
        f32 fovy = camera->m_Projection->m_FovyDeg;
        f32 aspect = camera->m_Projection->m_Aspect;
        f32 distance = cam->m_View->m_TargetDistance;
        f32 fov = nn::util::DegreeToRadian(fovy);
        f32 lift = shift * (aspect * (distance * nn::util::SinEst(fov) / nn::util::CosEst(fov)));
        if (ratio > 0.0f) {
            // Up: only the look-at moves, along the view's Y angle (depth scaled by
            // m_ShiftYRateZScale).
            f32 x = lift * nn::util::SinEst(nn::util::DegreeToRadian(viewAngleY));
            f32 z = -lift * nn::util::CosEst(nn::util::DegreeToRadian(viewAngleY)) * camera->m_ShiftYRateZScale;
            at = vsetq_lane_f32(atX + x, at, 0);
            at = vsetq_lane_f32(atZ + z, at, 2);
            at = vsetq_lane_f32(0.0f, at, 3);
        } else {
            // Down (or none): the eye and the look-at move together along the tangent from
            // the eye to a circle of radius 1000 under the target (in the view's height and
            // depth), by 1.5 times the share, turned to the view's Y angle; the eye stays at
            // most 47 behind the lift in depth.
            f32 centerY = target->getPos()._v[1] - 1000.0f;
            f32 targetZ = target->getPos()._v[2];
            f32 ez = eyeZ - targetZ;
            f32 ey = eyeY - centerY;
            // The tangent point (ty, tz) is on the eye's polar line ty * ey + tz * ez = 1000^2.
            f32 qa = (ez * ez) / (ey * ey) + 1.0f;
            f32 qb = (ez * -2e6f) / (ey * ey);
            f32 qc = 1e12f / (ey * ey) + -1e6f;
            f32 disc = qb * qb + qc * (qa * -4.0f);
            f32 tz = (sqrtf(disc) - qb) / (qa + qa);
            if (tz > ez) {
                tz = (-qb - sqrtf(disc)) / (qa + qa);
            }
            f32 ty = (1e6f - ez * tz) / ey;
            f32 viewZ = atZ - targetZ;
            f32 viewY = atY - centerY;
            viewZ -= ez;
            viewY -= ey;
            f32 viewLength = sqrtf(viewZ * viewZ + viewY * viewY);
            f32 tangentZ = tz - ez;
            f32 tangentY = ty - ey;
            f32 tangentLength = sqrtf(tangentZ * tangentZ + tangentY * tangentY);
            // The angle between the view and the tangent (worked out; nothing reads it).
            f32 cosTurn = (viewZ * tangentZ + viewY * tangentY) / (viewLength * tangentLength);
            f32 sinTurn = sqrtf(1.0f - cosTurn * cosTurn);
            (void)sinTurn;
            f32 ny = tangentY / tangentLength;
            f32 nx = -tangentZ / tangentLength;
            f32 moveX = lift * nx * nn::util::SinEst(nn::util::DegreeToRadian(viewAngleY));
            f32 moveY = lift * ny;
            f32 moveZ = -lift * nx * nn::util::CosEst(nn::util::DegreeToRadian(viewAngleY));
            eyeX += moveX * 1.5f;
            eyeY += moveY * 1.5f;
            eyeZ += moveZ * 1.5f;
            atX += moveX * 1.5f;
            atY += moveY * 1.5f;
            atZ += moveZ * 1.5f;
            f32 dy = moveY * 1.5f;
            eye = float32x4_t{eyeX, eyeY, eyeZ, 0.0f};
            at = float32x4_t{atX, atY, atZ, 0.0f};
            f32 over = (dy + 47.0f) - eyeZ;
            if (over < 0.0f) {
                eyeZ += over;
                atZ += over;
                eye = vsetq_lane_f32(eyeZ, eye, 2);
                at = vsetq_lane_f32(atZ, at, 2);
                eye = vsetq_lane_f32(0.0f, eye, 3);
                at = vsetq_lane_f32(0.0f, at, 3);
            }
        }
    }
    camera->m_View->m_At._v = at;
    camera->m_View->m_Eye._v = eye;
    camera->m_View->m_Up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    camera->m_View->calcLookAt(true);
}

/** The view in a room without a road: `target` seen from the state's own direction and distance. */
void UpdateNoRoad(MainCamera* camera, Target* target, f32 step, f32 viewAngleY,
                  gfx::Camera* cam) {
    // No road in this room: the shifts follow the target, and the view is placed from the
    // target by its own target rotation and distance.
    camera->m_ShiftTranslateX.update(camera->m_ShiftXRate, 1.0f,
                                     step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);
    camera->m_ShiftTranslateY.update(camera->m_ShiftYRate, 1.0f,
                                     step, target, camera->m_DisableShiftY, camera->m_View->m_ViewMtx);
    camera->m_ShiftX.update(camera->m_ShiftXViewRate, 1.0f,
                            step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);
    camera->m_ShiftY.update(camera->m_ShiftYViewRate, 1.0f,
                            step, target, camera->m_DisableShiftY, camera->m_View->m_ViewMtx);
    camera->m_PartyShift.update(camera->m_ShiftXRate, 1.0f,
                                step, target, camera->m_DisableShiftX, camera->m_View->m_ViewMtx);
    math::Vec3 pos = target->getPos();
    float32x4_t at = vsetq_lane_f32(pos.get_y() + 4.0f, pos._v, 1);
    // The X shift (less the party's) moves the look-at across the view, the Y shift along
    // it, each as a share of how far the view reaches.
    if (!g_NoRoadShiftXOff) {
        f32 shift = camera->m_ShiftTranslateX.m_Value - camera->m_PartyShift.m_Value;
        f32 fovy = camera->m_Projection->m_FovyDeg;
        f32 aspect = camera->m_Projection->m_Aspect;
        f32 distance = cam->m_View->m_TargetDistance;
        f32 fov = nn::util::DegreeToRadian(fovy);
        f32 across = shift * (aspect * (distance * nn::util::SinEst(fov) / nn::util::CosEst(fov)));
        f32 rad = nn::util::DegreeToRadian(viewAngleY);
        f32 c = nn::util::CosEst(rad);
        f32 dx = across * c;
        f32 s = nn::util::SinEst(rad);
        f32 dz = -across * s;
        at = vsetq_lane_f32(vgetq_lane_f32(at, 0) + dx, at, 0);
        at = vsetq_lane_f32(vgetq_lane_f32(at, 2) + dz, at, 2);
        at = vsetq_lane_f32(0.0f, at, 3);
    }
    if (!g_NoRoadShiftYOff) {
        f32 shift = camera->m_ShiftTranslateY.m_Value;
        f32 fovy = camera->m_Projection->m_FovyDeg;
        f32 aspect = camera->m_Projection->m_Aspect;
        f32 distance = cam->m_View->m_TargetDistance;
        f32 fov = nn::util::DegreeToRadian(fovy);
        f32 along = shift * (aspect * (distance * nn::util::SinEst(fov) / nn::util::CosEst(fov)));
        f32 rad = nn::util::DegreeToRadian(viewAngleY);
        f32 dx = along * nn::util::SinEst(rad);
        f32 dz = -along * nn::util::CosEst(rad);
        at = vsetq_lane_f32(vgetq_lane_f32(at, 0) + dx, at, 0);
        at = vsetq_lane_f32(vgetq_lane_f32(at, 2) + dz, at, 2);
        at = vsetq_lane_f32(0.0f, at, 3);
    }
    camera->m_View->m_At._v = at;
    const f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    gfx::cam::View* view = camera->m_View;
    view->m_TargetRotRad._v = nn::util::neon::VectorSet(
        degToRad * view->m_TargetRotDeg._v[0],
        degToRad * view->m_TargetRotDeg._v[1],
        degToRad * view->m_TargetRotDeg._v[2]);
    view->calcTarget();
}

void MainCamera::update(f32 step) {
    // A state runs in one of three ways: a camera animation (m_UseAnim), following a target
    // (m_UseRoad), or neither, which leaves the view as scripts set it and only rebuilds the
    // projection.
    gfx::Camera* cam = m_Controller->m_Camera;
    f32 viewAngleY = vgetq_lane_f32(m_Controller->m_Blend->m_TargetRot.m_Value._v, 1);
    m_ViewAngleY = viewAngleY;
    if (!m_Active) {
        return;
    }
    if (m_UseAnim) {
        UpdateAnim(this);
    } else if (!m_UseRoad) {
        gfx::cam::Projection* projection = m_Projection;
        if (!projection->m_IsPerspective) {
            projection->setTypeToOrtho(false);
        } else {
            projection->m_FovyRad =
                projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            projection->setTypeToPerspective(false);
        }
        m_View->calcLookAt(true);
    } else {
        if (m_ResetRoad) {
            if (m_Road->m_Data != nullptr) {
                m_Road->reset();
            }
            m_ResetRoad = false;
        }
        // What the camera follows; the fixed point keeps the target's last position.
        Target* target;
        if (Target* named = m_Target.get()) {
            m_StaticTarget.m_Pos = named->getPos();
            target = named;
        } else {
            target = &m_StaticTarget;
        }
        if (m_Road != nullptr && m_Road->m_Data != nullptr && m_Road->m_Data->m_CurveGroupCount != 0) {
            UpdateRoad(this, target, step, viewAngleY, cam);
        } else {
            UpdateNoRoad(this, target, step, viewAngleY, cam);
        }
    }
    m_Listener.update(m_View);
}

void MainCamera::beginAnim() {}

/** Slot of the base camera for the end of a camera animation; empty for this one. */
void MainCamera::endAnim() {}

}  // namespace cam
}  // namespace wld
