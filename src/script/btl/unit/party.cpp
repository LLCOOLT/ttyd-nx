// The script namespace `btl::unit::party`: natives for the partners' battle units (Goombella's
// Tattle and hustle, Yoshi's wobbling jump, Vivian's hiding, Bobbery's fake explosion and
// Ms. Mowz's monochrome).

#include <cmath>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/script_targets.h"
#include "pouch/pouch.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/party/party.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace unit {
// Defined in src/wld/btl/unit/btlunit.cpp (inlined at the link).
void RunUnitOwnEvent(BTLUNIT* unit, const char* event, const char* func);
}  // namespace unit
}  // namespace btl
}  // namespace wld

using namespace wld::btl;
using namespace wld::btl::unit;
using namespace wld::btl::unit::party;

// The tattle message of the unit `unit_id`; the part is not used.
// 0x71007eeb70
static as::string btlevtcmd_get_monosiri_msg_no(s32 unit_id, s32 parts_id) {
    u32 id = BattleTransID(as::Context::current(), unit_id);
    as::Context::current()->done();
    return ChristineGetTattle(id, parts_id);
}

// Marks the unit's kind as tattled in the tattle log.
// 0x71007eec80
static void _monosiri_flag_on(s32 unit_id) {
    u32 id = BattleTransID(as::Context::current(), unit_id);
    ChristineSetTattleFlag(id);
    as::Context::current()->done();
}

// Goombella tattles the unit `targetId`; the part is handed on, but the step does not read it.
// 0x71007eee00
static void _dictionary(s32 targetId, s32 targetPartsId) {
    as::Context* context = as::Context::running();
    u32 self = context->m_BattleUnitId;
    ChristineDictionary(self, BattleTransID(context, targetId), targetPartsId);
    as::Context::current()->done();
}

// Goombella's kiss: the unit may move once more this turn, or, if it still has a move, it gets
// the hustle status for its next turn.
// 0x71007eef20
static void _set_hustle(s32 unit_id) {
    s32 id = BattleTransID(as::Context::current(), unit_id);
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    if (unit != nullptr) {
        if (unit->m_MoveCount <= 0) {
            unit->m_MultiItemState = 0;
            unit->m_MoveCount++;
            unit->m_MoveColorLvTarget = 255.0f;
            if (unit->m_ThisTurnMaxMoveCount <= 0) {
                unit->m_ThisTurnMaxMoveCount = 1;
                if (unit->checkStatus(STATUS_SLOW)) {
                    unit->m_Token |= UNITTOKEN_HASTLE_ACT;
                }
            }
        } else {
            unit->m_StatusFlags |= STATUSFLAG_HUSTLE;
        }
    }
    as::Context::current()->done();
}

// Works out the speed and the time of Yoshi's wobbling jump to a point.
// 0x71007ef0c0
static void btl_yoshi_yoroyoro_jump_calc_param(s32 id, f32 ex, f32 ey, f32 ez, f32& speed_reg,
                                               f32& move_count_reg) {
    u32 unit = BattleTransID(as::Context::current(), id);
    s32 result = YoshiYoroyoroJumpCalcParam(unit, ex, ey, ez, &speed_reg, &move_count_reg);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Moves Yoshi in his wobbling jump to a point and waits until he is there.
// 0x71007ef230
static void btl_yoshi_yoroyoro_jump_move(s32 id, f32 ex, f32 ey, f32 ez, f32 spd, f32 move_count) {
    u32 unit = BattleTransID(as::Context::current(), id);
    s32 result =
        YoshiYoroyoroJumpMove(as::Context::running()->isFirstCall(), unit, ex, ey, ez, spd, move_count);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Ends Vivian's hiding in the shadows.
// 0x71007ef3f0
static void vivian_hide_end() {
    VivianHideEnd();
    as::Context::current()->done();
}

// Lets Vivian hide in the shadows.
// 0x71007ef4b0
static void vivian_hide_start() {
    VivianHideStart();
    as::Context::current()->done();
}

// Moves Bobbery along his shot at the given angle and power, and waits until it is over. The
// reference parameters get his position and speed.
// 0x71007ef570
static void _shot_move(s32 id, s32 angle, s32 power, f32& x, f32& y, f32& z, f32& spd) {
    u32 unit = BattleTransID(as::Context::current(), id);
    s32 result = ShotMove(as::Context::running()->isFirstCall(), unit, angle, power, &x, &y, &z, &spd);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Bobbery's bomb-shaped decoy goes off: its fake explosion event runs on it.
// 0x71007ef730
static void _bomzou_explosion(s32 bomzou_id) {
    s32 index = BattleTransID(as::Context::current(), bomzou_id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    if (unit != nullptr) {
        RunUnitOwnEvent(unit, "bomzou_fake_explosion", "fake_explosition_evt");
    }
    as::Context::current()->done();
}

// Takes the picture that Ms. Mowz's monochrome effect uses.
// 0x71007ef8b0
static void mono_capture_event() {
    ChuchurinaMonoCaptureEvent(as::Context::running()->m_BattleUnitId);
    as::Context::current()->done();
}

// The event filter's first layer draws the scene in monochrome at the current strength; never
// ends.
// 0x71007ef9a0
static void mono_main() {
    as::Context::current();
    gfx::EventFilter::Layer& layer = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    f32 strength = std::min(std::max(chuchurina_mono_alpha / 255.0f, 0.0f), 1.0f);
    layer.m_FillTypeChanged = layer.m_FillType != gfx::EventFilter::FILL_MONO;
    layer.m_FillType = gfx::EventFilter::FILL_MONO;
    layer.m_FillStrength = strength;
    as::Context::running()->wait();
}

// The monochrome fades in on the field clock (10 a frame, from 0 on the first call), until it is
// full.
// 0x71007efa90
static void mono_on() {
    f32 alpha = 0.0f;
    if (!as::Context::running()->isFirstCall()) {
        alpha = chuchurina_mono_alpha;
    }
    alpha += pouch::g_PouchData->fieldTimeStep * 10.0f;
    chuchurina_mono_alpha = alpha > 255.0f ? 255.0f : alpha;
    as::Context* context = as::Context::current();
    if (alpha > 255.0f) {
        context->done();
        return;
    }
    context->wait();
}

// Ends Ms. Mowz's monochrome effect and waits until it is gone.
// 0x71007efc00
static void mono_off() {
    s32 result = ChuchurinaMonoOff(as::Context::running()->m_BattleUnitId);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

static as::RegisterNamespace s_Namespace("btl::unit::party");
static as::RegisterGlobalFunction s_btlevtcmd_get_monosiri_msg_no("btl::unit::party", asFUNCTION(btlevtcmd_get_monosiri_msg_no), "string btlevtcmd_get_monosiri_msg_no(as_s32 unit_id, as_s32 parts_id)");
static as::RegisterGlobalFunction s__monosiri_flag_on("btl::unit::party", asFUNCTION(_monosiri_flag_on), "void _monosiri_flag_on(as_s32 unit_id)");
static as::RegisterGlobalFunction s__dictionary("btl::unit::party", asFUNCTION(_dictionary), "void _dictionary(as_s32 targetId, as_s32 targetPartsId)");
static as::RegisterGlobalFunction s__set_hustle("btl::unit::party", asFUNCTION(_set_hustle), "void _set_hustle(as_s32 id)");
static as::RegisterGlobalFunction s_btl_yoshi_yoroyoro_jump_calc_param("btl::unit::party", asFUNCTION(btl_yoshi_yoroyoro_jump_calc_param), "void btl_yoshi_yoroyoro_jump_calc_param(as_s32 id, as_f32 ex, as_f32 ey, as_f32 ez, as_f32& speed_reg, as_f32& move_count_reg)");
static as::RegisterGlobalFunction s_btl_yoshi_yoroyoro_jump_move("btl::unit::party", asFUNCTION(btl_yoshi_yoroyoro_jump_move), "void btl_yoshi_yoroyoro_jump_move(as_s32 id, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 spd, as_f32 move_count)");
static as::RegisterGlobalFunction s_vivian_hide_end("btl::unit::party", asFUNCTION(vivian_hide_end), "void vivian_hide_end()");
static as::RegisterGlobalFunction s_vivian_hide_start("btl::unit::party", asFUNCTION(vivian_hide_start), "void vivian_hide_start()");
static as::RegisterGlobalFunction s__shot_move("btl::unit::party", asFUNCTION(_shot_move), "void _shot_move(as_s32 id, as_s32 angle, as_s32 power, as_f32& x, as_f32& y, as_f32& z, as_f32& spd)");
static as::RegisterGlobalFunction s__bomzou_explosion("btl::unit::party", asFUNCTION(_bomzou_explosion), "void _bomzou_explosion(as_s32 bomzou_id)");
static as::RegisterGlobalFunction s_mono_capture_event("btl::unit::party", asFUNCTION(mono_capture_event), "void mono_capture_event()");
static as::RegisterGlobalFunction s_mono_main("btl::unit::party", asFUNCTION(mono_main), "void mono_main()");
static as::RegisterGlobalFunction s_mono_on("btl::unit::party", asFUNCTION(mono_on), "void mono_on()");
static as::RegisterGlobalFunction s_mono_off("btl::unit::party", asFUNCTION(mono_off), "void mono_off()");
