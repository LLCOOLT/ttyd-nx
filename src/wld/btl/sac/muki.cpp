// The Muki (Power Lift) special move: the GameCube release's sac_muki.c.

#include <stdlib.h>
#include <string.h>
#include <random>

#include "as/variable.h"
#include "math/interp.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_muki.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/system.h"

namespace wld {

namespace chr {
// FAKE: always false, seen only at link time (src/wld/chr/script_func.cpp).
bool IsAlbedoPrelinkGuard();
}  // namespace chr

namespace btl {
namespace ui {

template <>
UIMuki* Manager::getUI<UIMuki>() {
    return DynamicCast<UIMuki>(m_UIs[UI_INDEX_MUKI].get());
}

}  // namespace ui

namespace sac {

namespace {

/** Moves the shown value of a gauge a tenth of the way towards the real one, at least 0.1 a frame. */
inline void StepMukiDisp(f32& disp, f32 target) {
    f32 diff = target - disp;
    if (diff != 0.0f) {
        bool snap = false;
        if (diff > 0.0f) {
            f32 step = diff * 0.1f;
            if (step < 0.1f) {
                step = 0.1f;
            }
            disp += step * pouch::g_PouchData->fieldTimeStep;
            if (target - disp < 0.0f) {
                snap = true;
            }
        } else {
            f32 step = diff * 0.1f;
            if (step > -0.1f) {
                step = 0.1f;
            } else {
                step = -diff * 0.1f;
            }
            disp -= step * pouch::g_PouchData->fieldTimeStep;
            if (target - disp > 0.0f) {
                snap = true;
            }
        }
        if (snap) {
            disp = target;
        }
    }
}

/**
 * The course of the game: the squares of the grid appear, the gauges slide in, arrows and mushrooms
 * come up until the time or the arrows run out, then everything closes and the rating for the
 * levels earned is shown.
 */
void MukiBase() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->findBodyParts();
    if (ac->m_MukiPowBlink > 0.0f) {
        ac->m_MukiPowBlink -= pouch::g_PouchData->fieldTimeStep;
    }
    if (ac->m_MukiDefBlink > 0.0f) {
        ac->m_MukiDefBlink -= pouch::g_PouchData->fieldTimeStep;
    }

    switch (ac->m_MukiStep) {
    case SAC_MUKI_STEP_START:
        ac->m_MukiStep = SAC_MUKI_STEP_SQUARES_IN;
        ac->m_MukiPow = 0.0f;
        ac->m_MukiPowDisp = 0.0f;
        ac->m_MukiBaseY = 90.0f;
        ac->m_MukiDef = 0.0f;
        ac->m_MukiDefDisp = 0.0f;
        ac->m_MukiBaseX = -400.0f;
        ac->m_MukiTimeLeft = GetParam("SAC_MUKI_PLAY_TIME") - pouch::g_PouchData->fieldTimeStep;
        ac->m_MukiNoPoisonCount = 0;
        for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
            ac->m_MukiHits[i].m_State = SAC_MUKI_SQUARE_IN_START;
        }
        ac->m_MukiPowerLeft = static_cast<s32>(GetParam("SAC_MUKI_POWER_APPEAR_MAX"));
        ac->m_MukiDefenseLeft = static_cast<s32>(GetParam("SAC_MUKI_DEFFENCE_APPEAR_MAX"));
        ac->m_MukiPoisonLeft = static_cast<s32>(GetParam("SAC_MUKI_DOKU_KINOKO_APPEAR_MAX"));
        g_BattleWork->m_UIManager->getUI<ui::UIMuki>()->start();
        // fall through
    case SAC_MUKI_STEP_SQUARES_IN:
        if (ac->m_MukiHits[0].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[1].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[2].m_State == SAC_MUKI_SQUARE_EMPTY &&
            ac->m_MukiHits[3].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[4].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[5].m_State == SAC_MUKI_SQUARE_EMPTY &&
            ac->m_MukiHits[6].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[7].m_State == SAC_MUKI_SQUARE_EMPTY && ac->m_MukiHits[8].m_State == SAC_MUKI_SQUARE_EMPTY) {
            ac->m_MukiStep = SAC_MUKI_STEP_GAUGES_IN;
            ac->m_MukiTimer = 0.0f;
        }
        break;
    case SAC_MUKI_STEP_GAUGES_IN:
        ac->m_MukiTimer += pouch::g_PouchData->fieldTimeStep;
        ac->m_MukiBaseX = IntplValue(-400.0f, -120.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_MukiTimer), 30, false);
        if (static_cast<s32>(ac->m_MukiTimer) >= 30) {
            ac->m_MukiStep = SAC_MUKI_STEP_PLAY;
            ac->m_MukiTimer = 0.0f;
            ac->m_MukiCursorStep = SAC_MUKI_CURSOR_START;
            s32 oneRate = static_cast<s32>(GetParam("SAC_MUKI_ONE_APPEAR_RATE"));
            f32 twoRate = GetParam("SAC_MUKI_TWO_APPEAR_RATE");
            s32 r = std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine);
            s32 count = 2;
            if (r >= oneRate + static_cast<s32>(twoRate)) {
                count = 3;
            }
            if (r < oneRate) {
                count = 1;
            }
            s32 n = 0;
            while (true) {
                s32 idx = std::uniform_int_distribution<s32>(0, 8)(math::g_RandomEngine);
                if (ac->m_MukiHits[idx].m_State != SAC_MUKI_SQUARE_FIRST_REST) {
                    n++;
                    ac->m_MukiHits[idx].m_State = SAC_MUKI_SQUARE_FIRST_REST;
                    if (n == count) {
                        break;
                    }
                }
            }
            for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
                if (ac->m_MukiHits[i].m_State != SAC_MUKI_SQUARE_FIRST_REST) {
                    ac->m_MukiHits[i].m_State = SAC_MUKI_SQUARE_REST;
                }
            }
        }
        break;
    case SAC_MUKI_STEP_PLAY: {
        if (ac->m_MukiFlags & SAC_MUKI_FLAG_WEAK) {
            f32 prev = ac->m_MukiPoisonTimer;
            ac->m_MukiPoisonTimer += pouch::g_PouchData->fieldTimeStep;
            if (static_cast<s32>(prev) < 30 && static_cast<s32>(ac->m_MukiPoisonTimer) >= 30) {
                unit::ChangePose(body, "M_X_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
            }
        }
        s32 readyCount = 0;
        for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
            if (ac->m_MukiHits[i].m_State == SAC_MUKI_SQUARE_EMPTY) {
                readyCount++;
            }
        }
        if (readyCount != 0) {
            s32 pick = std::uniform_int_distribution<s32>(0, readyCount - 1)(math::g_RandomEngine);
            s32 cur = 0;
            for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
                if (ac->m_MukiHits[i].m_State == SAC_MUKI_SQUARE_EMPTY) {
                    if (pick <= cur) {
                        ac->m_MukiHits[i].m_State = SAC_MUKI_SQUARE_ICON;
                        break;
                    }
                    cur++;
                }
            }
        }
        ac->m_MukiTimeLeft -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_MukiTimeLeft) <= 0 ||
            ac->m_MukiPowerLeft + ac->m_MukiDefenseLeft * 2 + ac->m_MukiPoisonLeft <= 0) {
            ac->m_MukiStep = SAC_MUKI_STEP_SQUARES_OUT;
            ac->m_MukiTimer = 0.0f;
            ac->m_MukiCursorStep = SAC_MUKI_CURSOR_END;
            unit::ChangePose(body, "M_S_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
            for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
                ac->m_MukiHits[i].m_State = SAC_MUKI_SQUARE_OUT_START;
                ac->m_MukiPanels[i].m_State = SAC_MUKI_PANEL_FADE;
            }
            g_BattleWork->m_UIManager->getUI<ui::UIMuki>()->end();
            s32 total = static_cast<s32>(ac->m_MukiPow + ac->m_MukiDef);
            if (total > 0) {
                s32 nice = 6;
                if (static_cast<u32>(total - 1) < 4) {
                    nice = total + 1;
                }
                unit::RunEvent("nice_event_pow", "sac_nice_event_pow", 0).getLW_Var(0).setInt(nice);
            }
        }
        break;
    }
    case SAC_MUKI_STEP_SQUARES_OUT:
        if (ac->m_MukiHits[0].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[1].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[2].m_State == SAC_MUKI_SQUARE_GONE &&
            ac->m_MukiHits[3].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[4].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[5].m_State == SAC_MUKI_SQUARE_GONE &&
            ac->m_MukiHits[6].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[7].m_State == SAC_MUKI_SQUARE_GONE && ac->m_MukiHits[8].m_State == SAC_MUKI_SQUARE_GONE) {
            ui::UIMuki* ui = g_BattleWork->m_UIManager->getUI<ui::UIMuki>();
            ui->m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_Out", 1, 0, 0.0f);
            ui->m_State = ui::MUKI_STATE_CLOSING;
            ac->m_MukiStep = SAC_MUKI_STEP_GAUGES_OUT;
            ac->m_MukiTimer = 0.0f;
        }
        break;
    case SAC_MUKI_STEP_GAUGES_OUT:
        ac->m_MukiTimer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_MukiTimer) >= 30) {
            ac->m_MukiStep = SAC_MUKI_STEP_END;
            ac->m_MukiTimer = 0.0f;
        }
        break;
    }

    StepMukiDisp(ac->m_MukiPowDisp, ac->m_MukiPow);
    StepMukiDisp(ac->m_MukiDefDisp, ac->m_MukiDef);
}

/**
 * The cursor on the grid of nine squares. The stick moves it (slower after a poison mushroom) and A
 * hits what is in its square: a red arrow raises attack, a blue one defense, and a poison mushroom
 * weakens Mario for a while.
 */
void MukiCursor() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->findBodyParts();

    switch (ac->m_MukiCursorStep) {
    case SAC_MUKI_CURSOR_START:
        if (ac->m_MukiHits[4].m_State < SAC_MUKI_SQUARE_FIRST_REST) {
            break;
        }
        ac->m_MukiCursorStep = SAC_MUKI_CURSOR_READY;
        ac->m_MukiCursorTimer = 0.0f;
        ac->m_MukiCursorHit = 4;
        ac->m_MukiCursor.m_Pos = ac->m_MukiHits[4].m_Pos;
        ac->m_MukiCursor.m_Scale = math::Vec3(0.5f, 0.5f, 1.0f);
        ac->m_MukiCursor.m_Pos.set_z(ac->m_MukiCursor.m_Pos.get_z() + 5.0f);
        ac->m_MukiCursorPressed = false;
        // fall through
    case SAC_MUKI_CURSOR_READY:
        ac->m_MukiCursorColor = 0xffffffff;
        if (GetParam("SAC_MUKI_DOKU_KINOKO_TIME") <= static_cast<f32>(static_cast<s32>(ac->m_MukiPoisonTimer))) {
            unit::ChangePose(body, "M_I_Y", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
            ac->m_MukiPoisonTimer = 0.0f;
            ac->m_MukiFlags &= ~SAC_MUKI_FLAG_WEAK;
        }
        if ((g_BtlPads[0].m_Trigger[0] & BTLPAD_A) || ac->m_MukiCursorPressed) {
            ac->m_MukiCursorStep = SAC_MUKI_CURSOR_PRESS;
            ac->m_MukiCursorPressed = false;
            SacMukiPanel* panel = ac->m_MukiHits[ac->m_MukiCursorHit].m_Panel;
            if (panel != nullptr) {
                panel->m_State = SAC_MUKI_PANEL_HIT;
                effect::Entry(g_BattleWork->m_EffectManager, "hit", "Eff_CMN_BTL_Hit_Hanyou_2D", panel->m_Pos, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                s32 kind = panel->m_Kind;
                if (kind == SAC_MUKI_KIND_POWER) {
                    f32 oldVal = ac->m_MukiPow;
                    ac->m_MukiPowerLeft--;
                    f32 newVal = GetParam("SAC_MUKI_POWER_UP_VALUE") + ac->m_MukiPow;
                    if (newVal > 9.0f) {
                        newVal = 9.0f;
                    }
                    ac->m_MukiPow = newVal;
                    if (oldVal != newVal) {
                        switch (static_cast<s32>(newVal * 4.0f) % 4) {
                        case 0:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Red_Lv4", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 1:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Red_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 2:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Red_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 3:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Red_Lv3", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        }
                    }
                    if (static_cast<s32>(ac->m_MukiPow) <= static_cast<s32>(oldVal)) {
                        break;
                    }
                    ac->m_MukiPowBlink = 60.0f;
                } else if (kind == SAC_MUKI_KIND_DEFENSE) {
                    f32 oldVal = ac->m_MukiDef;
                    ac->m_MukiDefenseLeft--;
                    f32 newVal = GetParam("SAC_MUKI_DEFENSE_UP_VALUE") + ac->m_MukiDef;
                    if (newVal > 9.0f) {
                        newVal = 9.0f;
                    }
                    ac->m_MukiDef = newVal;
                    if (oldVal != newVal) {
                        switch (static_cast<s32>(newVal * 4.0f) % 4) {
                        case 0:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Blue_Lv4", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 1:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Blue_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 2:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Blue_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        case 3:
                            snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_Blue_Lv3", snd::Fade(0.0f), 0.0f, 1.0f);
                            break;
                        }
                    }
                    if (static_cast<s32>(ac->m_MukiDef) <= static_cast<s32>(oldVal)) {
                        break;
                    }
                    ac->m_MukiDefBlink = 60.0f;
                } else if (kind == SAC_MUKI_KIND_POISON) {
                    unit::ChangePose(body, "M_D_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
                    ac->m_MukiPoisonTimer = 0.0f;
                    ac->m_MukiFlags |= SAC_MUKI_FLAG_WEAK;
                    effect::Entry(g_BattleWork->m_EffectManager, "poison_genki", "Eff_CMN_BTL_Genki_Poison_2D",
                                  panel->m_Pos, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                    snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Poison", snd::Fade(0.0f), 0.0f, 1.0f);
                    ac->m_AttackAC = ac::ACATTACK_SAC_MUKI_BODY;
                    ac->m_ResultAC = ac::ACRESULT_MISS;
                    break;
                } else {
                    break;
                }
                snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Hit", snd::Fade(0.0f), 0.0f, 1.0f);
                ac->m_AttackAC = ac::ACATTACK_SAC_MUKI_BODY;
                ac->m_ResultAC = ac::ACRESULT_SUCCESS;
            } else {
                snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Miss", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            break;
        }
        if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_RIGHT | BTLPAD_PAD_RIGHT)) {
            if (ac->m_MukiCursorHit % 3 != 2) {
                ac->m_MukiCursorHit++;
                ac->m_MukiCursorStep = SAC_MUKI_CURSOR_MOVE_START;
            }
        } else if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_LEFT | BTLPAD_PAD_LEFT)) {
            if (ac->m_MukiCursorHit % 3 != 0) {
                ac->m_MukiCursorHit--;
                ac->m_MukiCursorStep = SAC_MUKI_CURSOR_MOVE_START;
            }
        } else if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_UP | BTLPAD_PAD_UP)) {
            if (ac->m_MukiCursorHit / 3 != 0) {
                ac->m_MukiCursorHit -= 3;
                ac->m_MukiCursorStep = SAC_MUKI_CURSOR_MOVE_START;
            }
        } else if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_DOWN | BTLPAD_PAD_DOWN)) {
            if (ac->m_MukiCursorHit / 3 != 2) {
                ac->m_MukiCursorHit += 3;
                ac->m_MukiCursorStep = SAC_MUKI_CURSOR_MOVE_START;
            }
        }
        break;
    case SAC_MUKI_CURSOR_PRESS:
        ac->m_MukiCursorColor = 0xff0000ff;
        ac->m_MukiCursorStep = SAC_MUKI_CURSOR_READY;
        ac->m_MukiCursorTimer = 0.0f;
        break;
    case SAC_MUKI_CURSOR_PRESS_WAIT:
        ac->m_MukiCursorColor = 0xff0000ff;
        ac->m_MukiCursorTimer += 1.0f;
        if (ac->m_MukiCursorTimer >= 1.0f) {
            ac->m_MukiCursorStep = SAC_MUKI_CURSOR_READY;
            ac->m_MukiCursorTimer = 0.0f;
        }
        break;
    }

    switch (ac->m_MukiCursorStep) {
    case SAC_MUKI_CURSOR_MOVE_START:
        ac->m_MukiCursorStep = SAC_MUKI_CURSOR_MOVE;
        ac->m_MukiCursorTimer = 0.0f;
        ac->m_MukiCursor.m_Start = ac->m_MukiCursor.m_Pos;
        ac->m_MukiCursor.m_End = ac->m_MukiHits[ac->m_MukiCursorHit].m_Pos;
        snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        // fall through
    case SAC_MUKI_CURSOR_MOVE: {
        ac->m_MukiCursorTimer += pouch::g_PouchData->fieldTimeStep;
        ac->m_MukiCursorColor = 0xffff0000;
        s32 decelType = static_cast<s32>(GetParam("SAC_MUKI_CURSOR_MOVE_DECEL_TYPE"));
        f32 moveFrame;
        if (!(ac->m_MukiFlags & SAC_MUKI_FLAG_WEAK)) {
            moveFrame = GetParam("SAC_MUKI_NORMAL_CURSOR_MOVE_FRAME");
            if (ac->m_MukiCursorTimer > moveFrame) {
                ac->m_MukiCursorTimer = moveFrame;
            }
        } else {
            moveFrame = GetParam("SAC_MUKI_DOKU_CURSOR_MOVE_FRAME");
            if (ac->m_MukiCursorTimer > moveFrame) {
                ac->m_MukiCursorTimer = moveFrame;
            }
        }
        s32 type = decelType + math::MOVE_TYPE_DECEL;
        ac->m_MukiCursor.m_Pos.set_x(IntplValue(ac->m_MukiCursor.m_Start.get_x(), ac->m_MukiCursor.m_End.get_x(),
                                                type, static_cast<s32>(ac->m_MukiCursorTimer), static_cast<s32>(moveFrame), false));
        ac->m_MukiCursor.m_Pos.set_y(IntplValue(ac->m_MukiCursor.m_Start.get_y(), ac->m_MukiCursor.m_End.get_y(),
                                                type, static_cast<s32>(ac->m_MukiCursorTimer), static_cast<s32>(moveFrame), false));
        if (static_cast<f32>(static_cast<s32>(ac->m_MukiCursorTimer)) >= moveFrame) {
            ac->m_MukiCursorStep = SAC_MUKI_CURSOR_READY;
        }
        f32 inputFrame = moveFrame - GetParam("SAC_MUKI_CURSOR_MOVE_INPUT_FRAME");
        if (ac->m_MukiCursorTimer >= inputFrame && (g_BtlPads[0].m_Trigger[0] & BTLPAD_A)) {
            ac->m_MukiCursorPressed = true;
        }
        break;
    }
    }
}

/**
 * A frame of the nine squares: each grows in after a random delay, now and then shows an arrow or a
 * mushroom, rests after it, and shrinks away at the end.
 */
void MukiPoint() {
    for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++) {
        ACWork::MukiHit& hit = g_BattleWork->m_AC->m_MukiHits[i];
        switch (hit.m_State) {
        case SAC_MUKI_SQUARE_IN_START: {
            hit.m_State = SAC_MUKI_SQUARE_IN;
            s32 frame = 30 + std::uniform_int_distribution<s32>(0, 29)(math::g_RandomEngine);
            hit.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            hit.m_Panel = nullptr;
            hit.m_Scale = math::Vec3(0.0f, 0.0f, 1.0f);
            hit.m_Timer = static_cast<f32>(frame);
        }
            // fall through
        case SAC_MUKI_SQUARE_IN:
            hit.m_Timer -= pouch::g_PouchData->fieldTimeStep;
            if (static_cast<s32>(hit.m_Timer) <= 30) {
                f32 s = IntplValue(0.0f, 0.5f, math::MOVE_TYPE_LINEAR, 30 - static_cast<s32>(hit.m_Timer), 30, false);
                hit.m_Scale.set_x(s);
                hit.m_Scale.set_y(s);
                if (static_cast<s32>(hit.m_Timer) <= 0) {
                    hit.m_State = SAC_MUKI_SQUARE_LAYOUT_WAIT;
                    hit.m_Timer = 0.0f;
                }
            }
            break;
        case SAC_MUKI_SQUARE_LAYOUT_WAIT:
            if (g_BattleWork->m_UIManager->getUI<ui::UIMuki>()->m_Base->isAnimeLooped(2)) {
                hit.m_Timer = 0.0f;
                hit.m_State = SAC_MUKI_SQUARE_EMPTY;
                hit.m_Scale = math::Vec3(0.5f, 0.5f, 1.0f);
                // FAKE: the byte offset of target point `i`, worked out in two shifts.
                ui::UIMuki* ui = g_BattleWork->m_UIManager->getUI<ui::UIMuki>();
                s64 offset = static_cast<s64>(i) << 32;
                FAKE_VALUE(offset);
                hit.m_Pos = math::Vec3(*reinterpret_cast<const math::Vec3*>(
                    reinterpret_cast<const u8*>(ui->m_TargetPoints) + (offset >> 28)));
            }
            break;
        case SAC_MUKI_SQUARE_FIRST_REST:
            if (hit.m_Timer <= 0.0f) {
                s32 max = static_cast<s32>(GetParam("SAC_MUKI_INTERVAL_FRAME_MAX_INITIAL"));
                s32 min = static_cast<s32>(GetParam("SAC_MUKI_INTERVAL_FRAME_MIN_INITIAL"));
                hit.m_Timer = static_cast<f32>(Irand(max - min + 1) + min);
            }
            hit.m_Timer -= pouch::g_PouchData->fieldTimeStep;
            if (hit.m_Timer <= 0.0f) {
                hit.m_State = SAC_MUKI_SQUARE_EMPTY;
            }
            break;
        case SAC_MUKI_SQUARE_REST:
            if (hit.m_Timer <= 0.0f) {
                s32 max = static_cast<s32>(GetParam("SAC_MUKI_INTERVAL_FRAME_MAX"));
                s32 min = static_cast<s32>(GetParam("SAC_MUKI_INTERVAL_FRAME_MIN"));
                hit.m_Timer = static_cast<f32>(Irand(max - min + 1) + min);
            }
            hit.m_Timer -= pouch::g_PouchData->fieldTimeStep;
            if (hit.m_Timer <= 0.0f) {
                hit.m_State = SAC_MUKI_SQUARE_EMPTY;
            }
            break;
        case SAC_MUKI_SQUARE_OUT_START: {
            hit.m_State = SAC_MUKI_SQUARE_OUT;
            s32 frame = 30 + std::uniform_int_distribution<s32>(0, 29)(math::g_RandomEngine);
            hit.m_Panel = nullptr;
            hit.m_Timer = static_cast<f32>(frame);
        }
            // fall through
        case SAC_MUKI_SQUARE_OUT:
            hit.m_Timer -= pouch::g_PouchData->fieldTimeStep;
            if (static_cast<s32>(hit.m_Timer) <= 30) {
                f32 s = IntplValue(0.5f, 0.0f, math::MOVE_TYPE_LINEAR, 30 - static_cast<s32>(hit.m_Timer), 30, false);
                hit.m_Scale.set_x(s);
                hit.m_Scale.set_y(s);
                if (static_cast<s32>(hit.m_Timer) <= 0) {
                    hit.m_Timer = 0.0f;
                    hit.m_State = SAC_MUKI_SQUARE_GONE;
                }
            }
            break;
        case SAC_MUKI_SQUARE_ICON:
            if (hit.m_Panel == nullptr) {
                ACWork* work = g_BattleWork->m_AC;
                for (s32 j = 0; j < SAC_MUKI_PANEL_MAX; j++) {
                    if (work->m_MukiPanels[j].m_State == SAC_MUKI_PANEL_FREE) {
                        SacMukiPanel& p = work->m_MukiPanels[j];
                        p.m_State = SAC_MUKI_PANEL_IN_START;
                        p.m_Point = i;
                        p.m_Pos.set_x(hit.m_Pos.get_x());
                        p.m_Pos.set_y(hit.m_Pos.get_y());
                        p.m_Pos = p.m_Pos.XY();
                        hit.m_Panel = &p;
                        break;
                    }
                }
            } else if (hit.m_Panel->m_State == SAC_MUKI_PANEL_FREE) {
                hit.m_Panel = nullptr;
                hit.m_State = SAC_MUKI_SQUARE_REST;
            }
            break;
        default:
            break;
        }
    }
}

/**
 * A frame of the arrows and mushrooms: each spins in as a random kind, stays for a while and spins
 * out. A hit removes it at once.
 */
void MukiIcon() {
    for (s32 i = 0; i < SAC_MUKI_PANEL_MAX; i++) {
        ACWork* work = g_BattleWork->m_AC;
        SacMukiPanel& panel = work->m_MukiPanels[i];
        switch (panel.m_State) {
        case SAC_MUKI_PANEL_FREE:
            panel.m_Alpha = 0xff;
            panel.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            panel.m_DispPanel = i;
            break;
        case SAC_MUKI_PANEL_IN_START: {
            panel.m_State = SAC_MUKI_PANEL_IN;
            panel.m_Timer = 0.0f;
            s32 powerRate = work->m_MukiPowerLeft > 0 ? static_cast<s32>(GetParam("SAC_MUKI_POWER_APPEAR_RATE")) : 0;
            s32 defenseRate =
                work->m_MukiDefenseLeft > 0 ? static_cast<s32>(GetParam("SAC_MUKI_DEFFENCE_APPEAR_RATE")) : 0;
            s32 poisonRate =
                work->m_MukiPoisonLeft > 0 ? static_cast<s32>(GetParam("SAC_MUKI_DOKU_KINOKO_APPEAR_RATE")) : 0;
            s32 roll = Irand(poisonRate + defenseRate + powerRate);
            s32 kind = SAC_MUKI_KIND_NONE;
            if (roll < powerRate && work->m_MukiPowerLeft > 0) {
                kind = SAC_MUKI_KIND_POWER;
            } else if (roll < powerRate + defenseRate && work->m_MukiDefenseLeft > 0) {
                kind = SAC_MUKI_KIND_DEFENSE;
            }
            if (kind < SAC_MUKI_KIND_POWER) {
                if (work->m_MukiPoisonLeft <= 0) {
                    panel.m_State = SAC_MUKI_PANEL_FREE;
                    panel.m_Kind = SAC_MUKI_KIND_NONE;
                    break;
                }
                panel.m_Kind = SAC_MUKI_KIND_POISON;
                work->m_MukiNoPoisonCount = 0;
            } else {
                panel.m_Kind = kind;
                work->m_MukiNoPoisonCount++;
            }
            s32& panelKind = panel.m_Kind;
            if (work->m_MukiNoPoisonCount >= static_cast<s32>(GetParam("SAC_MUKI_DOKU_KINOKO_NOT_APPEAR"))) {
                work->m_MukiNoPoisonCount = 0;
                if (work->m_MukiPoisonLeft > 0) {
                    panelKind = SAC_MUKI_KIND_POISON;
                }
            }
            if (panelKind == SAC_MUKI_KIND_POISON) {
                work->m_MukiPoisonLeft--;
            }
            panel.m_Rot.set_y(0.0f);
            panel.m_Scale = math::Vec3(0.3f, 0.3f, 0.3f);
        }
            // fall through
        case SAC_MUKI_PANEL_IN: {
            panel.m_Timer += pouch::g_PouchData->fieldTimeStep;
            s32 appearFrame = static_cast<s32>(GetParam("SAC_MUKI_PANEL_APPEAR_FRAME"));
            if (panel.m_Timer > static_cast<f32>(appearFrame)) {
                panel.m_Timer = static_cast<f32>(appearFrame);
            }
            panel.m_Rot.set_y(
                IntplValue(180.0f, 1080.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(panel.m_Timer), appearFrame, false));
            panel.m_Alpha =
                static_cast<u8>(IntplValue(0.0f, 255.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(panel.m_Timer), appearFrame, false));
            if (static_cast<s32>(panel.m_Timer) >= appearFrame) {
                panel.m_State = SAC_MUKI_PANEL_SHOWN_START;
            }
            break;
        }
        case SAC_MUKI_PANEL_OUT_START:
            panel.m_State = SAC_MUKI_PANEL_OUT;
            panel.m_Timer = 0.0f;
            panel.m_Rot.set_y(0.0f);
            // fall through
        case SAC_MUKI_PANEL_OUT: {
            // FAKE: never runs; it makes the compiler read the timer again below.
            if (chr::IsAlbedoPrelinkGuard()) {
                FAKE_CLOBBER();
            }
            panel.m_Timer += pouch::g_PouchData->fieldTimeStep;
            s32 goodbyFrame = static_cast<s32>(GetParam("SAC_MUKI_PANEL_GOODBY_FRAME"));
            panel.m_Rot.set_y(
                IntplValue(0.0f, 900.0f, math::MOVE_TYPE_ACCEL, static_cast<s32>(panel.m_Timer), goodbyFrame, false));
            panel.m_Alpha =
                static_cast<u8>(IntplValue(255.0f, 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(panel.m_Timer), goodbyFrame, false));
            if (static_cast<s32>(panel.m_Timer) >= goodbyFrame) {
                panel.m_State = SAC_MUKI_PANEL_FREE;
            }
            break;
        }
        case SAC_MUKI_PANEL_HIT:
        case SAC_MUKI_PANEL_HIT_WAIT:
            panel.m_State = SAC_MUKI_PANEL_FREE;
            break;
        case SAC_MUKI_PANEL_SHOWN_START:
            panel.m_State = SAC_MUKI_PANEL_SHOWN;
            panel.m_Timer = 0.0f;
            panel.m_Rot.set_y(0.0f);
            break;
        case SAC_MUKI_PANEL_SHOWN:
            panel.m_Timer += pouch::g_PouchData->fieldTimeStep;
            panel.m_Alpha = 0xff;
            if (static_cast<s32>(panel.m_Timer) >= static_cast<s32>(GetParam("SAC_MUKI_PANEL_ACTIVE_FRAME"))) {
                panel.m_State = SAC_MUKI_PANEL_OUT_START;
            }
            break;
        case SAC_MUKI_PANEL_FADE:
            if (panel.m_Alpha >= 8) {
                panel.m_Alpha -= 8;
            } else {
                panel.m_Alpha = 0;
            }
            break;
        }
    }
}

/**
 * The star that rises out of Mario at the start, grows while it spins, then leaves through the top
 * of the screen.
 */
void MukiStar() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* starMario = g_BattleWork->getMario();
    switch (ac->m_MukiStarStoneStep) {
    case SAC_STAR_STONE_RISE_START:
        ac->m_MukiStarStoneStep = SAC_STAR_STONE_RISE;
        ac->m_MukiStarStoneFrame = 0.0f;
        ac->m_MukiStar = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 2, false);
        ac->m_MukiStarStonePos.set_x(starMario->m_Position.get_x());
        ac->m_MukiStarStonePos.set_y(starMario->m_Position.get_y());
        ac->m_MukiStarStonePos.set_z(starMario->m_Position.get_z());
        ac->m_MukiStarStonePos.set_y(ac->m_MukiStarStonePos.get_y() +
                                     (starMario->m_StatusMg * starMario->m_Height + 37.0f));
        ac->m_MukiStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneStart = ac->m_MukiStarStonePos;
        ac->m_MukiStarStoneEnd = math::Vec3(ac->m_MukiStarStonePos.get_x() + 0.0f,
                                            ac->m_MukiStarStonePos.get_y() + 50.0f,
                                            ac->m_MukiStarStonePos.get_z() - 1.0f);
        // fall through
    case SAC_STAR_STONE_RISE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_MukiStarStoneFrame;
        ac->m_MukiStarStoneFrame = frame;
        s32 time = static_cast<s32>(frame);
        if (time <= 100) {
            ac->m_MukiStarStonePos.set_x(IntplValue(ac->m_MukiStarStoneStart.get_x(), ac->m_MukiStarStoneEnd.get_x(),
                                                    math::MOVE_TYPE_LINEAR, time, 100, false));
            // FAKE: y is written by its offset in the work, not through the vector.
            *reinterpret_cast<f32*>(reinterpret_cast<u8*>(ac) + (offsetof(ACWork, m_MukiStarStonePos) + 4)) =
                IntplValue(ac->m_MukiStarStoneStart.get_y(), ac->m_MukiStarStoneEnd.get_y(),
                           math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_MukiStarStoneFrame), 100, false);
            ac->m_MukiStarStonePos.set_z(IntplValue(ac->m_MukiStarStoneStart.get_z(), ac->m_MukiStarStoneEnd.get_z(),
                                                    math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_MukiStarStoneFrame), 100, false));
            f32 s = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_MukiStarStoneFrame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, s);
            ac->m_MukiStarStoneScale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
            time = static_cast<s32>(ac->m_MukiStarStoneFrame);
        } else {
            ac->m_MukiStarStonePos = ac->m_MukiStarStoneEnd;
            ac->m_MukiStarStoneScale = math::Vec3(2.0f, 2.0f, 2.0f);
        }
        ac->m_MukiStarStoneRot.set_y(IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, time, 120, false));
        if (static_cast<s32>(ac->m_MukiStarStoneFrame) >= 120) {
            ac->m_MukiStarStoneStep = SAC_STAR_STONE_LEAVE;
            ac->m_MukiStarStoneFrame = 0.0f;
            ac->m_MukiStarStoneEnd.set_y(300.0f);
            ac->m_MukiStarStoneStart = ac->m_MukiStarStonePos;
        }
        break;
    }
    case SAC_STAR_STONE_LEAVE:
        ac->m_MukiStarStoneFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_MukiStarStonePos.set_y(IntplValue(ac->m_MukiStarStoneStart.get_y(), ac->m_MukiStarStoneEnd.get_y(), math::MOVE_TYPE_ACCEL,
                                                static_cast<s32>(ac->m_MukiStarStoneFrame), 60, false));
        if (static_cast<s32>(ac->m_MukiStarStoneFrame) >= 60) {
            ac->m_MukiStarStoneStep = SAC_MUKI_STAR_STONE_AWAY;
            ac->m_MukiStarStoneFrame = 0.0f;
        }
        break;
    default:
        break;
    }

    if (item::Item* star = ac->m_MukiStar.get()) {
        star->m_Position = ac->m_MukiStarStonePos * ui::g_DispScale;
        star->m_2ndRot = ac->m_MukiStarStoneRot;
        f32 size = ac->m_MukiStarStoneScale.get_x() * 1.5f;
        star->m_Scale = math::Vec3(size, size, size);
    }
}

}  // namespace

s32 MainMuki(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        ac->m_MukiCursorStep = SAC_MUKI_CURSOR_NONE;
        ac->m_MukiCursorTimer = 0.0f;
        ac->m_MukiCursorHit = 0;
        ac->m_MukiCursor.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiCursor.m_Start = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiCursor.m_End = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiCursor.m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiCursorColor = 0;
        ac->m_MukiCursorPressed = false;
        ACWork::MukiHit* hit = ac->m_MukiHits;
        SacMukiPanel* panel = ac->m_MukiPanels;
        // FAKE: three branches that never run keep the compiler from joining the zeros into bigger blocks and from
        // unrolling the loop.
        ac->m_MukiFlags = 0;
        if (chr::IsAlbedoPrelinkGuard()) {
            FAKE_CLOBBER();
        }
        ac->m_MukiStep = SAC_MUKI_STEP_NONE;
        ac->m_MukiTimer = 0.0f;
        ac->m_MukiTimeLeft = 0.0f;
        ac->m_MukiArg = 0;
        ac->m_MukiPow = 0.0f;
        ac->m_MukiPowDisp = 0.0f;
        ac->m_MukiDef = 0.0f;
        ac->m_MukiDefDisp = 0.0f;
        ac->m_MukiPowBlink = 0.0f;
        ac->m_MukiDefBlink = 0.0f;
        ac->m_MukiBaseX = 0.0f;
        ac->m_MukiBaseY = 0.0f;
        ac->m_MukiPoisonTimer = 0.0f;
        for (s32 i = 0; i < SAC_MUKI_HIT_MAX; i++, hit++, panel++) {
            if (chr::IsAlbedoPrelinkGuard()) {
                // FAKE: never runs; keeps the compiler from joining the zeros and unrolling the loop.
                FAKE_CLOBBER();
            }
            hit->m_State = SAC_MUKI_SQUARE_NONE;
            hit->m_Timer = 0.0f;
            hit->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            hit->m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
            hit->m_Panel = nullptr;
            if (chr::IsAlbedoPrelinkGuard()) {
                // FAKE: never runs; keeps the compiler from joining the zeros and unrolling the loop.
                FAKE_CLOBBER();
            }
            panel->m_State = SAC_MUKI_PANEL_FREE;
            panel->m_Timer = 0.0f;
            panel->m_Kind = SAC_MUKI_KIND_POWER;
            panel->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            panel->m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
            panel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
            panel->m_Model.reset();
            panel->m_Alpha = 0;
            panel->m_DispPanel = 0;
            panel->m_Point = 0;
        }
        ac->m_MukiStarStoneStep = SAC_STAR_STONE_NONE;
        ac->m_MukiStarStoneFrame = 0.0f;
        ac->m_MukiStarStonePos = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneStart = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneEnd = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneVel = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_MukiStar.reset();
        memset(ac->reserved_35f0, 0, sizeof(ac->reserved_35f0));
        ac->m_MukiNoPoisonCount = 0;
        ac->m_MukiPowerLeft = 0;
        ac->m_MukiDefenseLeft = 0;
        ac->m_MukiPoisonLeft = 0;

        ac->m_MukiArg = arg;
        ac->m_ResultAC = ac::ACRESULT_NONE;
    }

    MukiBase();
    MukiCursor();
    MukiPoint();
    MukiIcon();
    MukiStar();

    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
