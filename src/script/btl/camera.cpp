// The script namespace `btl::camera`: natives that send requests to the battle camera
// (wld::btl::BattleCamera).

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/cam/viewproj.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"

using namespace wld::btl;

// Sets the lowest priority that may move the battle camera; orders with a lower one are ignored.
static void SetPriLimit(s32 prilimit) {
    g_BattleWork->m_Camera->m_PriLimit = prilimit;
    as::Context::current()->done();
}

// Sets what the battle camera looks at. Its zoom, speeds, limits and offset go back to their usual
// values.
static void SetMode(s32 mode, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Mode = mode;
        camera->m_Zoom = 0.0f;
        camera->m_MoveSpeedLv = 1;
        camera->m_ModeCount = 0;
        camera->m_ZoomSpeedLv = 1;
        camera->m_ModeReset = true;
        camera->m_Limit = false;
        camera->m_PosOffset = math::Vec3();
        // A request above the lowest priority keeps the axis locks.
        u32 flags = camera->m_Flags;
        u32 unlocked = flags & ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
        camera->m_Flags = (camera->m_PriLimit > 0 ? flags : unlocked) & ~CAMERA_FLAG_POS_OFFSET;
        camera->m_ModeStep = 0;
    }
    as::Context::current()->done();
}

// Sets how fast the battle camera moves and zooms, from 0 to 9. Any other value gives 1.
static void SetMoveSpeedLv(s32 lv, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        lv = (lv >= 0 && lv < 10) ? lv : 1;
        camera->m_MoveSpeedLv = lv;
        camera->m_ZoomSpeedLv = lv;
    }
    as::Context::current()->done();
}

// Sets how fast the battle camera zooms, from 0 to 9. Any other value gives 1.
static void SetZoomSpeedLv(s32 lv, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_ZoomSpeedLv = (lv >= 0 && lv < 10) ? lv : 1;
    }
    as::Context::current()->done();
}

// Sets the zoom of the battle camera.
static void SetZoom(s32 zoom, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Zoom = zoom;
    }
    as::Context::current()->done();
}

// Adds to the zoom of the battle camera.
static void AddZoom(s32 zoom, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Zoom += zoom;
    }
    as::Context::current()->done();
}

// Stops the camera shake.
static void NoShake(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags &= ~(CAMERA_FLAG_SHAKE_W | CAMERA_FLAG_SHAKE_H);
    }
    as::Context::current()->done();
}

// Keeps the battle camera from moving up and down, or lets it again.
static void NoMoveYOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_Y) | (onoff ? CAMERA_FLAG_NO_MOVE_Y : 0);
    }
    as::Context::current()->done();
}

// Keeps the battle camera from moving sideways, or lets it again.
static void NoMoveXOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_X) | (onoff ? CAMERA_FLAG_NO_MOVE_X : 0);
    }
    as::Context::current()->done();
}

// Keeps the battle camera from moving in depth, or lets it again.
static void NoMoveZOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_Z) | (onoff ? CAMERA_FLAG_NO_MOVE_Z : 0);
    }
    as::Context::current()->done();
}

// Shifts the battle camera by the given amount until the mode changes or OffPosOffsetManual ends
// it.
static void SetPosOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags |= CAMERA_FLAG_POS_OFFSET;
        camera->m_PosOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Shifts the point the battle camera stands at.
static void SetCameraOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_CameraOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Shifts the point the battle camera looks at.
static void SetTargetOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_TargetOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Ends the shift that SetPosOffset gave the battle camera.
static void OffPosOffsetManual(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags &= ~CAMERA_FLAG_POS_OFFSET;
        camera->m_PosOffset = math::Vec3();
    }
    as::Context::current()->done();
}

// Keeps the battle camera within its limits.
static void EnableLimit(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Limit = true;
    }
    as::Context::current()->done();
}

// Tilts the picture of the battle camera to the side.
static void SetViewR(f32 rot) {
    g_BattleWork->m_Camera->m_ViewR = rot;
    as::Context::current()->done();
}

// Chooses whether sounds are heard from the point given by SetDirectListenerPos instead of from the
// camera.
static void SetDirectListener(bool v) {
    g_BattleWork->m_Camera->m_DirectListener = v;
    as::Context::current()->done();
}

// Sets the point that sounds are heard from while SetDirectListener is on.
static void SetDirectListenerPos(const math::Vec3& pos) {
    g_BattleWork->m_Camera->m_DirectListenerPos = pos;
    as::Context::current()->done();
}

// The id of the unit's body (its first part with PARTSATTR_Body), or -1.
static inline s32 GetBodyPartsId(unit::BTLUNIT* unit) {
    for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
        if (parts->m_Attribute & unit::PARTSATTR_Body) {
            return parts->getId();
        }
    }
    return -1;
}

// Where a part is hit (the GameCube release's BtlUnit_GetHitPos): the part's position plus its
// hit offsets scaled by the unit's size, mirrored by its side's facing. The side's facing is read
// before the part's (main loads it ahead of the PARTSATTR_Independence test), and the base offsets
// are added before the hit offsets: main adds them in that order, and with each vector's three
// reads close together VectorCombine splits both into scalar loads as main has them.
static inline math::Vec3 GetHitPos(unit::BTLUNIT* unit, unit::UNITPARTS* parts) {
    s32 face = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    f32 x, y, z;
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        unit::BTLUNIT* owner = parts->m_Unit;
        f32 ux = owner->m_Position.get_x();
        f32 uy = owner->m_Position.get_y();
        f32 uz = owner->m_Position.get_z();
        f32 ox = parts->m_OffsetPos.get_x();
        f32 oy = parts->m_OffsetPos.get_y();
        f32 oz = parts->m_OffsetPos.get_z();
        f32 face = static_cast<f32>(owner->m_FaceDirection);
        x = ux + ox * face;
        y = uy + oy;
        z = uz + oz;
    } else {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    }
    x += parts->m_HitBaseOffset.get_x() * unit->m_StatusMg * static_cast<f32>(face);
    y += parts->m_HitBaseOffset.get_y() * unit->m_StatusMg;
    z += parts->m_HitBaseOffset.get_z() * unit->m_StatusMg;
    x += unit->m_StatusMg * parts->m_HitOffset.get_x() * static_cast<f32>(face);
    y += unit->m_StatusMg * parts->m_HitOffset.get_y();
    z += unit->m_StatusMg * parts->m_HitOffset.get_z();
    math::Vec3 out(x, y, z);
    // FAKE: keeps the VectorSet vector live across set_z so the redundant z and w=0 inserts match main.
    FAKE_VALUE_FP(out._v);
    out.set_z(z);
    return out;
}

// The unit's home position (the GameCube release's BtlUnit_GetHomePos). Inlined after
// GetBodyPartsId, its read of the unit is the newest use of the unit pointer and sits past the
// parts loop, so SimplifyCFG keeps getUnit's null path (main's `mov x8, xzr` before the loop).
static inline math::Vec3 GetHomePos(unit::BTLUNIT* unit) {
    // FAKE: keeps getUnit's null path alive past GetBodyPartsId's loop (SimplifyCFG).
    FAKE_VALUE(unit);
    float32x4_t raw = unit->m_HomePosition._v;
    float32x2_t z0 = vset_lane_f32(0.0f, vget_high_f32(raw), 1);
    // FAKE: keeps z0 in v1 so set_z reads v1.s[0] instead of raw.s[2] and reuses v0.
    FAKE_VALUE_FP(z0);
    float32x4_t v = vcombine_f32(vget_low_f32(raw), z0);
    // FAKE: keeps the VectorClearW vector live across set_z so the redundant z and w=0 inserts match main.
    FAKE_VALUE_FP(v);
    math::Vec3 out(v);
    out.set_z(vget_lane_f32(z0, 0));
    return out;
}

// The 3D camera's view, which the battle camera moves.
static inline gfx::cam::View* GetView() {
    return g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View;
}

// Homes on the unit `target1` and, unless `target2` is -1, the hit position of `target2`'s
// body. The priority is not checked.
// 0x7100760cf0
static void SetHomingUnit(s32 target1, s32 target2, s32 pri) {
    as::Context* context = as::Context::current();
    BattleCamera* camera = g_BattleWork->m_Camera;
    s32 index = BattleTransID(context, target1);
    camera->m_HomingUnit[0] = index;
    unit::BTLUNIT* unit = g_BattleWork->getUnit(index);
    s32 id = GetBodyPartsId(unit);
    camera->m_HomingParts[0] = id;
    unit::BTLUNIT* body = g_BattleWork->getUnit(index);
    if (body != nullptr) {
        body->getParts(id);
    }
    camera->m_HomingPos[0]._v = GetHomePos(unit)._v;
    if (target2 != -1) {
        index = BattleTransID(context, target2);
        camera->m_HomingUnit[1] = index;
        unit = g_BattleWork->getUnit(index);
        id = GetBodyPartsId(unit);
        camera->m_HomingParts[1] = id;
        body = g_BattleWork->getUnit(index);
        camera->m_HomingPos[1]._v = GetHitPos(unit, body != nullptr ? body->getParts(id) : nullptr)._v;
    }
    as::Context::current()->done();
}

// Homes on the part `target1_2` of the unit `target1_1` and, unless `target2_1` is -1, the hit
// position of the part `target2_2` of `target2_1`.
// 0x7100760660
static void SetHomingUnitParts(s32 target1_1, s32 target1_2, s32 target2_1, s32 target2_2, s32 pri) {
    as::Context* context = as::Context::current();
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit > pri) {
        as::Context::current()->done();
        return;
    }
    u32 index = BattleTransID(context, target1_1);
    camera->m_HomingUnit[0] = index;
    camera->m_HomingParts[0] = target1_2;
    unit::BTLUNIT* unit = g_BattleWork->m_Units[index];
    // Main looks the part up and drops it.
    if (unit != nullptr) {
        unit->getParts(target1_2);
    }
    float32x2_t homeZ = vset_lane_f32(0.0f, vget_high_f32(unit->m_HomePosition._v), 1);
    // FAKE: as in GetHomePos, keeps homeZ apart so set_z reads its lane 0.
    FAKE_VALUE_FP(homeZ);
    math::Vec3 home(vcombine_f32(vget_low_f32(unit->m_HomePosition._v), homeZ));
    // FAKE: as in GetHomePos, keeps the redundant z and w=0 inserts of set_z.
    FAKE_VALUE_FP(home._v);
    home.set_z(vget_lane_f32(homeZ, 0));
    camera->m_HomingPos[0] = home;
    if (target2_1 != -1) {
        index = BattleTransID(context, target2_1);
        camera->m_HomingUnit[1] = index;
        camera->m_HomingParts[1] = target2_2;
        unit = g_BattleWork->getUnit(index);
        unit::BTLUNIT* body = g_BattleWork->getUnit(index);
        camera->m_HomingPos[1] = GetHitPos(unit, body != nullptr ? body->getParts(target2_2) : nullptr);
    }
    as::Context::current()->done();
}

// Homes on the unit `unit` (its part `parts`) and the audience member `no`.
// 0x71007609c0
static void SetHomingUnitAudience(s32 unit, s32 parts, s32 no, s32 pri) {
    as::Context* context = as::Context::current();
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit > pri) {
        as::Context::current()->done();
        return;
    }
    AudienceWork* audience = g_BattleWork->m_Audience;
    u32 index = BattleTransID(context, unit);
    camera->m_HomingUnit[0] = index;
    camera->m_HomingParts[0] = parts;
    unit::BTLUNIT* target = g_BattleWork->m_Units[index];
    if (target != nullptr) {
        target->getParts(parts);
    }
    camera->m_HomingPos[0] = math::Vec3(nn::util::neon::VectorZeroW(target->m_Position._v));
    camera->m_HomingAudience = no;
    camera->m_HomingPos[1] = math::Vec3(audience->m_Members[no].m_Position.get_x(), audience->m_Members[no].m_Position.get_y(), audience->m_Members[no].m_Position.get_z());
    as::Context::current()->done();
}

// Shakes the camera sideways for `frame` frames, with the strength going from `w0` to `w1`.
// 0x7100760f60
static void ShakeW(f32 w0, f32 w1, f32 frame, s32 type, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        s32 count = static_cast<s32>(frame);
        camera->m_ShakeW0 = w0;
        u32 flags = camera->m_Flags;
        camera->m_ShakeW1 = w1;
        camera->m_ShakeTypeW = type;
        camera->m_Flags = flags | CAMERA_FLAG_SHAKE_W;
        camera->m_ShakeFrameW = count;
        // FAKE: empty asm barrier; the game converts the stored integer back (scvtf from a w
        // register), which the optimiser would otherwise turn into an FP-register round trip.
        FAKE_VALUE(count);
        camera->m_ShakeCountW = static_cast<f32>(count);
        if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
            pouch::g_PouchData->cameraShake[0] = 0;
        }
    }
    as::Context::current()->done();
}

// Shakes the camera up and down for `frame` frames, with the strength going from `h0` to `h1`.
// 0x7100761070
static void ShakeH(f32 h0, f32 h1, f32 frame, s32 type, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        s32 count = static_cast<s32>(frame);
        camera->m_ShakeH0 = h0;
        u32 flags = camera->m_Flags;
        camera->m_ShakeH1 = h1;
        camera->m_ShakeTypeH = type;
        camera->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
        camera->m_ShakeFrameH = count;
        // FAKE: empty asm barrier; the game converts the stored integer back (scvtf from a w
        // register), which the optimiser would otherwise turn into an FP-register round trip.
        FAKE_VALUE(count);
        camera->m_ShakeCountH = static_cast<f32>(count);
        if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
            pouch::g_PouchData->cameraShake[0] = 0;
        }
    }
    as::Context::current()->done();
}

// Moves the eye to (x, y, z) and the at to (ax, ay, az) over `frame` frames with interpolation
// `type`, from where the view is now.
// 0x7100761260
static void SetMoveTo(f32 x, f32 y, f32 z, f32 ax, f32 ay, f32 az, f32 frame, s32 type, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    s32 frames = static_cast<s32>(frame);
    if (camera->m_PriLimit <= pri) {
        gfx::cam::View* view = GetView();
        f32 scale = wld::btl::ui::g_DispScale;
        camera->m_MoveToStartEye.set_x(view->m_Eye.GetX() / scale);
        camera->m_MoveToStartEye.set_y(GetView()->m_Eye.GetY() / scale);
        camera->m_MoveToStartEye.set_z(GetView()->m_Eye.GetZ() / scale);
        camera->m_MoveToEye = math::Vec3(x, y, z);
        camera->m_MoveToStartAt.set_x(GetView()->m_At.GetX() / scale);
        camera->m_MoveToStartAt.set_y(GetView()->m_At.GetY() / scale);
        camera->m_MoveToStartAt.set_z(GetView()->m_At.GetZ() / scale);
        camera->m_MoveToFrame = frames;
        camera->m_MoveToType = type;
        camera->m_MoveToCount = static_cast<f32>(frames);
        camera->m_MoveToAt = math::Vec3(ax, ay, az);
    }
    as::Context::current()->done();
}

// The eye, unscaled.
// 0x71007617f0
static void GetCameraPos(f32& x, f32& y, f32& z) {
    gfx::cam::View* view = GetView();
    math::Vec3 pos(view->m_Eye);
    x = pos.get_x() / wld::btl::ui::g_DispScale;
    y = pos.get_y() / wld::btl::ui::g_DispScale;
    z = pos.get_z() / wld::btl::ui::g_DispScale;
    as::Context::current()->done();
}

// The at, unscaled.
// 0x71007618f0
static void GetTargetPos(f32& x, f32& y, f32& z) {
    gfx::cam::View* view = GetView();
    math::Vec3 pos(view->m_At);
    x = pos.get_x() / wld::btl::ui::g_DispScale;
    y = pos.get_y() / wld::btl::ui::g_DispScale;
    z = pos.get_z() / wld::btl::ui::g_DispScale;
    as::Context::current()->done();
}

// Waits until the camera has stopped (its last step 0.2 or less); never ends on the first call.
// 0x7100761bb0
static void WaitMoveEnd() {
    if (as::Context::running()->isFirstCall()) {
        as::Context::running()->wait();
        return;
    }
    const math::Vec3& speed = g_BattleWork->m_Camera->m_MoveSpeed;
    f32 x = speed.get_x();
    f32 y = speed.get_y();
    f32 z = speed.get_z();
    f32 len = std::sqrt(x * x + y * y + z * z);
    bool stopped = !(len > 0.2f);
    as::Context* context = as::Context::current();
    if (stopped) {
        context->done();
        return;
    }
    context->wait();
}

// The direction the camera looks in; the same as GetCamDir.
// 0x7100761f20
static f32 GetcamDir() {
    as::Context::current()->done();
    return wld::GetCamDir();
}

// The direction the camera looks in.
// 0x7100761fd0
static f32 GetCamDir() {
    as::Context::current()->done();
    return wld::GetCamDir();
}

// Where the battle position (x, y, z) is on the screen, in the UI's units from the centre; zero
// when it is not in view.
// 0x7100762310
static math::Vec3 WorldToScreenPosition(f32& x, f32& y, f32& z) {
    math::Vec3 screen;
    math::Vec3 world(x, y, z);
    math::Vec3 pos = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)
                         ? math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f)
                         : math::Vec3();
    as::Context::current()->done();
    return pos;
}

static as::RegisterNamespace s_Namespace("btl::camera");
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_DEFAULT("btl::camera", "const as_s32 BTL_CAMERA_MODE_DEFAULT", &wld::btl::camera::BTL_CAMERA_MODE_DEFAULT);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_DEFAULT_ZOOM("btl::camera", "const as_s32 BTL_CAMERA_MODE_DEFAULT_ZOOM", &wld::btl::camera::BTL_CAMERA_MODE_DEFAULT_ZOOM);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_CUR_UPPER("btl::camera", "const as_s32 BTL_CAMERA_MODE_CUR_UPPER", &wld::btl::camera::BTL_CAMERA_MODE_CUR_UPPER);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_FREE("btl::camera", "const as_s32 BTL_CAMERA_MODE_FREE", &wld::btl::camera::BTL_CAMERA_MODE_FREE);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_FIX("btl::camera", "const as_s32 BTL_CAMERA_MODE_FIX", &wld::btl::camera::BTL_CAMERA_MODE_FIX);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_BUTAIURA("btl::camera", "const as_s32 BTL_CAMERA_MODE_BUTAIURA", &wld::btl::camera::BTL_CAMERA_MODE_BUTAIURA);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_BUTAIURA2("btl::camera", "const as_s32 BTL_CAMERA_MODE_BUTAIURA2", &wld::btl::camera::BTL_CAMERA_MODE_BUTAIURA2);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_AUDIENCE("btl::camera", "const as_s32 BTL_CAMERA_MODE_AUDIENCE", &wld::btl::camera::BTL_CAMERA_MODE_AUDIENCE);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_UNIT("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_UNIT", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_UNIT);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_2UNIT_MID("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_2UNIT_MID", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_2UNIT_MID);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_ZOOM_2UNIT_MID("btl::camera", "const as_s32 BTL_CAMERA_MODE_ZOOM_2UNIT_MID", &wld::btl::camera::BTL_CAMERA_MODE_ZOOM_2UNIT_MID);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_UNITPARTS("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_UNITPARTS", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_UNITPARTS);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_2UNITPARTS_MID("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_2UNITPARTS_MID", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_2UNITPARTS_MID);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_AUDIENCE("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_AUDIENCE", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_AUDIENCE);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_AUDIENCE_ZOOM("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_AUDIENCE_ZOOM", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_AUDIENCE_ZOOM);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_AUDIENCE_THROW("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_AUDIENCE_THROW", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_AUDIENCE_THROW);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_HOMING_UNIT_AUDUIENCE_MID("btl::camera", "const as_s32 BTL_CAMERA_MODE_HOMING_UNIT_AUDUIENCE_MID", &wld::btl::camera::BTL_CAMERA_MODE_HOMING_UNIT_AUDUIENCE_MID);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_ENCOUNTER_REGULAR("btl::camera", "const as_s32 BTL_CAMERA_MODE_ENCOUNTER_REGULAR", &wld::btl::camera::BTL_CAMERA_MODE_ENCOUNTER_REGULAR);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_ENCOUNTER_GOOD("btl::camera", "const as_s32 BTL_CAMERA_MODE_ENCOUNTER_GOOD", &wld::btl::camera::BTL_CAMERA_MODE_ENCOUNTER_GOOD);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_ENCOUNTER_BAD("btl::camera", "const as_s32 BTL_CAMERA_MODE_ENCOUNTER_BAD", &wld::btl::camera::BTL_CAMERA_MODE_ENCOUNTER_BAD);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_WIN("btl::camera", "const as_s32 BTL_CAMERA_MODE_WIN", &wld::btl::camera::BTL_CAMERA_MODE_WIN);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_WIN2("btl::camera", "const as_s32 BTL_CAMERA_MODE_WIN2", &wld::btl::camera::BTL_CAMERA_MODE_WIN2);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_LOSE("btl::camera", "const as_s32 BTL_CAMERA_MODE_LOSE", &wld::btl::camera::BTL_CAMERA_MODE_LOSE);
static as::RegisterGlobalProperty s_BTL_CAMERA_MODE_ESCAPE("btl::camera", "const as_s32 BTL_CAMERA_MODE_ESCAPE", &wld::btl::camera::BTL_CAMERA_MODE_ESCAPE);
static as::RegisterGlobalProperty s_BTLCAM_PRI_NORMAL("btl::camera", "const as_s32 BTLCAM_PRI_NORMAL", &wld::btl::camera::BTLCAM_PRI_NORMAL);
static as::RegisterGlobalProperty s_BTLCAM_PRI_EVENT("btl::camera", "const as_s32 BTLCAM_PRI_EVENT", &wld::btl::camera::BTLCAM_PRI_EVENT);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_HAMMER_ZOOM_F1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_HAMMER_ZOOM_F1", &wld::btl::camera::BATTLE_CAMERA_MARIO_HAMMER_ZOOM_F1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_HAMMER_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_HAMMER_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_MARIO_HAMMER_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_HAMMER_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_HAMMER_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_MARIO_HAMMER_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_HAMMER_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_HAMMER_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_MARIO_HAMMER_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_MARIO_QUAKE_HAMMER_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_MARIO_THROW_HAMMER_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_FIRE_HAMMER_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_FIRE_HAMMER_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_MARIO_FIRE_HAMMER_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_JUMP_ZOOM_F1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_JUMP_ZOOM_F1", &wld::btl::camera::BATTLE_CAMERA_MARIO_JUMP_ZOOM_F1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_JUMP_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_JUMP_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_MARIO_JUMP_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_JUMP_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_JUMP_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_MARIO_JUMP_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_MARIO_JUMP_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_MARIO_JUMP_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_MARIO_JUMP_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_JUMP_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_KURI_JUMP_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_KURI_JUMP_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_JUMP_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_KURI_JUMP_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_KURI_JUMP_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_JUMP_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_KURI_JUMP_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_KURI_JUMP_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_KISS_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_KURI_KISS_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_KURI_KISS_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_KISS_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_KURI_KISS_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_KURI_KISS_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_KURI_MONO_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_KURI_MONO_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_KURI_MONO_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_NOKO_KOURA_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_NOKO_KOURA_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_NOKO_KOURA_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_NOKO_KOURA_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_NOKO_KOURA_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_NOKO_KOURA_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_NOKO_KOURA_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_NOKO_KOURA_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_NOKO_KOURA_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_NOKO_GUARD_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_NOKO_GUARD_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_NOKO_GUARD_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_NOKO_GUARD_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_NOKO_GUARD_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_NOKO_GUARD_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CLOUDA_PRESS_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CLOUDA_PRESS_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CLOUDA_PRESS_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CLOUDA_BRESS_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CLOUDA_BRESS_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CLOUDA_BRESS_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CLOUDA_KISS_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CLOUDA_KISS_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CLOUDA_KISS_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_YOSHI_HIPDROP_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_YOSHI_NOMIKOMI_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_EGG_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_EGG_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_YOSHI_EGG_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_YOSHI_TAIGUN_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_YOSHI_TAIGUN_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_YOSHI_TAIGUN_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_VIVI_SHADOW_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_VIVI_SHADOW_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_VIVI_SHADOW_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_VIVI_SHADOW_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_VIVI_SHADOW_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_VIVI_SHADOW_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_VIVI_KONA_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_VIVI_KONA_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_VIVI_KONA_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_BOM_BOMB_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_BOM_BOMB_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_BOM_BOMB_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_BOM_BOMB_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_BOM_BOMB_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_BOM_BOMB_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_BOM_BIG_BOMB_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_BINTA_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_KISS_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_KISS_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_KISS_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_KISS_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_KISS_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_KISS_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_CHUCHU_ITEM_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_IMPACT_ZOOM("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_IMPACT_ZOOM", &wld::btl::camera::BATTLE_CAMERA_ENEMY_IMPACT_ZOOM);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_JUMP_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_JUMP_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_ENEMY_JUMP_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_JUMP_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_JUMP_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_ENEMY_JUMP_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_JUMP_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_JUMP_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_ENEMY_JUMP_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_JUMP_ZOOM_4("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_JUMP_ZOOM_4", &wld::btl::camera::BATTLE_CAMERA_ENEMY_JUMP_ZOOM_4);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_KOURA_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_KOURA_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_ENEMY_KOURA_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_KOURA_ZOOM_2("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_KOURA_ZOOM_2", &wld::btl::camera::BATTLE_CAMERA_ENEMY_KOURA_ZOOM_2);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_KOURA_ZOOM_3("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_KOURA_ZOOM_3", &wld::btl::camera::BATTLE_CAMERA_ENEMY_KOURA_ZOOM_3);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_CHARGE_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_CHARGE_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_ENEMY_CHARGE_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_SAMMON_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_SAMMON_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_ENEMY_SAMMON_ZOOM_1);
static as::RegisterGlobalProperty s_BATTLE_CAMERA_ENEMY_RECOVER_ZOOM_1("btl::camera", "as_s32 BATTLE_CAMERA_ENEMY_RECOVER_ZOOM_1", &wld::btl::camera::BATTLE_CAMERA_ENEMY_RECOVER_ZOOM_1);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_FASTEST("btl::camera", "as_s32 CAMERA_SPEEDLV_FASTEST", &wld::btl::camera::CAMERA_SPEEDLV_FASTEST);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_NORMAL("btl::camera", "as_s32 CAMERA_SPEEDLV_NORMAL", &wld::btl::camera::CAMERA_SPEEDLV_NORMAL);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_FAST("btl::camera", "as_s32 CAMERA_SPEEDLV_FAST", &wld::btl::camera::CAMERA_SPEEDLV_FAST);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_WARP("btl::camera", "as_s32 CAMERA_SPEEDLV_WARP", &wld::btl::camera::CAMERA_SPEEDLV_WARP);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_SLOW("btl::camera", "as_s32 CAMERA_SPEEDLV_SLOW", &wld::btl::camera::CAMERA_SPEEDLV_SLOW);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_SLOWEST("btl::camera", "as_s32 CAMERA_SPEEDLV_SLOWEST", &wld::btl::camera::CAMERA_SPEEDLV_SLOWEST);
static as::RegisterGlobalProperty s_CAMERA_SPEEDLV_VERYSLOW("btl::camera", "as_s32 CAMERA_SPEEDLV_VERYSLOW", &wld::btl::camera::CAMERA_SPEEDLV_VERYSLOW);
static as::RegisterGlobalFunction s_SetPriLimit("btl::camera", asFUNCTION(SetPriLimit), "void SetPriLimit(as_s32 prilimit)");
static as::RegisterGlobalFunction s_SetMode("btl::camera", asFUNCTION(SetMode), "void SetMode(int mode, int pri=0)");
static as::RegisterGlobalFunction s_SetHomingUnit("btl::camera", asFUNCTION(SetHomingUnit), "void SetHomingUnit(int target1, int target2, int pri=0)");
static as::RegisterGlobalFunction s_SetHomingUnitParts("btl::camera", asFUNCTION(SetHomingUnitParts), "void SetHomingUnitParts(int target1_1, int target1_2, int target2_1, int target2_2, int pri=0)");
static as::RegisterGlobalFunction s_SetHomingUnitAudience("btl::camera", asFUNCTION(SetHomingUnitAudience), "void SetHomingUnitAudience(int unit, int parts, int no, int pri=0)");
static as::RegisterGlobalFunction s_SetMoveSpeedLv("btl::camera", asFUNCTION(SetMoveSpeedLv), "void SetMoveSpeedLv(int lv, int pri=0)");
static as::RegisterGlobalFunction s_SetZoomSpeedLv("btl::camera", asFUNCTION(SetZoomSpeedLv), "void SetZoomSpeedLv(int lv, int pri=0)");
static as::RegisterGlobalFunction s_SetZoom("btl::camera", asFUNCTION(SetZoom), "void SetZoom(int zoom, int pri=0)");
static as::RegisterGlobalFunction s_AddZoom("btl::camera", asFUNCTION(AddZoom), "void AddZoom(int zoom, int pri=0)");
static as::RegisterGlobalFunction s_ShakeW("btl::camera", asFUNCTION(ShakeW), "void ShakeW(float w0, float w1, float frame, int type, int pri=0)");
static as::RegisterGlobalFunction s_ShakeH("btl::camera", asFUNCTION(ShakeH), "void ShakeH(float h0, float h1, float frame, int type, int pri=0)");
static as::RegisterGlobalFunction s_NoShake("btl::camera", asFUNCTION(NoShake), "void NoShake(int pri=0)");
static as::RegisterGlobalFunction s_SetMoveTo("btl::camera", asFUNCTION(SetMoveTo), "void SetMoveTo(float x, float y, float z, float ax, float ay, float az, float frame, int type, int pri=0)");
static as::RegisterGlobalFunction s_NoMoveYOnOff("btl::camera", asFUNCTION(NoMoveYOnOff), "void NoMoveYOnOff(bool onoff, as_s32 pri=0)");
static as::RegisterGlobalFunction s_NoMoveXOnOff("btl::camera", asFUNCTION(NoMoveXOnOff), "void NoMoveXOnOff(bool onoff, as_s32 pri=0)");
static as::RegisterGlobalFunction s_NoMoveZOnOff("btl::camera", asFUNCTION(NoMoveZOnOff), "void NoMoveZOnOff(bool onoff, as_s32 pri=0)");
static as::RegisterGlobalFunction s_SetPosOffset("btl::camera", asFUNCTION(SetPosOffset), "void SetPosOffset(float x, float y, float z, int pri=0)");
static as::RegisterGlobalFunction s_GetCameraPos("btl::camera", asFUNCTION(GetCameraPos), "void GetCameraPos(float& x, float& y, float& z)");
static as::RegisterGlobalFunction s_GetTargetPos("btl::camera", asFUNCTION(GetTargetPos), "void GetTargetPos(float& x, float& y, float& z)");
static as::RegisterGlobalFunction s_SetCameraOffset("btl::camera", asFUNCTION(SetCameraOffset), "void SetCameraOffset(float x, float y, float z, int pri=0)");
static as::RegisterGlobalFunction s_SetTargetOffset("btl::camera", asFUNCTION(SetTargetOffset), "void SetTargetOffset(float x, float y, float z, int pri=0)");
static as::RegisterGlobalFunction s_WaitMoveEnd("btl::camera", asFUNCTION(WaitMoveEnd), "void WaitMoveEnd()");
static as::RegisterGlobalFunction s_OffPosOffsetManual("btl::camera", asFUNCTION(OffPosOffsetManual), "void OffPosOffsetManual(int pri=0)");
static as::RegisterGlobalFunction s_EnableLimit("btl::camera", asFUNCTION(EnableLimit), "void EnableLimit(int pri=0)");
static as::RegisterGlobalFunction s_GetcamDir("btl::camera", asFUNCTION(GetcamDir), "float GetcamDir()");
static as::RegisterGlobalFunction s_GetCamDir("btl::camera", asFUNCTION(GetCamDir), "float GetCamDir()");
static as::RegisterGlobalFunction s_SetViewR("btl::camera", asFUNCTION(SetViewR), "void SetViewR(as_f32 rot)");
static as::RegisterGlobalFunction s_SetDirectListener("btl::camera", asFUNCTION(SetDirectListener), "void SetDirectListener(bool v)");
static as::RegisterGlobalFunction s_SetDirectListenerPos("btl::camera", asFUNCTION(SetDirectListenerPos), "void SetDirectListenerPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_WorldToScreenPosition("btl::camera", asFUNCTION(WorldToScreenPosition), "math::Vec3 WorldToScreenPosition(as_f32& x, as_f32& y, as_f32& z)");
