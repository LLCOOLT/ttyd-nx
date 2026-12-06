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

// A new state's shift (each shift's constructor, inlined).
inline void InitShift(Shift& shift, bool inverted, f32 reserveCount, f32 maxSpeed, f32 maxAccel) {
    shift.m_Inverted = inverted;
    shift.m_Use = true;
    shift.m_Value = 0.0f;
    shift.m_Speed = 0.0f;
    shift.m_Rate = 0.0f;
    shift.m_Count = 0.0f;
    shift.m_Moving = 0.0f;
    shift.m_ReserveCount = reserveCount;
    shift.m_Max = maxSpeed;
    shift.m_Accel = maxAccel;
    shift.m_PrevPos[0] = 0.0f;
    shift.m_PrevPos[1] = 0.0f;
    shift.m_Velocity._v = nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f);
    shift.m_AutoCentering = false;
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

// How far the view reaches across at the camera's target distance: that distance times the
// tangent of the projection's field of view.
// FAKE: always_inline, as the game has it inlined at both uses.
__attribute__((always_inline)) inline f32 ViewReach(const gfx::cam::Projection* projection, const gfx::CameraController* controller) {
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(projection->m_FovyDeg));
    return (controller->m_Camera->m_View->m_TargetDistance * s) / c;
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
    switch (m_Mode) {
    case LISTENER_MODE_DEFAULT: {
        // The newest point the view looked at replaces the oldest; the view has settled when
        // they are all the same.
        m_History.pop_back();
        MainCameraHistoryEntry entry;
        memcpy(&entry, &view->m_At, sizeof(entry));
        m_History.push_front(entry);
        bool settled = true;
        for (const MainCameraHistoryEntry& old : m_History) {
            if (memcmp(&old, &entry, sizeof(entry)) != 0) {
                settled = false;
                break;
            }
        }
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr) {
            if (m_SmoothMove) {
                // A third of the way to the point looked at each frame.
                m_Settled = false;
                m_Pos._v = nn::util::neon::VectorSet(
                    m_Pos._v[0] + (view->m_At._v[0] - m_Pos._v[0]) * (1.0f / 3.0f),
                    m_Pos._v[1] + (view->m_At._v[1] - m_Pos._v[1]) * (1.0f / 3.0f),
                    m_Pos._v[2] + (view->m_At._v[2] - m_Pos._v[2]) * (1.0f / 3.0f));
                return;
            }
            m_Pos = view->m_At;
            m_Settled = false;
            return;
        }
        f32 x;
        f32 y;
        f32 z;
        if (!m_AlwaysHomingPlayer) {
            // Over the point looked at: at Mario's height while he is not stopped by a script,
            // else at the view's while he is hidden or the view moves (unless a door is being
            // gone through).
            x = view->m_At._v[0];
            z = view->m_At._v[2];
            bool home = true;
            if (!mario->m_StopWait->isStop()) {
                y = mario->m_Position.get_y() + mario->m_HitHeight;
                m_Settled = settled;
            } else {
                y = view->m_At._v[1];
                if (!mario->isVisible() ||
                    ((!settled || !m_Settled) && !(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO))) {
                    m_Settled = false;
                    home = false;
                }
            }
            if (home) {
                // Moved towards the eye until it is as far from it as Mario is, at his height.
                math::Vec3 point(x, y, z);
                math::Vec3 eye;
                eye._v = view->m_Eye._v;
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
                y = mario->m_Position.get_y() + mario->m_HitHeight;
                x = point.get_x();
                z = point.get_z();
            }
        } else {
            // On Mario, at his height unless his fall script is running.
            x = mario->m_Position.get_x();
            z = mario->m_Position.get_z();
            y = 0.0f;
            as::Context* event = mario->m_SystemCtrlEvent.get();
            if (event == nullptr || event->m_State != as::Context::STATE_RUNNING) {
                y = mario->m_Position.get_y() + mario->m_HitHeight;
            }
        }
        if (!m_SmoothMove) {
            m_Pos._v = nn::util::neon::VectorSet(x, y, z);
            return;
        }
        m_Pos._v = float32x4_t{m_Pos._v[0] + (x - m_Pos._v[0]) * (1.0f / 3.0f),
                               m_Pos._v[1] + (y - m_Pos._v[1]) * (1.0f / 3.0f),
                               m_Pos._v[2] + (z - m_Pos._v[2]) * (1.0f / 3.0f), m_Pos._v[3] + 0.0f};
        break;
    }
    case LISTENER_MODE_SCALE: {
        // Between the eye and the point looked at, by m_Param[0].
        f32 rate = m_Param[0];
        m_Pos._v = nn::util::neon::VectorSet(view->m_Eye._v[0] + rate * (view->m_At._v[0] - view->m_Eye._v[0]),
                                             view->m_Eye._v[1] + rate * (view->m_At._v[1] - view->m_Eye._v[1]),
                                             view->m_Eye._v[2] + rate * (view->m_At._v[2] - view->m_Eye._v[2]));
        break;
    }
    case LISTENER_MODE_NEAR_XZ: {
        // The point of the line of sight nearest to m_Param.
        math::Vec3 eye;
        eye._v = view->m_Eye._v;
        math::Vec3 dir;
        dir._v = vsubq_f32(view->m_At._v, view->m_Eye._v);
        dir.Normalize();
        float32x4_t param = {m_Param[0], m_Param[1], m_Param[2], 0.0f};
        math::Vec3 toParam;
        toParam._v = vsubq_f32(param, eye._v);
        f32 along = vaddvq_f32(vmulq_f32(toParam._v, dir._v));
        m_Pos._v = vmlaq_n_f32(eye._v, dir._v, along);
        break;
    }
    case LISTENER_MODE_FIX_XYZ:
        m_Pos._v = nn::util::neon::VectorSet(m_Param[0], m_Param[1], m_Param[2]);
        break;
    case LISTENER_MODE_HOMING_Y: {
        // Under the point looked at, at Mario's height.
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr) {
            m_Pos = view->m_At;
        } else {
            m_Pos._v = nn::util::neon::VectorSet(view->m_At._v[0], mario->m_Position.get_y() + mario->m_HitHeight,
                                                 view->m_At._v[2]);
        }
        break;
    }
    }
}

// 0x71003ca6ec
MainCamera::MainCamera(gfx::CameraController* controller) {
    memset(m_Name, 0, sizeof(m_Name));
    m_UseRoad = true;
    m_UseAnim = false;
    m_StaticTarget.m_Pos._v = nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f);
    m_ShiftXRateZScale = 1.0f;
    m_DisableShiftX = g_DefaultDisableShiftX;
    m_ShiftXRate = g_DefaultShiftXRate;
    m_ShiftXViewRate = g_DefaultShiftXViewRate;
    m_ShiftXReserveCount = g_DefaultShiftReserveCount;
    m_ShiftXMaxSpeed = g_DefaultShiftMaxSpeed;
    m_ShiftXMaxAccel = g_DefaultShiftMaxAccel;
    m_DisableShiftY = g_DefaultDisableShiftY;
    m_ShiftYRateZScale = 1.0f;
    m_ShiftYRate = g_DefaultShiftYRate;
    m_ShiftYReserveCount = g_DefaultShiftReserveCount;
    m_ShiftYMaxSpeed = g_DefaultShiftMaxSpeed;
    m_ShiftYMaxAccel = g_DefaultShiftMaxAccel;
    m_ShiftYViewRate = g_DefaultShiftYViewRate;
    InitShift(m_ShiftTranslateX, false, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
    InitShift(m_ShiftTranslateY, true, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel);
    InitShift(m_ShiftX, false, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
    InitShift(m_ShiftY, true, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel);
    // TODO: m_PartyShift is a wld::cam::PartyShift (vtable from the GOT); 0x4d8 and 0x4dc get
    // 20.0 and 0.96.
    InitShift(m_PartyShift, false, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
    m_PartyShiftState = 0;
    m_PausePartyShift = false;
    m_AnimFrame = 0;
    m_ResetRoad = false;
    m_RoadProjectionNear = 1.0f;
    m_Road = nullptr;
    m_Active = true;
    m_Controller = controller;
    m_Listener.m_Mode = LISTENER_MODE_DEFAULT;
    m_Listener.m_Param[0] = 0.0f;
    m_Listener.m_Param[1] = 0.0f;
    m_Listener.m_Param[2] = 0.0f;
    m_Listener.m_Pos._v = nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f);
    m_Listener.m_Disable = true;
    m_Listener.m_AlwaysHomingPlayer = false;
    m_Listener.m_SmoothMove = false;
    // Three points of history, all zero.
    MainCameraHistoryEntry zero = {};
    for (s32 i = 0; i < 3; i++) {
        m_Listener.m_History.push_back(zero);
    }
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
        ResetShift(m_ShiftTranslateX, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
        ResetShift(m_ShiftX, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
        ResetShift(m_PartyShift, m_ShiftXReserveCount, m_ShiftXMaxSpeed, m_ShiftXMaxAccel);
        // FIXME: also clears PartyShift's member at 0x4d4.
        m_PartyShiftState = 0;
        m_PausePartyShift = false;
    }
    if ((option >> 2) & 1) {
        ResetShift(m_ShiftTranslateY, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel);
        ResetShift(m_ShiftY, m_ShiftYReserveCount, m_ShiftYMaxSpeed, m_ShiftYMaxAccel);
    }
    if ((option >> 3) & 1) {
        m_ResetRoad = true;
    }
    m_Listener.m_Disable = false;
}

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
    m_StaticTarget.m_Pos = source.m_StaticTarget.m_Pos;
    m_ViewAngleY = source.m_ViewAngleY;
    m_DisableShiftX = source.m_DisableShiftX;
    m_ShiftXRate = source.m_ShiftXRate;
    m_ShiftXRateZScale = source.m_ShiftXRateZScale;
    m_ShiftXViewRate = source.m_ShiftXViewRate;
    m_ShiftXReserveCount = source.m_ShiftXReserveCount;
    m_ShiftXMaxSpeed = source.m_ShiftXMaxSpeed;
    m_ShiftXMaxAccel = source.m_ShiftXMaxAccel;
    m_DisableShiftY = source.m_DisableShiftY;
    m_ShiftYRate = source.m_ShiftYRate;
    m_ShiftYRateZScale = source.m_ShiftYRateZScale;
    m_ShiftYViewRate = source.m_ShiftYViewRate;
    m_ShiftYReserveCount = source.m_ShiftYReserveCount;
    m_ShiftYMaxSpeed = source.m_ShiftYMaxSpeed;
    m_ShiftYMaxAccel = source.m_ShiftYMaxAccel;
    m_ShiftTranslateX = source.m_ShiftTranslateX;
    m_ShiftTranslateY = source.m_ShiftTranslateY;
    m_ShiftX = source.m_ShiftX;
    m_ShiftY = source.m_ShiftY;
    m_PartyShift = source.m_PartyShift;
    m_PartyShiftState = source.m_PartyShiftState;
    m_PausePartyShift = source.m_PausePartyShift;
    m_AnimOffset = source.m_AnimOffset;
    m_AnimRotateY = source.m_AnimRotateY;
    m_Target = source.m_Target;
    m_ResetRoad = source.m_ResetRoad;
    strcpy(m_AnimName, source.m_AnimName);
    m_AnimTarget = source.m_AnimTarget;
    m_AnimFrame = source.m_AnimFrame;
    m_Road->copyState(*source.m_Road);
    m_Active = true;
    m_Listener.m_Mode = source.m_Listener.m_Mode;
    m_Listener.m_Param[0] = source.m_Listener.m_Param[0];
    m_Listener.m_Param[1] = source.m_Listener.m_Param[1];
    m_Listener.m_Param[2] = source.m_Listener.m_Param[2];
    m_Listener.m_Pos = source.m_Listener.m_Pos;
    m_Listener.m_Disable = source.m_Listener.m_Disable;
    m_Listener.m_AlwaysHomingPlayer = source.m_Listener.m_AlwaysHomingPlayer;
    m_Listener.m_SmoothMove = source.m_Listener.m_SmoothMove;
    if (this != &source) {
        m_Listener.m_History = source.m_Listener.m_History;
    }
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

// 0x71003cb4dc
void MainCamera::update(f32 step) {
    // A state runs in one of three ways: a camera animation (m_UseAnim, Manager::playAnim), the
    // road camera (m_UseRoad, with the shifts), or neither, which leaves the view as the
    // natives set it and only rebuilds the projection.
    f32 viewAngleY = vgetq_lane_f32(m_Controller->m_Blend->m_TargetRot.m_Value._v, 1);
    m_ViewAngleY = viewAngleY;
    if (!m_Active) {
        return;
    }
    if (m_UseAnim) {
        UpdateAnim(this);
        m_Listener.update(m_View);
        return;
    }
    gfx::cam::Projection* projection = m_Projection;
    if (!m_UseRoad) {
        if (!projection->m_IsPerspective) {
            projection->setTypeToOrtho(false);
        } else {
            projection->m_FovyRad = projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            projection->setTypeToPerspective(false);
        }
        m_Listener.update(m_View);
        return;
    }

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
    const math::Mtx43* viewMtx = m_View->m_ViewMtx;
    if (m_Road == nullptr || m_Road->m_Data == nullptr || m_Road->m_Data->m_CurveGroupCount == 0) {
        // No road in this room: the shifts follow the target, and the view is placed from the
        // target by its own target rotation and distance.
        m_ShiftTranslateX.update(m_ShiftXRate, 1.0f, step, target, m_DisableShiftX, viewMtx);
        m_ShiftTranslateY.update(m_ShiftYRate, 1.0f, step, target, m_DisableShiftY, viewMtx);
        m_ShiftX.update(m_ShiftXViewRate, 1.0f, step, target, m_DisableShiftX, viewMtx);
        m_ShiftY.update(m_ShiftYViewRate, 1.0f, step, target, m_DisableShiftY, viewMtx);
        m_PartyShift.update(m_ShiftXRate, 1.0f, step, target, m_DisableShiftX, viewMtx);
        math::Vec3 pos = target->getPos();
        f32 x = pos.get_x();
        f32 z = pos.get_z();
        // The X shift (less the party's) moves the look-at across the view, the Y shift along
        // it, each as a share of how far the view reaches.
        if (!g_NoRoadShiftXOff) {
            f32 across = (m_ShiftTranslateX.m_Value - m_PartyShift.m_Value) * projection->m_Aspect *
                         ViewReach(projection, m_Controller);
            f32 s;
            f32 c;
            nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(viewAngleY));
            x += across * c;
            z -= across * s;
        }
        if (!g_NoRoadShiftYOff) {
            f32 along = m_ShiftTranslateY.m_Value * projection->m_Aspect * ViewReach(projection, m_Controller);
            f32 s;
            f32 c;
            nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(viewAngleY));
            x += along * s;
            z -= along * c;
        }
        m_View->m_At._v = nn::util::neon::VectorSet(x, pos.get_y() + 4.0f, z);
        m_View->calcTarget();
        m_Listener.update(m_View);
        return;
    }

    // On a road: the X shift may move the view as far as the current curve allows.
    RoadPlay* play = m_Road->m_Play;
    f32 shiftXRate = play->m_Target.m_On ? play->m_Target.m_ShiftXRate : 0.0f;
    m_ShiftTranslateX.update(shiftXRate, 1.0f, step, target, m_DisableShiftX, viewMtx);
    m_ShiftTranslateY.update(m_ShiftYRate, 1.0f, step, target, m_DisableShiftY, viewMtx);
    m_ShiftX.update(m_ShiftXViewRate, 1.0f, step, target, m_DisableShiftX, viewMtx);
    m_ShiftY.update(m_ShiftYViewRate, 1.0f, step, target, m_DisableShiftY, viewMtx);
    shiftXRate = m_Road->m_Play->m_Target.m_On ? m_Road->m_Play->m_Target.m_ShiftXRate : 0.0f;
    m_PartyShift.update(shiftXRate, 1.0f, step, target, m_DisableShiftX, viewMtx);

    // The road camera from the target's position, its floor probe a little above it.
    math::Vec3 pos = target->getPos();
    math::Vec3 probe = target->getRaisedPos();
    RoadView view;
    m_Road->calc(projection->m_Aspect, m_RoadProjectionNear, m_ShiftTranslateX.m_Value - m_PartyShift.m_Value, step,
                 &pos, &probe, &view, true);
    projection->m_FovyDeg = view.m_FovY;
    projection->m_Near = view.m_Near;
    projection->m_Far = view.m_Far;
    if (!projection->m_IsPerspective) {
        projection->setTypeToOrtho(false);
    } else {
        projection->m_FovyRad = projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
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
        f32 lift = m_ShiftTranslateY.m_Value * m_Projection->m_Aspect * ViewReach(m_Projection, m_Controller);
        if (m_ShiftTranslateY.m_Value / m_ShiftYRate <= 0.0f) {
            // Down (or none): the eye and the look-at move together along the tangent from the
            // eye to a circle of radius 1000 under the target (in the view's height and depth),
            // by 1.5 times the share, turned to the view's Y angle; the eye stays at most 47
            // behind the lift in depth.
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
            nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(viewAngleY));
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
            nn::util::SinCosEst(&s, &c, nn::util::DegreeToRadian(viewAngleY));
            atX += lift * s;
            atZ += m_ShiftYRateZScale * c * -lift;
        }
    }
    m_View->m_At._v = nn::util::neon::VectorSet(atX, atY, atZ);
    m_View->m_Eye._v = nn::util::neon::VectorSet(eyeX, eyeY, eyeZ);
    m_View->m_Up._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    m_View->calcLookAt();
    m_Listener.update(m_View);
}


// 0x71003cca3c
void MainCamera::beginAnim() {}

// 0x71003cca40
void MainCamera::endAnim() {}

}  // namespace cam
}  // namespace wld
