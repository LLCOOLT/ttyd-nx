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

// The defaults of a new state's shifts (writable globals of the cam unit; not mapped yet).
extern bool g_DefaultDisableShiftX;
extern f32 g_DefaultShiftXRate;
extern f32 g_DefaultShiftXViewRate;
extern f32 g_DefaultShiftReserveCount;
extern f32 g_DefaultShiftMaxSpeed;
extern f32 g_DefaultShiftMaxAccel;
extern bool g_DefaultDisableShiftY;
extern f32 g_DefaultShiftYRate;
extern f32 g_DefaultShiftYViewRate;
// Set, the X and Y shifts do not move the view in a room without a road (cam unit globals; not
// mapped yet).
extern bool g_NoRoadShiftXOff;
extern bool g_NoRoadShiftYOff;

namespace {

// Sets the speed limits of `shift` and starts it over, as MainCamera::reset does.
inline void ResetShift(Shift& shift, f32 reserveCount, f32 maxSpeed, f32 maxAccel) {
    shift.Shift::reset();
    shift.m_ReserveCount = reserveCount;
    shift.m_Max = maxSpeed;
    shift.m_Accel = maxAccel;
}

// The view of a camera animation that MainCamera::update reads. Main reaches it through an
// animation slot of the model (gfx::anim::Anim): at 0x2c0 its g3d camera animation objects, at
// 0x2d8 the scene animation resource that names them, at 0x2e0 their count. anim_set.h maps
// 0x2c0 and 0x2e0 as the material shader-parameter animations; the camera reading is the one
// the result layout below fits (nn::g3d::CameraAnimResult), so the slot is read through these
// views. Names invented (NAME_PROVENANCE.md).
struct CameraAnimResult {
    f32 m_Near;
    f32 m_Far;
    f32 m_Aspect;
    f32 m_FovyRad;
    f32 m_Pos[3];
    // An aim camera's look-at, or a rotate camera's rotation (radians).
    f32 m_AimOrRotate[3];
    f32 m_TwistRad;
};

// A user data entry of an animation resource (0x40 bytes).
struct AnimUserData {
    const char* m_Name;    // 0x00
    const s32* m_Values;   // 0x08
    s32 m_Count;           // 0x10
    u8 m_Type;             // 0x14: 0 for integers
    u8 pad_15[0x40 - 0x15];
};

// A g3d camera animation resource: bit 8 of its flags makes it a rotate camera.
struct CameraAnimRes {
    u8 pad_0[4];
    u16 m_Flags;  // 0x04
    u8 pad_6[0x20 - 0x6];
    const AnimUserData* m_UserData;     // 0x20
    const nn::g3d::ResDic* m_UserDataDic;  // 0x28
};

// A g3d camera animation object (0x68 bytes).
struct CameraAnimObj {
    u8 pad_0[0x48];
    const CameraAnimResult* m_Result;  // 0x48
    u8 pad_50[0x60 - 0x50];
    const CameraAnimRes* m_Res;  // 0x60
};

struct SceneAnimRes {
    u8 pad_0[0x20];
    const nn::g3d::ResDic* m_CameraAnimDic;  // 0x20
};

struct AnimSlotCameras {
    u8 pad_0[0x2c0];
    CameraAnimObj* m_CameraAnims;  // 0x2c0
    u8 pad_2c8[0x2d8 - 0x2c8];
    const SceneAnimRes* m_SceneAnim;  // 0x2d8
    s32 m_CameraAnimCount;  // 0x2e0
};

// A camera animation's rotate-camera flag.
const u16 CAMERA_ANIM_ROTATE = 1 << 8;

// FAKE: nn::util::SinCosEst is inline (not always_inline) in util_MathEst.h, so clang stops
// inlining it in MainCamera::update; main has it inlined at all sites.
__attribute__((always_inline)) inline void SinCosEstInline(f32* pOutSin, f32* pOutCos, f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    f32 s = nn::util::detail::SinCoefficients[0];
    s = nn::util::detail::SinCoefficients[1] - s * x2;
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
    c = x2 * c + 1.0f;
    c = sign * c;
    *pOutSin = s;
    *pOutCos = c;
}

// FAKE: SinCosEstInline's if/else-if/else in ReduceRadian stays branched in ViewReach, whereas
// main uses fcsel in all three ViewReach sites and places NoRoad before Road part 2.
__attribute__((always_inline)) inline void SinCosEstSelect(f32* pOutSin, f32* pOutCos, f32 radian) {
    f32 rounding = radian >= 0.0f ? 0.5f : -0.5f;
    f32 turns = static_cast<f32>(static_cast<s32>(radian * nn::util::detail::Float1Divided2Pi + rounding));
    radian -= nn::util::detail::Float2Pi * turns;
    f32 x = radian;
    f32 sign = 1.0f;
    if (radian > nn::util::detail::FloatPiDivided2) {
        x = nn::util::detail::FloatPi - radian;
        sign = -1.0f;
    }
    if (radian < -nn::util::detail::FloatPiDivided2) {
        x = -nn::util::detail::FloatPi - radian;
        sign = -1.0f;
    }
    f32 x2 = x * x;
    f32 s = nn::util::detail::SinCoefficients[0];
    s = nn::util::detail::SinCoefficients[1] - s * x2;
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
    c = x2 * c + 1.0f;
    c = sign * c;
    *pOutSin = s;
    *pOutCos = c;
}

// How far the view reaches across at the camera's target distance: that distance times the
// tangent of the projection's field of view.
// FAKE: always_inline, as the game has it inlined at both uses.
__attribute__((always_inline)) inline f32 ViewReach(const gfx::cam::Projection* projection, const gfx::Camera* camera) {
    f32 s;
    f32 c;
    SinCosEstSelect(&s, &c, nn::util::DegreeToRadian(projection->m_FovyDeg));
    return (camera->m_View->m_TargetDistance * s) / c;
}

}  // namespace

// 0x71003ccad4
nn::util::Vector3f StaticTarget::getPos() { return m_Pos; }

// 0x71003ccadc
nn::util::Vector3f StaticTarget::getRaisedPos() {
    nn::util::Vector3f pos;
    pos._v = nn::util::neon::VectorSet(m_Pos._v[0], m_Pos._v[1] + 0.1f, m_Pos._v[2]);
    return pos;
}

// 0x71003ccb0c
f32 StaticTarget::getOffsetY() { return 0.0f; }

// 0x71003ccb14
f32 StaticTarget::getOffsetZ() { return 0.0f; }

// 0x71003ccb1c
chr::Chr* StaticTarget::getChr() { return nullptr; }

// 0x71003ccb24
TargetHandle::~TargetHandle() {}

// 0x71003ca1f8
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

// 0x71003ca6ec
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
      m_AnimTarget(util::HandleBase::FieldsFirst()),
      m_Controller(controller) {
    m_Name[0] = '\0';
    m_Road = new RoadCamera();
    m_AnimName[0] = '\0';
}

// 0x71003cab9c
// 0x71003cad54
MainCamera::~MainCamera() {
    delete m_Road;
}

// 0x71003cad98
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
struct ShiftParam {
    bool disable;
    f32 rate;
    f32 rateZScale;
    f32 viewRate;
    f32 reserveCount;
    f32 maxSpeed;
    f32 maxAccel;
};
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

// 0x71003caf08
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

// The camera animation of the model camera->m_AnimTarget names: camera->m_AnimFrame (0-15) picks the model's
// animation slot, camera->m_AnimName the camera animation in it (the first when empty). Its eye and
// look-at (or rotation), twist and projection are moved into the model's frame: its position,
// turned by its facing and camera->m_AnimRotateY, plus camera->m_AnimOffset. Unless the animation's user data
// "NearFarOff" is set, its near and far replace the projection's. Inlined into MainCamera::update.
void UpdateAnim(MainCamera* camera) {
    util::HandlePtr* handle = camera->m_AnimTarget.get();
    if (handle == nullptr || camera->m_AnimFrame > 15) {
        return;
    }
    gfx::models::DefaultObj* model = static_cast<gfx::models::DefaultObj*>(handle);
    const AnimSlotCameras* slot = reinterpret_cast<const AnimSlotCameras*>(model->m_AnimSet->m_Anims[camera->m_AnimFrame].get());
    if (slot == nullptr || slot->m_SceneAnim == nullptr) {
        return;
    }
    s32 index = 0;
    if (camera->m_AnimName[0] != '\0') {
        const nn::g3d::ResDic* dic = slot->m_SceneAnim->m_CameraAnimDic;
        if (dic == nullptr) {
            return;
        }
        index = dic->FindIndex(camera->m_AnimName);
        if (index < 0) {
            return;
        }
    }
    if (index >= slot->m_CameraAnimCount) {
        return;
    }
    model->calcAnim();
    const CameraAnimObj& anim = slot->m_CameraAnims[index];
    const CameraAnimResult* result = anim.m_Result;
    const CameraAnimRes* res = anim.m_Res;
    bool keepNearFar = false;
    if (res->m_UserDataDic != nullptr) {
        s32 data = res->m_UserDataDic->FindIndex("NearFarOff");
        if (data != -1 && res->m_UserData != nullptr) {
            const AnimUserData& entry = res->m_UserData[data];
            if (entry.m_Type == 0 && entry.m_Count >= 1) {
                keepNearFar = entry.m_Values[0] != 0;
            }
        }
    }

    // The model's frame: its facing on the ground, turned by camera->m_AnimRotateY.
    model = static_cast<gfx::models::DefaultObj*>(camera->m_AnimTarget.get());
    math::Vec3 facing;
    facing._v = vsetq_lane_f32(0.0f, model->m_Srt->m_WorldMatrix._m.val[2], 1);
    facing.Normalize();
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(camera->m_AnimRotateY));
    f32 turnC = facing.get_z() * c - facing.get_x() * s;
    f32 turnS = facing.get_z() * s + facing.get_x() * c;
    float32x4_t base = model->m_Translate->m_Vec;
    f32 px = result->m_Pos[0];
    f32 py = result->m_Pos[1];
    f32 pz = result->m_Pos[2];
    f32 eyeX = base[0] + 0.0f + camera->m_AnimOffset._v[0] + px * turnC + pz * turnS;
    f32 eyeY = base[1] + 0.0f + camera->m_AnimOffset._v[1] + py;
    f32 eyeZ = base[2] + 0.0f + camera->m_AnimOffset._v[2] + (pz * turnC - px * turnS);
    f32 eyeW = base[3] + 0.0f + camera->m_AnimOffset._v[3] + 0.0f;
    const f32 radToDeg = nn::util::detail::FloatDegree180 / nn::util::detail::FloatPi;
    const f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    gfx::cam::View* view = camera->m_View;
    if ((res->m_Flags & CAMERA_ANIM_ROTATE) == 0) {
        // An aim camera: the eye and the look-at, both moved into the model's frame.
        f32 ax = result->m_AimOrRotate[0] - px;
        f32 ay = result->m_AimOrRotate[1] - py;
        f32 az = result->m_AimOrRotate[2] - pz;
        view->m_Eye._v = float32x4_t{eyeX, eyeY, eyeZ, eyeW};
        view->m_At._v = float32x4_t{eyeX + turnC * ax + turnS * az, eyeY + ay, eyeZ + (turnC * az - turnS * ax),
                                    eyeW + 0.0f};
        view->m_TwistDeg = radToDeg * result->m_TwistRad;
    } else {
        // A rotate camera: the view works out the look-at from the rotation, then the eye and
        // that look-at are moved into the model's frame.
        math::Vec3 eye(px, py, pz);
        math::Vec3 rotate(result->m_AimOrRotate[0], result->m_AimOrRotate[1], result->m_AimOrRotate[2]);
        view->setRotCamRad(eye, rotate);
        view = camera->m_View;
        float32x4_t look = vsubq_f32(view->m_At._v, view->m_Eye._v);
        view->m_Eye._v = float32x4_t{eyeX, eyeY, eyeZ, eyeW};
        view->m_At._v = float32x4_t{eyeX + turnC * look[0] + turnS * look[2], eyeY + look[1],
                                    eyeZ + (turnC * look[2] - turnS * look[0]), eyeW + 0.0f};
    }
    view->m_TwistRad = degToRad * view->m_TwistDeg;
    view->calcAim();

    gfx::cam::Projection* projection = camera->m_Projection;
    if (projection->m_IsPerspective) {
        f32 near = keepNearFar ? projection->m_Near : result->m_Near;
        f32 far = keepNearFar ? projection->m_Far : result->m_Far;
        projection->m_FovyRad = result->m_FovyRad;
        projection->m_Aspect = result->m_Aspect;
        projection->m_Near = near;
        projection->m_Far = far;
        projection->m_FovyDeg = radToDeg * result->m_FovyRad;
        projection->setTypeToPerspective(false);
        // FIXME: main then calls 0x710023c8f8 on the view (View::calcTargetDeg, or a function
        // folded with it; it passes 1 in w1) and rebuilds the projection once more.
        camera->m_View->calcTargetDeg();
        projection = camera->m_Projection;
        projection->m_FovyRad = degToRad * projection->m_FovyDeg;
        projection->setTypeToPerspective(false);
    }
}

// 0x71003cb6ec
void MainCamera::update(f32 step) {
    // A state runs in one of three ways: a camera animation (m_UseAnim, Manager::playAnim), the
    // road camera (m_UseRoad, with the shifts), or neither, which leaves the view as the
    // natives set it and only rebuilds the projection.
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
        Target* target = &m_StaticTarget;
        if (Target* named = m_Target.get()) {
            m_StaticTarget.m_Pos = named->getPos();
            target = named;
        }
        if (m_Road != nullptr && m_Road->m_Data != nullptr && m_Road->m_Data->m_CurveGroupCount != 0) {
            // On a road: the X shift may move the view as far as the current curve allows.
            RoadPlay* play = m_Road->m_Play;
            f32 shiftXRate = play->m_Target.m_On ? play->m_Target.m_ShiftXRate : 0.0f;
            m_ShiftTranslateX.update(shiftXRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);
            m_ShiftTranslateY.update(m_ShiftYRate, 1.0f, step, target, m_DisableShiftY, m_View->m_ViewMtx);
            m_ShiftX.update(m_ShiftXViewRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);
            m_ShiftY.update(m_ShiftYViewRate, 1.0f, step, target, m_DisableShiftY, m_View->m_ViewMtx);
            shiftXRate = m_Road->m_Play->m_Target.m_On ? m_Road->m_Play->m_Target.m_ShiftXRate : 0.0f;
            m_PartyShift.update(shiftXRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);

            // The road camera from the target's position, its floor probe a little above it.
            math::Vec3 pos = target->getPos();
            math::Vec3 probe = target->getRaisedPos();
            RoadView view;
            m_Road->calc(m_Projection->m_Aspect, m_RoadProjectionNear,
                         m_ShiftTranslateX.m_Value - m_PartyShift.m_Value, step, &pos, &probe, &view, true);
            m_Projection->m_FovyDeg = view.m_FovY;
            m_Projection->m_Near = view.m_Near;
            m_Projection->m_Far = view.m_Far;
            gfx::cam::Projection* projection = m_Projection;
            if (!projection->m_IsPerspective) {
                projection->setTypeToOrtho(false);
            } else {
                projection->m_FovyRad =
                    projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                projection->setTypeToPerspective(false);
            }
            f32 eyeX = view.m_Eye[0];
            f32 eyeY = view.m_Eye[1];
            f32 eyeZ = view.m_Eye[2];
            f32 atX = view.m_At[0];
            f32 atY = view.m_At[1];
            f32 atZ = view.m_At[2];
            if (!m_DisableShiftY) {
                // The Y shift, as a share of how far the view reaches.
                f32 ratio = m_ShiftTranslateY.m_Value / m_ShiftYRate;
                f32 lift = m_ShiftTranslateY.m_Value * m_Projection->m_Aspect * ViewReach(m_Projection, cam);
                if (ratio <= 0.0f) {
                    // Down (or none): the eye and the look-at move together along the tangent from
                    // the eye to a circle of radius 1000 under the target (in the view's height and
                    // depth), by 1.5 times the share, turned to the view's Y angle; the eye stays at
                    // most 47 behind the lift in depth.
                    f32 centerY = target->getPos()._v[1] - 1000.0f;
                    f32 targetZ = target->getPos()._v[2];
                    f32 ey = eyeY - centerY;
                    f32 ez = eyeZ - targetZ;
                    // The tangent point (ty, tz) is on the eye's polar line ty * ey + tz * ez = 1000^2.
                    f32 ey2 = ey * ey;
                    f32 qa = (ez * ez) / ey2 + 1.0f;
                    f32 qb = (ez * -2e6f) / ey2;
                    f32 disc = qb * qb + (1e12f / ey2 + -1e6f) * qa * -4.0f;
                    f32 tz = (sqrtf(disc) - qb) / (qa + qa);
                    if (ez < tz) {
                        tz = (-qb - sqrtf(disc)) / (qa + qa);
                    }
                    f32 viewY = (atY - centerY) - ey;
                    f32 viewZ = (atZ - targetZ) - ez;
                    f32 viewLength = sqrtf(viewY * viewY + viewZ * viewZ);
                    f32 tangentZ = tz - ez;
                    f32 tangentY = (1e6f - ez * tz) / ey - ey;
                    f32 tangentLength = sqrtf(tangentZ * tangentZ + tangentY * tangentY);
                    // The angle between the view and the tangent (worked out; nothing reads it).
                    f32 cosTurn = (viewZ * tangentZ + viewY * tangentY) / (viewLength * tangentLength);
                    f32 sinTurn = sqrtf(1.0f - cosTurn * cosTurn);
                    (void)sinTurn;
                    f32 s;
                    f32 c;
                    SinCosEstInline(&s, &c, nn::util::DegreeToRadian(viewAngleY));
                    f32 dx = lift * (-tangentZ / tangentLength) * s * 1.5f;
                    f32 dy = lift * (tangentY / tangentLength) * 1.5f;
                    f32 dz = (-tangentZ / tangentLength) * -lift * c * 1.5f;
                    eyeX += dx;
                    eyeY += dy;
                    eyeZ += dz;
                    atX += dx;
                    atY += dy;
                    atZ += dz;
                    f32 over = (dy + 47.0f) - eyeZ;
                    if (over < 0.0f) {
                        atZ += over;
                        eyeZ += over;
                    }
                } else {
                    // Up: only the look-at moves, along the view's Y angle (depth scaled by
                    // m_ShiftYRateZScale).
                    f32 s;
                    f32 c;
                    SinCosEstInline(&s, &c, nn::util::DegreeToRadian(viewAngleY));
                    atX += lift * s;
                    atZ += m_ShiftYRateZScale * (c * -lift);
                }
            }
            m_View->m_At._v = nn::util::neon::VectorSet(atX, atY, atZ);
            m_View->m_Eye._v = nn::util::neon::VectorSet(eyeX, eyeY, eyeZ);
            m_View->m_Up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
            m_View->calcLookAt(true);
        } else {
            // No road in this room: the shifts follow the target, and the view is placed from the
            // target by its own target rotation and distance.
            m_ShiftTranslateX.update(m_ShiftXRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);
            m_ShiftTranslateY.update(m_ShiftYRate, 1.0f, step, target, m_DisableShiftY, m_View->m_ViewMtx);
            m_ShiftX.update(m_ShiftXViewRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);
            m_ShiftY.update(m_ShiftYViewRate, 1.0f, step, target, m_DisableShiftY, m_View->m_ViewMtx);
            m_PartyShift.update(m_ShiftXRate, 1.0f, step, target, m_DisableShiftX, m_View->m_ViewMtx);
            math::Vec3 pos = target->getPos();
            f32 x = pos.get_x();
            f32 y = pos.get_y() + 4.0f;
            f32 z = pos.get_z();
            // The X shift (less the party's) moves the look-at across the view, the Y shift along
            // it, each as a share of how far the view reaches.
            if (!g_NoRoadShiftXOff) {
                f32 across = (m_ShiftTranslateX.m_Value - m_PartyShift.m_Value) * m_Projection->m_Aspect *
                             ViewReach(m_Projection, cam);
                f32 s;
                f32 c;
                SinCosEstInline(&s, &c, nn::util::DegreeToRadian(viewAngleY));
                x += across * c;
                z -= across * s;
            }
            if (!g_NoRoadShiftYOff) {
                f32 along = m_ShiftTranslateY.m_Value * m_Projection->m_Aspect * ViewReach(m_Projection, cam);
                f32 s;
                f32 c;
                SinCosEstInline(&s, &c, nn::util::DegreeToRadian(viewAngleY));
                x += along * s;
                z -= along * c;
            }
            m_View->m_At._v = nn::util::neon::VectorSet(x, y, z);
            const f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
            m_View->m_TargetRotRad._v = nn::util::neon::VectorSet(
                degToRad * m_View->m_TargetRotDeg._v[0],
                degToRad * m_View->m_TargetRotDeg._v[1],
                degToRad * m_View->m_TargetRotDeg._v[2]);
            m_View->calcTarget();
        }
    }
    m_Listener.update(m_View);
}


// 0x71003cca3c
void MainCamera::beginAnim() {}

// 0x71003cca40
void MainCamera::endAnim() {}

}  // namespace cam
}  // namespace wld

namespace {

// FAKE: main keeps ResDic::FindIndex(string_view) out of line for MainCamera::update (0x71003cb4dc),
// which is not matched yet; a used member pointer emits it here (0x71003ccb4c). Drop once update
// calls it.
__attribute__((used)) int (nn::util::ResDic::*const s_KeepFindIndex)(const std::string_view&) const =
    &nn::util::ResDic::FindIndex;

}  // namespace
