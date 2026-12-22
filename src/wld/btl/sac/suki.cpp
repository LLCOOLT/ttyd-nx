// The Suki special move (unit ui/hud_3): the GameCube release's sac_suki.c.

#include <algorithm>
#include <random>
#include <string.h>

#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UISuki* Manager::getUI<UISuki>() {
    return DynamicCast<UISuki>(m_UIs[UI_INDEX_SUKI].get());
}

}  // namespace ui

namespace sac {

namespace {

const u32 s_SukiButtons[4] = {BTLPAD_A, BTLPAD_B, BTLPAD_X, BTLPAD_Y};

inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

}  // namespace

// Drives the star-stone sequence and SE calls; keeping this in an inlined helper lets
// LLVM emit lifetime markers around the snd::Fade temporaries and share one stack slot.
static void main_star(ACWork* ac) {
    unit::BTLUNIT* mario = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* u = g_BattleWork->m_Units[i];
        if (u != nullptr && u->m_KindId == 4 && u->m_Belong == 0) {
            mario = u;
            break;
        }
    }

    f32 scale = ui::g_DispScale;
    switch (ac->m_SukiStarStoneStep) {
    case 1: {
        ac->m_SukiStarStoneStep = 2;
        ac->m_SukiStarStoneTimer = 0.0f;
        ac->m_SukiObject = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 5, false);
        math::Vec3 pos = mario->m_Position;
        ac->m_SukiStarStoneFrom = math::Vec4(pos.get_x(), pos.get_y(), pos.get_z(), 0.0f);
        f32 baseY = pos.get_y() + mario->m_Height * mario->m_Scale.get_y() + 37.0f;
        ac->m_SukiStarStonePos = math::Vec4(pos.get_x(), baseY, pos.get_z(), 0.0f);
        ac->m_SukiStarStoneTo = math::Vec4(pos.get_x(), baseY + 50.0f, pos.get_z() - 1.0f, 0.0f);
        ac->m_SukiStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_SukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_SukiAlpha = 4;
        ac->m_SukiSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Star_Up", pos.get_x() * scale, baseY * scale,
                                        pos.get_z() * scale, snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
    case 2:
        ac->m_SukiStarStoneTimer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) <= 100) {
            s32 t = static_cast<s32>(ac->m_SukiStarStoneTimer);
            ac->m_SukiStarStoneFrom.set_x(
                IntplValue(ac->m_SukiStarStonePos.get_x(), ac->m_SukiStarStoneTo.get_x(), 0, t, 100, false));
            ac->m_SukiStarStoneFrom.set_y(
                IntplValue(ac->m_SukiStarStonePos.get_y(), ac->m_SukiStarStoneTo.get_y(), 0, t, 100, false));
            ac->m_SukiStarStoneFrom.set_z(
                IntplValue(ac->m_SukiStarStonePos.get_z(), ac->m_SukiStarStoneTo.get_z(), 0, t, 100, false));
            f32 s = IntplValue(0.0f, 2.0f, 0, t, 100, false);
            ac->m_SukiStarStoneScale = math::Vec3(s, s, s);
        } else {
            ac->m_SukiStarStoneFrom = ac->m_SukiStarStoneTo;
            ac->m_SukiStarStoneScale = math::Vec3(2.0f, 2.0f, 2.0f);
        }
        ac->m_SukiStarStoneRot.set_y(
            IntplValue(0.0f, 135.0f, 4, static_cast<s32>(ac->m_SukiStarStoneTimer), 120, false));
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) >= 120) {
            ac->m_SukiStarStoneStep = 3;
            ac->m_SukiStarStoneTimer = 0.0f;
            ac->m_SukiStarStonePos = ac->m_SukiStarStoneFrom;
            ac->m_SukiStarStoneTo.set_y(150.0f);
        }
        break;
    case 3:
        ac->m_SukiStarStoneTimer = std::min(ac->m_SukiStarStoneTimer + pouch::g_PouchData->fieldTimeStep, 30.0f);
        ac->m_SukiStarStoneFrom.set_y(IntplValue(ac->m_SukiStarStonePos.get_y(), ac->m_SukiStarStoneTo.get_y(), 4,
                                                 static_cast<s32>(ac->m_SukiStarStoneTimer), 30, false));
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) >= 30) {
            snd::se::Stop(ac->m_SukiSe, snd::Fade(0.0f));
            ac->m_SukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
            ac->m_SukiStarStoneFrom = math::Vec4(0.0f, 300.0f, 0.0f, 0.0f);
            ac->m_SukiStarStoneScale = math::Vec3(2.0f, 2.0f, 2.0f);
            ac->m_SukiStarStoneStep = 4;
            ac->m_SukiStarStoneTimer = 0.0f;
        }
        break;
    case 4:
        ac->m_SukiAlpha = 4;
        break;
    case 5: {
        ac->m_SukiStarStoneStep = 6;
        ac->m_SukiStarStoneTimer = 0.0f;
        ac->m_SukiStarStoneScale = math::Vec3(1.5f, 1.5f, 1.5f);
        ac->m_SukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        math::Vec3 pos = mario->m_Position;
        ac->m_SukiStarStoneFrom = math::Vec4(pos.get_x(), pos.get_y() + 100.0f, pos.get_z(), 0.0f);
        ac->m_SukiStarStonePos.set_y(pos.get_y() + 100.0f);
        ac->m_SukiStarStoneTo.set_y(150.0f);
        math::Vec3 effPos(pos.get_x() * scale, (pos.get_y() + 100.0f) * scale, pos.get_z() * scale);
        effect::Entry(g_BattleWork->m_EffectManager, "stardust", "Eff_CMN_BTL_Kirakira_Fake", effPos, 1.0f,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        f32 sx = ac->m_SukiStarStoneFrom.get_x() * scale;
        f32 sy = ac->m_SukiStarStoneFrom.get_y() * scale;
        f32 sz = ac->m_SukiStarStoneFrom.get_z() * scale;
        switch (ac->m_SukiResult) {
        case 1:
            ac->m_SukiSe =
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success1", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 2:
            ac->m_SukiSe =
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success2", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 3:
            ac->m_SukiSe =
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success3", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 4:
            ac->m_SukiSe =
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success4", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        default:
            ac->m_SukiSe =
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Ichigeki_Success5", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        }
        break;
    }
    case 6:
        ac->m_SukiStarStoneTimer = std::min(ac->m_SukiStarStoneTimer + pouch::g_PouchData->fieldTimeStep, 40.0f);
        ac->m_SukiStarStoneRot.set_y(
            IntplValue(0.0f, 1440.0f, 0, static_cast<s32>(ac->m_SukiStarStoneTimer), 40, false));
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) >= 40) {
            ac->m_SukiStarStoneStep = 7;
            ac->m_SukiStarStoneTimer = 0.0f;
        }
        break;
    case 7:
        ac->m_SukiStarStoneTimer = std::min(ac->m_SukiStarStoneTimer + pouch::g_PouchData->fieldTimeStep, 20.0f);
        ac->m_SukiStarStoneFrom.set_x(IntplValue(ac->m_SukiStarStonePos.get_x(), ac->m_SukiStarStoneTo.get_x(), 0,
                                                 static_cast<s32>(ac->m_SukiStarStoneTimer), 20, false));
        ac->m_SukiStarStoneFrom.set_y(IntplValue(ac->m_SukiStarStonePos.get_y(), ac->m_SukiStarStoneTo.get_y(), 1,
                                                 static_cast<s32>(ac->m_SukiStarStoneTimer), 20, false));
        ac->m_SukiStarStoneFrom.set_z(IntplValue(ac->m_SukiStarStonePos.get_z(), ac->m_SukiStarStoneTo.get_z(), 0,
                                                 static_cast<s32>(ac->m_SukiStarStoneTimer), 20, false));
        ac->m_SukiStarStoneScale.set_x(
            IntplValue(0.75f, 2.0f, 3, static_cast<s32>(ac->m_SukiStarStoneTimer), 20, false));
        ac->m_SukiAlpha = 7;
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) >= 20) {
            ac->m_SukiStarStoneStep = 8;
            ac->m_SukiStarStoneTimer = 0.0f;
        }
        break;
    case 9:
        ac->m_SukiStarStoneTimer = std::min(ac->m_SukiStarStoneTimer + pouch::g_PouchData->fieldTimeStep, 30.0f);
        ac->m_SukiStarStoneFrom.set_y(IntplValue(ac->m_SukiStarStonePos.get_y(), ac->m_SukiStarStoneTo.get_y(), 1,
                                                 static_cast<s32>(ac->m_SukiStarStoneTimer), 30, false));
        if (static_cast<s32>(ac->m_SukiStarStoneTimer) >= 30) {
            ac->m_SukiStarStoneStep = 10;
            ac->m_SukiStarStoneTimer = 0.0f;
        }
        break;
    default:
        break;
    }

    item::Item* model = ac->m_SukiObject.get();
    if (model != nullptr) {
        model->m_Position = math::Vec3(ac->m_SukiStarStoneFrom.get_x() * scale,
                                       ac->m_SukiStarStoneFrom.get_y() * scale,
                                       ac->m_SukiStarStoneFrom.get_z() * scale);
        model->m_2ndRot.set_x(ac->m_SukiStarStoneRot.get_x());
        model->m_2ndRot.set_y(ac->m_SukiStarStoneRot.get_y());
        model->m_2ndRot.set_z(ac->m_SukiStarStoneRot.get_z());
        f32 s = ac->m_SukiStarStoneScale.get_x() * 1.5f;
        model->m_Scale = math::Vec3(s, s, s);
    }
    if (ac->m_SukiSe.isValid()) {
        snd::se::SetPos(ac->m_SukiSe, ac->m_SukiStarStoneFrom.get_x() * scale,
                        ac->m_SukiStarStoneFrom.get_y() * scale, ac->m_SukiStarStoneFrom.get_z() * scale);
    }
}

// 0x71004d6e70
s32 MainSuki(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        ac->m_SukiStep = 0;
        ac->m_SukiTimer = 0.0f;
        ac->m_SukiResult = 0;
        ac->m_SukiInput = 0;
        ac->m_SukiPrevInput = 0;
        ac->m_SukiKeyNum = 0;
        ac->m_SukiTime = 0.0f;
        ac->m_SukiScroll = 0.0f;
        for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
            ac->m_SukiKeys[i].m_State = 0;
            ac->m_SukiKeys[i].m_Key = 0;
            ac->m_SukiKeys[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            ac->m_SukiPrevKeys[i].m_State = 0;
            ac->m_SukiPrevKeys[i].m_Key = 0;
            ac->m_SukiPrevKeys[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        ac->m_SukiStarStoneStep = 0;
        ac->m_SukiStarStoneTimer = 0.0f;
        ac->m_SukiStarStoneFrom = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_SukiStarStonePos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_SukiStarStoneTo = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_SukiStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_SukiStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_SukiObject.m_Serial = 0;
        ac->m_SukiObject.m_Index = util::HANDLE_INDEX_NONE;
        ac->m_SukiObject.m_Type = util::HANDLE_TYPE_NONE;
        ac->m_SukiSe.clear();
        ac->m_SukiAlpha = 0;
        memset(ac->m_SukiWork, 0, sizeof(ac->m_SukiWork));
        ac->m_SukiFirstRound = false;
        ac->m_SukiPrevCount = 0;
        ac->m_SukiPrevKey = 0;

        ac->m_SukiArg = arg;
        ac->m_ResultAC = 0;
        // The star stone's attack points and the images they show.
        ac->m_SukiAttackPoints[0] = math::Vec3(95.0f, 35.0f, -150.0f);
        ac->m_SukiAttackPoints[1] = math::Vec3(180.0f, 80.0f, -150.0f);
        ac->m_SukiAttackPoints[2] = math::Vec3(95.0f, 110.0f, -150.0f);
        ac->m_SukiAttackPoints[3] = math::Vec3(10.0f, 80.0f, -150.0f);
        ac->m_SukiAttackPoints[4] = math::Vec3(30.0f, -10.0f, -150.0f);
        ac->m_SukiAttackPoints[5] = math::Vec3(160.0f, -10.0f, -150.0f);
        for (s32 i = 0; i < SAC_SUKI_ATTACK_POINT_MAX; i++) {
            strcpy(ac->m_SukiImageNames[i], "sac_suki_img0");
            ac->m_SukiImageNames[i][12] = static_cast<char>('0' + i);
        }
        ac->m_SukiCursor = math::Vec3(0.0f, -1000.0f, 0.0f);
    }

    switch (ac->m_SukiStep) {
    case 1: {
        ac->m_SukiStep = 2;
        ac->m_SukiTimer = 0.0f;
        ac->m_SukiFirstRound = true;
        ui::UISuki* ui = g_BattleWork->m_UIManager->getUI<ui::UISuki>();
        ui->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        ui->m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        ui->m_Base->show();
        ui->m_DispStep = 0;
        ui->m_State = ui::SUKI_STATE_SHOWN;
    }
        // fall through
    case 2:
        if (ac->m_SukiResult == 0) {
            ac->m_SukiCursor =
                math::Vec3(IntplValue(-1000.0f, 0.0f, 4, static_cast<s32>(ac->m_SukiTimer), 15, false), -45.0f, 0.0f);
        }
        if (ac->m_SukiFirstRound) {
            if (ac->m_SukiStarStoneStep != 4) {
                break;
            }
            ac->m_SukiFirstRound = false;
            memcpy(ac->m_SukiPrevKeys, ac->m_SukiKeys, sizeof(ac->m_SukiKeys));
            ac->m_SukiPrevInput = ac->m_SukiInput;
            if (ac->m_SukiResult >= 5) {
                for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                    ac->m_SukiKeys[i].m_State = 0;
                }
                ac->m_SukiStep = 7;
                ac->m_SukiTimer = 0.0f;
                ac->m_SukiStarStoneStep = 8;
                break;
            }
            ac->m_SukiInput = 0;
            ac->m_SukiKeyNum = ac->m_SukiResult + static_cast<s32>(GetParam("SAC_SUKI_BASE_BUTTON_NUM"));
            f32 baseTime = GetParam("SAC_SUKI_LINE_BASE_TIME");
            f32 addTime = GetParam("SAC_SUKI_LINE_ADD_TIME");
            ac->m_SukiTime = baseTime + addTime * ac->m_SukiResult;
            for (s32 i = 0; i < ac->m_SukiKeyNum; i++) {
                ac->m_SukiKeys[i].m_State = 1;
            }
        } else {
            ac->m_SukiTimer += pouch::g_PouchData->fieldTimeStep;
            if (static_cast<s32>(ac->m_SukiTimer) >= 60) {
                ac->m_SukiStep = 4;
                ac->m_SukiTimer = 0.0f;
            }
        }
        break;
    case 3:
        if (ac->m_SukiFirstRound) {
            if (ac->m_SukiStarStoneStep != 4) {
                break;
            }
            ac->m_SukiFirstRound = false;
            memcpy(ac->m_SukiPrevKeys, ac->m_SukiKeys, sizeof(ac->m_SukiKeys));
            for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                ac->m_SukiKeys[i].m_State = 0;
            }
            ac->m_SukiPrevInput = ac->m_SukiInput;
        }
        ac->m_SukiScroll = IntplValue(-100.0f, 0.0f, 0, static_cast<s32>(ac->m_SukiTimer), 15, false);
        ac->m_SukiTimer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_SukiTimer) >= 15) {
            ac->m_SukiStep = 7;
            ac->m_SukiTimer = 0.0f;
            ac->m_SukiStarStoneStep = 8;
        }
        break;
    case 4: {
        ac->m_SukiTime -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_SukiTime) <= 0) {
            ac->m_SukiStep = 3;
            ac->m_SukiTimer = 0.0f;
            ac->m_SukiFirstRound = true;
            ac->m_ResultAC = 0x23;
            ac->m_AttackAC = 2;
        } else {
            u32 trg = g_BtlPads[0].m_Trigger[0];
            if (trg & (BTLPAD_A | BTLPAD_B | BTLPAD_X | BTLPAD_Y)) {
                if (trg & ac->m_SukiKeys[ac->m_SukiInput].m_Key) {
                    ac->m_SukiInput++;
                    if (ac->m_SukiInput >= ac->m_SukiKeyNum) {
                        ac->m_SukiStep = 6;
                        ac->m_SukiTimer = 0.0f;
                    }
                } else {
                    ac->m_SukiStep = 3;
                    ac->m_SukiTimer = 0.0f;
                    ac->m_SukiFirstRound = true;
                    ac->m_ResultAC = 0x23;
                    ac->m_AttackAC = 4;
                }
            }
        }
        break;
    }
    case 5:
        for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
            ac->m_SukiKeys[i].m_State = 0;
        }
        ac->m_SukiScroll = IntplValue(-56.0f, 0.0f, 0, static_cast<s32>(ac->m_SukiTimer), 15, false);
        ac->m_SukiTimer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_SukiTimer) >= 15) {
            if (ac->m_SukiResult >= 5) {
                ac->m_SukiStep = 7;
                ac->m_SukiTimer = 0.0f;
                ac->m_SukiStarStoneStep = 8;
            } else {
                ac->m_SukiStep = 5;
            }
            ac->m_SukiCursor = math::Vec3(0.0f, -45.0f, 0.0f);
        }
        break;
    case 6: {
        ac->m_SukiFirstRound = true;
        ac->m_SukiStarStoneStep = 5;
        ac->m_SukiStep = 2;
        ac->m_SukiTimer = 0.0f;
        ac->m_SukiResult++;
        as::ContextHandle handle = unit::RunEvent("nice_event", "sac_nice_event_suki", 0);
        s32 nice = ac->m_SukiResult < 5 ? ac->m_SukiResult : 5;
        handle.getLW_Var(0).setInt(nice + 1);
        ac->m_ResultAC = 0x23;
        ac->m_AttackAC = 3;
        break;
    }
    case 7:
        if (ac->m_SukiTimer == 0.0f) {
            ui::UISuki* ui = g_BattleWork->m_UIManager->getUI<ui::UISuki>();
            ui->hide();
            ui->m_State = ui::SUKI_STATE_END;
            if (ui->isDeleteRequested()) {
                ui->release();
            }
        }
        ac->m_SukiTimer += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_SukiTimer) <= 30) {
            ac->m_SukiCursor =
                math::Vec3(IntplValue(-1000.0f, 0.0f, 4, static_cast<s32>(ac->m_SukiTimer), 30, false), -45.0f, 0.0f);
        }
        break;
    default:
        break;
    }

    #pragma clang loop unroll(full)
    for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
        ACWork::SukiKey& key = ac->m_SukiKeys[i];
        if (key.m_State == 1) {
            key.m_State = 2;
            key.m_Pos = math::Vec3((ac->m_SukiKeyNum - 1) * -30.0f + i * 60.0f, -120.0f, 0.0f);
            u32 btn;
            do {
                btn = s_SukiButtons[RandInt(3)];
                key.m_Key = btn;
            } while (btn == ac->m_SukiPrevKey && ac->m_SukiPrevCount > 1);
            if (btn == ac->m_SukiPrevKey) {
                ac->m_SukiPrevCount++;
            } else {
                ac->m_SukiPrevKey = btn;
                ac->m_SukiPrevCount = 1;
            }
        }
    }

    main_star(ac);
    return 0;
}

}  // namespace sac
}  // namespace btl
}  // namespace wld
