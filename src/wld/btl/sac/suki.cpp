// The Suki (Showstopper) special move (after the GameCube release's sac_suki.c): rows of buttons are pressed in order
// before the time runs out, and each finished row raises the chance to defeat the enemies at once.

#include <algorithm>
#include <random>
#include <string.h>

#include "fake.h"
#include "math/interp.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {

namespace chr {
// FAKE: always false, seen only at link time (src/wld/chr/script_func.cpp).
bool IsAlbedoPrelinkGuard();
}  // namespace chr

namespace btl {
namespace ui {

template <>
UISuki* Manager::getUI<UISuki>() {
    return DynamicCast<UISuki>(m_UIs[UI_INDEX_SUKI].get());
}

}  // namespace ui

namespace sac {

namespace {

/** A random number from 0 to `max`. */
inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

}  // namespace

/**
 * One frame of the star stone: it rises from Mario and leaves, comes back to spin over him for each finished row, and
 * at the end flies from the attack points to the camera (SAC_STAR_STONE_*, SAC_SUKI_STAR_STONE_*).
 */
static void main_star() {
    ACWork* ac = g_BattleWork->m_AC;
    SacStarStone& star = ac->m_Suki.m_StarStone;
    unit::BTLUNIT* mario = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* u = g_BattleWork->m_Units[i];
        if (u != nullptr && u->m_KindId == UNITKIND_MARIO && u->m_Belong == unit::BTL_BELONG_PLAYER) {
            mario = u;
            break;
        }
    }

    switch (star.m_Step) {
    case SAC_STAR_STONE_RISE_START:
        star.m_Step = SAC_STAR_STONE_RISE;
        star.m_Frame = 0.0f;
        star.m_Star = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 5, false);
        star.m_Pos = mario->m_Position;
        star.m_Pos.set_y(star.m_Pos.get_y() + (mario->m_Height * mario->m_StatusMg + 37.0f));
        star.m_Start = star.m_Pos;
        star.m_End = math::Vec3(star.m_Start.get_x() + 0.0f, star.m_Start.get_y() + 50.0f, star.m_Start.get_z() + -1.0f);
        star.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_Alpha = 4;
        star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Star_Up", star.m_Pos.get_x() * ui::g_DispScale,
                                        star.m_Pos.get_y() * ui::g_DispScale, star.m_Pos.get_z() * ui::g_DispScale,
                                        snd::Fade(0.0f), 0.0f, 1.0f);
        // fall through
    case SAC_STAR_STONE_RISE:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(star.m_Frame) <= 100) {
            star.m_Pos.set_x(IntplValue(star.m_Start.get_x(), star.m_End.get_x(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false));
            star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false));
            star.m_Pos.set_z(IntplValue(star.m_Start.get_z(), star.m_End.get_z(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false));
            f32 s = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, s);
            star.m_Scale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
        } else {
            star.m_Pos = star.m_End;
            star.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        star.m_Rot.set_y(
            IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(star.m_Frame), 120, false));
        if (static_cast<s32>(star.m_Frame) >= 120) {
            star.m_Step = SAC_STAR_STONE_LEAVE;
            star.m_Frame = 0.0f;
            star.m_Start = star.m_Pos;
            star.m_End.set_y(300.0f);
        }
        break;
    case SAC_STAR_STONE_LEAVE:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        star.m_Frame = std::min(star.m_Frame, 60.0f);
        star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_ACCEL, static_cast<s32>(star.m_Frame), 60, false));
        if (static_cast<s32>(star.m_Frame) >= 60) {
            snd::se::Stop(star.m_Se, snd::Fade(0.0f));
            star.m_Step = SAC_STAR_STONE_AWAY;
            star.m_Frame = 0.0f;
            star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Pos = math::Vec3(0.0f, 300.0f, 0.0f);
            star.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        break;
    case SAC_SUKI_STAR_STONE_CHEER_START:
        star.m_Step = SAC_SUKI_STAR_STONE_CHEER;
        star.m_Frame = 0.0f;
        star.m_Pos = mario->m_Position;
        star.m_Pos.set_y(star.m_Pos.get_y() + 100.0f);
        star.m_Start.set_y(star.m_Pos.get_y());
        star.m_End.set_y(300.0f);
        star.m_Scale = math::Vec4(1.5f, 1.5f, 1.5f, 0.0f);
        star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        effect::Entry(g_BattleWork->m_EffectManager, "stardust", "Eff_CMN_BTL_Kirakira_Fake", star.m_Pos * ui::g_DispScale,
                      1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        switch (ac->m_Suki.m_Result) {
        case 1:
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success1", star.m_Pos.get_x() * ui::g_DispScale,
                                            star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(),
                                            snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 2:
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success2", star.m_Pos.get_x() * ui::g_DispScale,
                                            star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(),
                                            snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 3:
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success3", star.m_Pos.get_x() * ui::g_DispScale,
                                            star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(),
                                            snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 4:
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success4", star.m_Pos.get_x() * ui::g_DispScale,
                                            star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(),
                                            snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        default:
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success5", star.m_Pos.get_x() * ui::g_DispScale,
                                            star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(),
                                            snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        }
        break;
    case SAC_SUKI_STAR_STONE_CHEER:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        star.m_Frame = std::min(star.m_Frame, 40.0f);
        star.m_Rot.set_y(
            IntplValue(0.0f, 1440.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 40, false));
        if (static_cast<s32>(star.m_Frame) >= 40) {
            star.m_Step = SAC_SUKI_STAR_STONE_CHEER_LEAVE;
            star.m_Frame = 0.0f;
        }
        break;
    case SAC_SUKI_STAR_STONE_CHEER_LEAVE:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        star.m_Frame = std::min(star.m_Frame, 30.0f);
        star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_DECEL, static_cast<s32>(star.m_Frame), 30, false));
        if (static_cast<s32>(star.m_Frame) >= 30) {
            snd::se::Stop(star.m_Se, snd::Fade(0.0f));
            star.m_Step = SAC_STAR_STONE_AWAY;
            star.m_Frame = 0.0f;
            star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Pos = math::Vec3(0.0f, 300.0f, 0.0f);
            star.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        break;
    case SAC_SUKI_STAR_STONE_ATTACK_WAIT:
        ac->m_Suki.m_Alpha = 4;
        break;
    case SAC_SUKI_STAR_STONE_ATTACK:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        star.m_Frame = std::min(star.m_Frame, 20.0f);
        star.m_Pos.set_x(IntplValue(star.m_Start.get_x(), star.m_End.get_x(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 20, false));
        star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_ACCEL, static_cast<s32>(star.m_Frame), 20, false));
        star.m_Pos.set_z(IntplValue(star.m_Start.get_z(), star.m_End.get_z(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 20, false));
        star.m_Scale.set_x(
            IntplValue(0.75f, 2.0f, math::MOVE_TYPE_TRIPLE_ACCEL, static_cast<s32>(star.m_Frame), 20, false));
        ac->m_Suki.m_Alpha = 7;
        if (static_cast<s32>(star.m_Frame) >= 20) {
            star.m_Step = SAC_SUKI_STAR_STONE_ATTACK_WAIT;
            star.m_Frame = 0.0f;
        }
        break;
    default:
        break;
    }

    item::Item* model = star.m_Star.get();
    if (model != nullptr) {
        model->m_Position = star.m_Pos * ui::g_DispScale;
        model->m_2ndRot.set_x(star.m_Rot.get_x());
        model->m_2ndRot.set_y(star.m_Rot.get_y());
        model->m_2ndRot.set_z(star.m_Rot.get_z());
        f32 s = star.m_Scale.get_x() * 1.5f;
        model->m_Scale = math::Vec3(s, s, s);
    }
    if (star.m_Se.isValid()) {
        snd::se::SetPos(star.m_Se, star.m_Pos.get_x() * ui::g_DispScale, star.m_Pos.get_y() * ui::g_DispScale,
                        ui::g_DispScale * star.m_Pos.get_z());
    }
}

/**
 * The course of the game: each round shows a row of buttons, one more than the last, to press in
 * order before the time runs out. A wrong button, a timeout or the fifth cleared round ends it.
 */
static void main_step(BattleWork* wp) {
    ACWork* ac = wp->m_AC;
    switch (ac->m_Suki.m_Step) {
    case SAC_SUKI_STEP_START: {
        ac->m_Suki.m_Step = SAC_SUKI_STEP_ROW_IN;
        ac->m_Suki.m_Timer = 0.0f;
        ac->m_Suki.m_FirstRound = true;
        ui::UISuki* ui = wp->m_UIManager->getUI<ui::UISuki>();
        ui->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        ui->m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        ui->m_Base->show();
        ui->m_DispStep = 0;
        ui->m_State = ui::SUKI_STATE_SHOWN;
    }
        // fall through
    case SAC_SUKI_STEP_ROW_IN:
        if (ac->m_Suki.m_Result == 0) {
            ac->m_Suki.m_Cursor =
                math::Vec3(IntplValue(-1000.0f, 0.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_Suki.m_Timer), 15, false), -45.0f, 0.0f);
        }
        if (ac->m_Suki.m_FirstRound) {
            if (ac->m_Suki.m_StarStone.m_Step != SAC_STAR_STONE_AWAY) {
                break;
            }
            ac->m_Suki.m_FirstRound = false;
            memcpy(ac->m_Suki.m_PrevKeys, ac->m_Suki.m_Keys, sizeof(ac->m_Suki.m_Keys));
            ac->m_Suki.m_PrevInput = ac->m_Suki.m_Input;
            if (ac->m_Suki.m_Result < 5) {
                ac->m_Suki.m_Input = 0;
                ac->m_Suki.m_KeyNum = ac->m_Suki.m_Result + static_cast<s32>(GetParam("SAC_SUKI_BASE_BUTTON_NUM"));
                f32 baseTime = GetParam("SAC_SUKI_LINE_BASE_TIME");
                f32 addTime = GetParam("SAC_SUKI_LINE_ADD_TIME");
                ac->m_Suki.m_Time = baseTime + addTime * ac->m_Suki.m_Result;
                for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                    if (i < ac->m_Suki.m_KeyNum) {
                        ac->m_Suki.m_Keys[i].m_State = SAC_SUKI_KEY_PICK;
                    } else {
                        ac->m_Suki.m_Keys[i].m_State = SAC_SUKI_KEY_NONE;
                    }
                }
            } else {
                for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                    ac->m_Suki.m_Keys[i].m_State = SAC_SUKI_KEY_NONE;
                }
            }
        }
        ac->m_Suki.m_Scroll = IntplValue(-80.0f, 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_Suki.m_Timer), 15, false);
        ac->m_Suki.m_Timer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_Suki.m_Timer) >= 15) {
            if (ac->m_Suki.m_Result >= 5) {
                ac->m_Suki.m_Step = SAC_SUKI_STEP_END;
                ac->m_Suki.m_Timer = 0.0f;
                ac->m_Suki.m_StarStone.m_Step = SAC_SUKI_STAR_STONE_ATTACK_WAIT;
            } else {
                ac->m_Suki.m_Step = SAC_SUKI_STEP_INPUT;
            }
            ac->m_Suki.m_Cursor = math::Vec3(0.0f, -45.0f, 0.0f);
        }
        break;
    case SAC_SUKI_STEP_FAILED:
        ac->m_Suki.m_Timer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_Suki.m_Timer) >= 60) {
            ac->m_Suki.m_Step = SAC_SUKI_STEP_ROW_OUT;
            ac->m_Suki.m_Timer = 0.0f;
        }
        break;
    case SAC_SUKI_STEP_ROW_OUT:
        if (ac->m_Suki.m_FirstRound) {
            if (ac->m_Suki.m_StarStone.m_Step != SAC_STAR_STONE_AWAY) {
                break;
            }
            ac->m_Suki.m_FirstRound = false;
            memcpy(ac->m_Suki.m_PrevKeys, ac->m_Suki.m_Keys, sizeof(ac->m_Suki.m_Keys));
            for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                ac->m_Suki.m_Keys[i].m_State = SAC_SUKI_KEY_NONE;
            }
            ac->m_Suki.m_PrevInput = ac->m_Suki.m_Input;
        }
        ac->m_Suki.m_Scroll = IntplValue(-60.0f, 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_Suki.m_Timer), 15, false);
        ac->m_Suki.m_Timer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_Suki.m_Timer) >= 15) {
            ac->m_Suki.m_Step = SAC_SUKI_STEP_END;
            ac->m_Suki.m_Timer = 0.0f;
            ac->m_Suki.m_StarStone.m_Step = SAC_SUKI_STAR_STONE_ATTACK_WAIT;
        }
        break;
    case SAC_SUKI_STEP_INPUT: {
        ac->m_Suki.m_Time -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_Suki.m_Time) <= 0) {
            ac->m_Suki.m_Step = SAC_SUKI_STEP_FAILED;
            ac->m_Suki.m_Timer = 0.0f;
            ac->m_Suki.m_FirstRound = true;
            ac->m_AttackAC = ac::ACATTACK_SAC_ICHIGEKI_KORORI;
            ac->m_ResultAC = ac::ACRESULT_FAILED_LATE;
        } else {
            u32 trg = g_BtlPads[0].m_Trigger[0];
            if (trg & (BTLPAD_A | BTLPAD_B | BTLPAD_X | BTLPAD_Y)) {
                if (trg & ac->m_Suki.m_Keys[ac->m_Suki.m_Input].m_Key) {
                    ac->m_Suki.m_Input++;
                    if (ac->m_Suki.m_Input >= ac->m_Suki.m_KeyNum) {
                        ac->m_Suki.m_Step = SAC_SUKI_STEP_ROW_DONE;
                        ac->m_Suki.m_Timer = 0.0f;
                    }
                } else {
                    ac->m_Suki.m_Step = SAC_SUKI_STEP_FAILED;
                    ac->m_Suki.m_Timer = 0.0f;
                    ac->m_Suki.m_FirstRound = true;
                    ac->m_AttackAC = ac::ACATTACK_SAC_ICHIGEKI_KORORI;
                    ac->m_ResultAC = ac::ACRESULT_MISS;
                }
            } else if (trg & (BTLPAD_TRIGGERLEFT | BTLPAD_TRIGGERRIGHT | BTLPAD_STICK_UP | BTLPAD_STICK_DOWN |
                              BTLPAD_STICK_LEFT | BTLPAD_STICK_RIGHT)) {
                ac->m_Suki.m_Step = SAC_SUKI_STEP_FAILED;
                ac->m_Suki.m_Timer = 0.0f;
                ac->m_Suki.m_FirstRound = true;
                ac->m_AttackAC = ac::ACATTACK_SAC_ICHIGEKI_KORORI;
                ac->m_ResultAC = ac::ACRESULT_MISS;
            }
        }
        break;
    }
    case SAC_SUKI_STEP_END:
        if (ac->m_Suki.m_Timer == 0.0f) {
            ui::UISuki* ui = wp->m_UIManager->getUI<ui::UISuki>();
            ui->hide();
            ui->m_State = ui::SUKI_STATE_END;
            if (ui->isDeleteRequested()) {
                ui->release();
            }
        }
        ac->m_Suki.m_Timer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_Suki.m_Timer) <= 30) {
            ac->m_Suki.m_Cursor =
                math::Vec3(IntplValue(0.0f, -1000.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_Suki.m_Timer), 30, false), -45.0f, 0.0f);
        }
        break;
    case SAC_SUKI_STEP_ROW_DONE: {
        ac->m_Suki.m_FirstRound = true;
        ac->m_Suki.m_StarStone.m_Step = SAC_SUKI_STAR_STONE_CHEER_START;
        ac->m_Suki.m_Step = SAC_SUKI_STEP_ROW_IN;
        ac->m_Suki.m_Timer = 0.0f;
        ac->m_Suki.m_Result++;
        as::ContextHandle handle = unit::RunEvent("nice_event", "sac_nice_event_suki", 0);
        s32 nice = std::min(ac->m_Suki.m_Result, 5) + 1;
        handle.getLW_Var(0).setInt(nice);
        ac->m_AttackAC = ac::ACATTACK_SAC_ICHIGEKI_KORORI;
        ac->m_ResultAC = ac::ACRESULT_SUCCESS;
        break;
    }
    default:
        break;
    }
}

/**
 * Picks the buttons of a new row: A, B, X or Y at random, never the same one more than twice
 * running.
 */
static void main_keys() {
    // Kept (possibly original): the loop is unrolled completely.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
        ACWork* ac = g_BattleWork->m_AC;
        SacSukiWork::Key& key = ac->m_Suki.m_Keys[i];
        if (key.m_State == SAC_SUKI_KEY_PICK) {
            key.m_State = SAC_SUKI_KEY_SHOWN;
            key.m_Pos = math::Vec3((ac->m_Suki.m_KeyNum - 1) * -30.0f + i * 60.0f, -40.0f, 0.0f);
            const u32 buttons[4] = {BTLPAD_A, BTLPAD_B, BTLPAD_X, BTLPAD_Y};
            u32 btn;
            do {
                btn = buttons[RandInt(3)];
                key.m_Key = btn;
            } while (btn == ac->m_Suki.m_PrevKey && ac->m_Suki.m_PrevCount > 1);
            if (btn == ac->m_Suki.m_PrevKey) {
                ac->m_Suki.m_PrevCount++;
            } else {
                ac->m_Suki.m_PrevKey = btn;
                ac->m_Suki.m_PrevCount = 1;
            }
        }
    }
}

/**
 * One frame of the suki game (Showstopper): its set-up on the first, then its step, its keys and the star
 * stone.
 */
s32 MainSuki(bool first, s32 arg) {
    BattleWork* wp = g_BattleWork;
    ACWork* ac = wp->m_AC;
    if (first) {
        ac->m_Suki.m_StarStone.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_StarStone.m_Start = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_StarStone.m_End = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_StarStone.m_Vel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_StarStone.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_Suki.m_StarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        // FAKE: never runs; it keeps the star stone cleared before the rest.
        if (chr::IsAlbedoPrelinkGuard()) {
            FAKE_CLOBBER();
        }
        ac->m_Suki.m_Step = SAC_SUKI_STEP_NONE;
        ac->m_Suki.m_Timer = 0.0f;
        ac->m_Suki.m_Arg = 0;
        ac->m_Suki.m_Result = 0;
        ac->m_Suki.m_Input = 0;
        ac->m_Suki.m_PrevInput = 0;
        ac->m_Suki.m_KeyNum = 0;
        ac->m_Suki.m_Time = 0.0f;
        ac->m_Suki.m_Scroll = 0.0f;
        ac->m_Suki.m_Cursor = math::Vec3(0.0f, 0.0f, 0.0f);
        for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
            ac->m_Suki.m_Keys[i].m_State = SAC_SUKI_KEY_NONE;
            ac->m_Suki.m_Keys[i].reserved_4 = 0;
            ac->m_Suki.m_Keys[i].m_Key = 0;
            ac->m_Suki.m_Keys[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            ac->m_Suki.m_PrevKeys[i].m_State = SAC_SUKI_KEY_NONE;
            ac->m_Suki.m_PrevKeys[i].reserved_4 = 0;
            ac->m_Suki.m_PrevKeys[i].m_Key = 0;
            ac->m_Suki.m_PrevKeys[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        ac->m_Suki.m_StarStone.m_Step = SAC_STAR_STONE_NONE;
        ac->m_Suki.m_StarStone.m_Frame = 0.0f;
        ac->m_Suki.m_StarStone.m_Star.reset();
        ac->m_Suki.m_StarStone.m_Se.Invalidate();
        ac->m_Suki.m_Alpha = 0;
        memset(ac->m_Suki.reserved_370, 0, sizeof(ac->m_Suki.reserved_370));
        ac->m_Suki.m_FirstRound = false;
        ac->m_Suki.m_PrevCount = 0;
        ac->m_Suki.m_PrevKey = 0;

        ac->m_Suki.m_Arg = arg;
        // The star stone's attack points and the images they show.
        ac->m_Suki.m_AttackPoints[0] = math::Vec3(95.0f, 35.0f, -150.0f);
        ac->m_Suki.m_AttackPoints[1] = math::Vec3(180.0f, 80.0f, -150.0f);
        ac->m_Suki.m_AttackPoints[2] = math::Vec3(95.0f, 110.0f, -150.0f);
        ac->m_Suki.m_AttackPoints[3] = math::Vec3(10.0f, 80.0f, -150.0f);
        ac->m_Suki.m_AttackPoints[4] = math::Vec3(30.0f, -10.0f, -150.0f);
        ac->m_Suki.m_AttackPoints[5] = math::Vec3(160.0f, -10.0f, -150.0f);
        strcpy(ac->m_Suki.m_ImageNames[0], "sac_suki_img0");
        strcpy(ac->m_Suki.m_ImageNames[1], "sac_suki_img1");
        strcpy(ac->m_Suki.m_ImageNames[2], "sac_suki_img2");
        strcpy(ac->m_Suki.m_ImageNames[3], "sac_suki_img3");
        strcpy(ac->m_Suki.m_ImageNames[4], "sac_suki_img4");
        strcpy(ac->m_Suki.m_ImageNames[5], "sac_suki_img5");
        ac->m_Suki.m_Cursor = math::Vec3(0.0f, -1000.0f, 0.0f);
        ac->m_ResultAC = ac::ACRESULT_NONE;
    }
    main_step(wp);
    main_keys();
    main_star();
    return 0;
}

}  // namespace sac
}  // namespace btl
}  // namespace wld
