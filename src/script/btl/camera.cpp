// The script namespace `btl::camera`: natives that send requests to the battle camera
// (wld::btl::BattleCamera).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera/constants.h"

using namespace wld::btl;

static void SetPriLimit(s32 prilimit) {
    g_BattleWork->m_Camera->m_PriLimit = prilimit;
    as::Context::current()->done();
}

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

static void SetMoveSpeedLv(s32 lv, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        lv = (lv >= 0 && lv < 10) ? lv : 1;
        camera->m_MoveSpeedLv = lv;
        camera->m_ZoomSpeedLv = lv;
    }
    as::Context::current()->done();
}

static void SetZoomSpeedLv(s32 lv, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_ZoomSpeedLv = (lv >= 0 && lv < 10) ? lv : 1;
    }
    as::Context::current()->done();
}

static void SetZoom(s32 zoom, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Zoom = zoom;
    }
    as::Context::current()->done();
}

static void AddZoom(s32 zoom, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Zoom += zoom;
    }
    as::Context::current()->done();
}

static void NoShake(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags &= ~(CAMERA_FLAG_SHAKE_W | CAMERA_FLAG_SHAKE_H);
    }
    as::Context::current()->done();
}

static void NoMoveYOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_Y) | (onoff ? CAMERA_FLAG_NO_MOVE_Y : 0);
    }
    as::Context::current()->done();
}

static void NoMoveXOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_X) | (onoff ? CAMERA_FLAG_NO_MOVE_X : 0);
    }
    as::Context::current()->done();
}

static void NoMoveZOnOff(bool onoff, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags = (camera->m_Flags & ~CAMERA_FLAG_NO_MOVE_Z) | (onoff ? CAMERA_FLAG_NO_MOVE_Z : 0);
    }
    as::Context::current()->done();
}

static void SetPosOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags |= CAMERA_FLAG_POS_OFFSET;
        camera->m_PosOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void SetCameraOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_CameraOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void SetTargetOffset(f32 x, f32 y, f32 z, s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_TargetOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void OffPosOffsetManual(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Flags &= ~CAMERA_FLAG_POS_OFFSET;
        camera->m_PosOffset = math::Vec3();
    }
    as::Context::current()->done();
}

static void EnableLimit(s32 pri) {
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit <= pri) {
        camera->m_Limit = true;
    }
    as::Context::current()->done();
}

static void SetViewR(f32 rot) {
    g_BattleWork->m_Camera->m_ViewR = rot;
    as::Context::current()->done();
}

static void SetDirectListener(bool v) {
    g_BattleWork->m_Camera->m_DirectListener = v;
    as::Context::current()->done();
}

static void SetDirectListenerPos(const math::Vec3& pos) {
    g_BattleWork->m_Camera->m_DirectListenerPos = pos;
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void SetHomingUnit(s32, s32, s32);
__attribute__((visibility("hidden"))) void SetHomingUnitParts(s32, s32, s32, s32, s32);
__attribute__((visibility("hidden"))) void SetHomingUnitAudience(s32, s32, s32, s32);
__attribute__((visibility("hidden"))) void ShakeW(f32, f32, f32, s32, s32);
__attribute__((visibility("hidden"))) void ShakeH(f32, f32, f32, s32, s32);
__attribute__((visibility("hidden"))) void SetMoveTo(f32, f32, f32, f32, f32, f32, f32, s32, s32);
__attribute__((visibility("hidden"))) void GetCameraPos(f32&, f32&, f32&);
__attribute__((visibility("hidden"))) void GetTargetPos(f32&, f32&, f32&);
__attribute__((visibility("hidden"))) void WaitMoveEnd();
__attribute__((visibility("hidden"))) f32 GetcamDir();
__attribute__((visibility("hidden"))) f32 GetCamDir();
__attribute__((visibility("hidden"))) math::Vec3 WorldToScreenPosition(f32&, f32&, f32&);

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
