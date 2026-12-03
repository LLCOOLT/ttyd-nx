// The Deka (Power Lift) special move (unit ui/hud_3): the GameCube release's sac_deka.c.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <random>

#include "as/variable.h"
#include "gfx/models/default_obj.h"
#include "math/random.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/item.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/chr.h"
#include "wld/res/res_script.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIDeka* Manager::getUI<UIDeka>() {
    return DynamicCast<UIDeka>(m_UIs[UI_INDEX_DEKA].get());
}

}  // namespace ui

namespace sac {

namespace {

inline effect::Effect* GetStarEffect(unit::Model* model) {
    if (model->m_StarEffectIndex == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[model->m_StarEffectTable][model->m_StarEffectIndex];
    if (slot.object == nullptr) {
        return nullptr;
    }
    return slot.serial == model->m_StarEffectSerial ? static_cast<effect::Effect*>(slot.object) : nullptr;
}

}  // namespace

// 0x71004cb0c0
void DekaCreateTiming() {
    ACWork* ac = g_BattleWork->m_AC;
    memcpy(ac->m_DekaPrevTimings, ac->m_DekaTimings, sizeof(ac->m_DekaTimings));
    // SAC_DEKA_TIME_SPAN sets how close the buttons may be and how far the first and last stay
    // from the gauge's ends.
    f32 span = GetParam("SAC_DEKA_TIME_SPAN");
    f32 endGap = span - 2.0f;
    f32 startGap = span * 0.5f + 2.0f;
    f32 minGap = span * (0.125f / (span / 18.0f) + 1.0f);
    s32 idx[SAC_DEKA_TIMING_MAX];
    f32 pos[SAC_DEKA_TIMING_MAX];
    while (true) {
        s32 n = ac->m_DekaRound + static_cast<s32>(GetParam("SAC_DEKA_FIRST_BUTTON_NUM"));
        // The round's buttons at random places.
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            SacDekaTiming& t = ac->m_DekaTimings[i];
            t.m_Hit = 0;
            if (i < n) {
                t.m_Type = 1;
                s32 r = math::Randi(0, 0x7fff);
                t.m_State = 2;
                f32 limit = ac->m_DekaGaugeLen - endGap;
                f32 pos = ((ac->m_DekaGaugeLen - 40.0f) * r) / 32767.0f;
                if (pos <= 30.0f) {
                    pos = 30.0f;
                }
                if (pos >= limit) {
                    pos = limit;
                }
                t.m_Pos = pos;
            } else {
                t.m_State = 0;
            }
        }
        // Their order along the gauge.
        for (s32 i = 0; i < n; i++) {
            idx[i] = i;
            pos[i] = ac->m_DekaTimings[i].m_Pos;
        }
        for (s32 i = 0; i < n - 1; i++) {
            for (s32 j = i + 1; j < n; j++) {
                f32 p = pos[i];
                if (pos[j] < p) {
                    s32 k = idx[i];
                    pos[i] = pos[j];
                    pos[j] = p;
                    idx[i] = idx[j];
                    idx[j] = k;
                }
            }
        }
        // The last is near the gauge's end, the first not before SAC_DEKA_LEFT_LIMIT (20 less for
        // each success so far).
        SacDekaTiming& last = ac->m_DekaTimings[idx[n - 1]];
        last.m_Pos = (ac->m_DekaGaugeLen - span * 0.5f) - 2.0f;
        f32 left = GetParam("SAC_DEKA_LEFT_LIMIT") + ac->m_DekaResult * -20.0f;
        SacDekaTiming& head = ac->m_DekaTimings[idx[0]];
        f32 prev = head.m_Pos;
        f32 first = startGap;
        if (startGap <= left) {
            first = left;
        }
        if (first <= 15.0f) {
            first = 15.0f;
        }
        if (first < prev) {
            head.m_Pos = first;
            prev = first;
        }
        // The ones between are spaced at least minGap and at most a share of the gauge apart.
        f32 share = ac->m_DekaGaugeLen / n;
        for (s32 k = 1; k < n - 1; k++) {
            SacDekaTiming& t = ac->m_DekaTimings[idx[k]];
            f32 cur = t.m_Pos;
            f32 diff = cur - prev;
            if (diff > share) {
                cur = share + prev + math::Randf(diff - share);
                t.m_Pos = cur;
            } else if (diff < minGap) {
                cur = minGap + prev + math::Randf(share);
                t.m_Pos = cur;
            }
            prev = cur;
        }
        if (ac->m_DekaTimings[idx[n - 2]].m_Pos >= last.m_Pos - minGap) {
            continue;
        }
        return;
    }
}

// Runs a frame of the deka game (main_deka; Power Lift's GameCube counterpart is Earth Tremor):
// rounds of buttons on a running gauge (the gauge's sound rises with it), the "nice" event for
// each round, the gauge's display, the timings' displays, the star stone and the quake. 2 when
// the game is over (or its wave buffer is missing), 0 otherwise.
// 0x71004c6ff0
s32 DekaMain(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        ac->m_DekaWave = nullptr;
        ac->m_DekaStep = 0;
        ac->m_DekaWait = 0.0f;
        ac->m_DekaGaugeLen = 0.0f;
        ac->m_DekaGauge = 0.0f;
        ac->m_DekaRound = 0;
        ac->m_DekaResult = 0;
        ac->m_DekaArg = 0;
        ac->m_DekaGaugeDY = 0.0f;
        ac->m_DekaDispStep = 0;
        ac->m_DekaDispFrame = 0.0f;
        ac->m_DekaDispWidth = 0.0f;
        ac->m_DekaDispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_DekaDispAlpha = 0;
        ac->m_DekaGaugeSe.clear();
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            ac->m_DekaTimings[i].m_State = 0;
            ac->m_DekaTimings[i].m_SubState = 0;
            ac->m_DekaTimings[i].m_Type = 0;
            ac->m_DekaTimings[i].m_Pos = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset1 = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset2 = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset3 = 0.0f;
            ac->m_DekaTimings[i].m_DispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaTimings[i].m_DispScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaTimings[i].m_Alpha = 0;
            ac->m_DekaTimings[i].m_Hit = 0;
            ac->m_DekaPrevTimings[i].m_State = 0;
            ac->m_DekaPrevTimings[i].m_SubState = 0;
            ac->m_DekaPrevTimings[i].m_Type = 0;
            ac->m_DekaPrevTimings[i].m_Pos = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset1 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset2 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset3 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaPrevTimings[i].m_DispScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaPrevTimings[i].m_Alpha = 0;
            ac->m_DekaPrevTimings[i].m_Hit = 0;
        }
        ac->m_DekaStarStoneStep = 0;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaQuakeCount = 0;
        ac->m_DekaStarGrowCount = 0;
        ac->m_DekaStarStonePos = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneStart = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneEnd = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneVel = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarScaleStart = 0.0f;
        ac->m_DekaStarScaleEnd = 0.0f;
        ac->m_DekaYuka.reset();
        ac->m_DekaStarSe.clear();
        ac->m_DekaStarGrowSe.clear();
        memset(ac->m_DekaHitUnits, 0, sizeof(ac->m_DekaHitUnits));
        memset(ac->m_DekaEnemyVel, 0,
               sizeof(ac->m_DekaEnemyVel) + sizeof(ac->m_DekaEnemyBounce) + sizeof(ac->m_DekaEnemyHit));
        memset(ac->m_DekaEnemyIdleTime, 0, sizeof(ac->m_DekaEnemyIdleTime));
        memset(ac->m_DekaEnemyRotVel, 0, sizeof(ac->m_DekaEnemyRotVel));

        ac->m_DekaGaugeSe.clear();
        ac->m_DekaArg = arg;
        SacDekaWave** waveSlot = nullptr;
        for (s32 i = 0; i < WORK_BLOCK_NUM; i++) {
            if (g_WorkBlocks[i].ptr == nullptr) {
                g_WorkBlocks[i].ptr = mem::g_Manager->Alloc(sizeof(SacDekaWave), 0x20, 0);
                g_WorkBlocks[i].lifetime = WORK_BLOCK_BATTLE;
                waveSlot = reinterpret_cast<SacDekaWave**>(&g_WorkBlocks[i].ptr);
                break;
            }
        }
        g_BattleWork->m_AC->m_DekaWave = waveSlot;
        for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX; i++) {
            math::Vec4 pt((i * 1.1200008f - 17.35f) / ui::g_DispScale, 0.0f, 0.0f, 0.0f);
            (*g_BattleWork->m_AC->m_DekaWave)->m_Points[i] = pt;
            (*g_BattleWork->m_AC->m_DekaWave)->m_PrevPoints[i] = pt;
        }
        ac->m_ResultAC = 0;
        g_BattleWork->m_UIManager->getUI<ui::UIDeka>()->start();
    }
    if (*ac->m_DekaWave == nullptr) {
        return 2;
    }

    // The rounds.
    switch (ac->m_DekaStep) {
    case 1:
        ac->m_DekaStep = 2;
        ac->m_DekaRound = 1;
        ac->m_DekaResult = 0;
        ac->m_DekaGauge = 0.0f;
        ac->m_DekaGaugeLen = data::GetParamData("SAC_DEKA_TOTAL_TIME", 0)->m_Value;
        ac->m_DekaWait = data::GetParamData("SAC_DEKA_WAIT_FRAME", 0)->m_Value + 30.0f;
        DekaCreateTiming();
        ac->m_DekaDispStep = 1;
        // fall through
    case 2: {
        f32 wait = ac->m_DekaWait - pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaWait = wait < 0.0f ? 0.0f : wait;
        if (ac->m_DekaDispStep != 3 || ac->m_DekaWait > 0.0f) {
            break;
        }
        ac->m_DekaStep = 3;
    }
        // fall through
    case 3:
        if (ac->m_DekaDispStep == 3) {
            // The gauge runs (faster each round) and its sound rises.
            s32 result = ac->m_DekaResult;
            f32 len = ac->m_DekaGaugeLen;
            ac->m_DekaGauge += pouch::g_PouchData->fieldTimeStep * (static_cast<f32>(result) * 0.1f + 0.8f);
            if (ac->m_DekaGauge > len) {
                ac->m_DekaGauge = len;
            }
            snd::se::SetPitch(ac->m_DekaGaugeSe,
                              (ac->m_DekaGauge * 4096.0f / len + static_cast<f32>(result) * 683.0f) *
                                  (1.0f / 8192.0f),
                              snd::Fade(0.0f));
            if (ac->m_DekaGaugeLen <= ac->m_DekaGauge) {
                // The round is over: the star stone falls and the "nice" event runs.
                ac->m_DekaGauge = 0.0f;
                ac->m_DekaRound++;
                ac->m_DekaResult++;
                ac->m_DekaStarStoneStep = 6;
                snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                ac->m_DekaGaugeSe.clear();
                s32 nice = ac->m_DekaResult;
                as::ContextHandle event = unit::RunEvent("nice_event", "sac_nice_event", 0);
                if (nice > 4) {
                    nice = 5;
                }
                event.getLW_Var(0).setInt(nice + 1);
                if (ac->m_DekaRound < 6) {
                    // The next round, with more buttons.
                    ac->m_DekaStep = 4;
                    ac->m_DekaDispStep = 4;
                    ac->m_DekaGaugeDY = -40.0f;
                    ac->m_DekaWait = data::GetParamData("SAC_DEKA_WAIT_FRAME", 0)->m_Value + 30.0f;
                    DekaCreateTiming();
                } else {
                    ac->m_DekaStep = 6;
                    ac->m_DekaDispStep = 7;
                }
                ac->m_AttackAC = 30;
                ac->m_ResultAC = 3;
            }
        }
        f32 pos[SAC_DEKA_TIMING_MAX];
        s32 order[SAC_DEKA_TIMING_MAX];
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            pos[i] = ac->m_DekaTimings[i].m_Pos;
            order[i] = i;
        }
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX - 1; i++) {
            for (s32 j = i + 1; j < SAC_DEKA_TIMING_MAX; j++) {
                if (pos[i] > pos[j]) {
                    f32 tmpPos = pos[i];
                    pos[i] = pos[j];
                    pos[j] = tmpPos;
                    s32 tmpIdx = order[i];
                    order[i] = order[j];
                    order[j] = tmpIdx;
                }
            }
        }
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            SacDekaTiming& t = ac->m_DekaTimings[order[i]];
            if (t.m_State == 2 && t.m_Type != 2) {
                if (ac->m_DekaGauge > t.m_Pos + data::GetParamData("SAC_DEKA_TIME_SPAN", 0)->m_Value * 0.5f) {
                    ac->m_DekaStep = 5;
                    ac->m_DekaDispStep = 5;
                    t.m_Hit = 2;
                    snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                    ac->m_DekaGaugeSe.clear();
                    ac->m_ResultAC = 2;
                    ac->m_AttackAC = 30;
                    break;
                }
            }
        }
        if (ac->m_DekaStep == 3 && (g_BtlPads[0].m_Trigger[0] & BTLPAD_A)) {
            bool hitWindow = false;
            for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
                SacDekaTiming& t = ac->m_DekaTimings[order[i]];
                if (t.m_State == 2) {
                    f32 halfSpan = data::GetParamData("SAC_DEKA_TIME_SPAN", 0)->m_Value * 0.5f;
                    if (ac->m_DekaGauge >= t.m_Pos - halfSpan && ac->m_DekaGauge <= t.m_Pos + halfSpan) {
                        if (t.m_Type == 1) {
                            t.m_State = 3;
                            t.m_Hit = 1;
                        } else {
                            ac->m_DekaStep = 5;
                            ac->m_DekaDispStep = 5;
                            ac->m_DekaStarStoneStep = 8;
                            ac->m_DekaResult = 0;
                            t.m_Hit = 2;
                            snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                            ac->m_DekaGaugeSe.clear();
                        }
                        hitWindow = true;
                        break;
                    }
                    if (ac->m_DekaGauge < t.m_Pos - halfSpan) {
                        ac->m_AttackAC = 30;
                        ac->m_ResultAC = 1;
                    }
                }
            }
            if (!hitWindow) {
                for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
                    SacDekaTiming& t = ac->m_DekaTimings[order[i]];
                    if (t.m_State == 2 && t.m_Type == 1) {
                        ac->m_DekaStep = 5;
                        ac->m_DekaDispStep = 5;
                        t.m_Hit = 2;
                        snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                        ac->m_DekaGaugeSe.clear();
                        if (ac->m_ResultAC == 0) {
                            ac->m_ResultAC = 2;
                            ac->m_AttackAC = 30;
                        }
                        break;
                    }
                }
            }
        }
        break;
    case 4: {
        // The gauge drops back in for the next round.
        f32 wait = ac->m_DekaWait - pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaWait = wait < 0.0f ? 0.0f : wait;
        ac->m_DekaGaugeDY = IntplValue(-40.0f, 0.0f, 0, static_cast<s32>(30.0f - ac->m_DekaWait), 30, false);
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaStep = 3;
            ac->m_DekaDispStep = 3;
        }
        break;
    }
    case 5: {
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaWait = 80.0f;
        }
        ac->m_DekaWait -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaStep = 6;
            ac->m_DekaDispStep = 6;
        }
        break;
    }
    }

    // The gauge's display: it slides in from the left, shows, blinks and slides out.
    switch (ac->m_DekaDispStep) {
    case 1:
        ac->m_DekaDispStep = 2;
        ac->m_DekaDispFrame = 0.0f;
        ac->m_DekaDispWidth = 500.0f;
        ac->m_DekaDispAlpha = 0xff;
        ac->m_DekaDispPos = math::Vec4(-1000.0f, 100.0f, 0.0f, 0.0f);
        // fall through
    case 2:
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispPos.set_x(IntplValue(-1000.0f, 0.0f, 4, static_cast<s32>(ac->m_DekaDispFrame), 30, false));
        if (ac->m_DekaDispFrame >= 30.0f) {
            ac->m_DekaDispStep = 3;
            ac->m_DekaDispFrame = 0.0f;
        }
        break;
    case 3:
        ac->m_DekaDispFrame = 0.0f;
        break;
    case 5:
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispAlpha = static_cast<s32>(ac->m_DekaDispFrame) % 12 > 5 ? 0xff : 0;
        if (ac->m_DekaDispFrame >= 80.0f) {
            ac->m_DekaDispStep = 6;
            ac->m_DekaDispFrame = 0.0f;
            ac->m_DekaDispAlpha = 0xff;
        }
        break;
    case 6:
        ac->m_DekaDispStep = 7;
        break;
    case 7:
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispPos.set_x(IntplValue(0.0f, -1000.0f, 4, static_cast<s32>(ac->m_DekaDispFrame), 30, false));
        if (static_cast<s32>(ac->m_DekaDispFrame) >= 30) {
            ac->m_DekaDispStep = 3;
            ac->m_DekaDispFrame = 0.0f;
        }
        break;
    }

    for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
        SacDekaTiming& t = g_BattleWork->m_AC->m_DekaTimings[i];
        switch (t.m_State) {
        case 0:
            t.m_Type = 0;
            break;
        case 2:
            t.m_DispOffset = 0.0f;
            t.m_DispOffset1 = 0.0f;
            t.m_DispOffset2 = 0.0f;
            t.m_DispOffset3 = 0.0f;
            t.m_Alpha = 0xff;
            break;
        case 3:
            t.m_State = 4;
            t.m_SubState = 0;
            t.m_Alpha = 0xff;
            break;
        }
    }

    static const s32 s_Wobble[] = {1, 2, 0, 2, 3, 1, 3, 4, 2, 4, 5};
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    switch (ac->m_DekaStarStoneStep) {
    case 1:
        ac->m_DekaStarStoneStep = 2;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaYuka = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 0, false);
        ac->m_DekaStarStonePos.set_x(mario->m_Position.get_x() + 0.0f);
        ac->m_DekaStarStonePos.set_y(mario->m_Position.get_y());
        ac->m_DekaStarStonePos.set_z(mario->m_Position.get_z());
        ac->m_DekaStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        {
            f32 x = mario->m_Position.get_x() + 0.0f;
            f32 y = mario->m_Position.get_y() + mario->m_StatusMg * mario->m_Height + 37.0f;
            f32 z = mario->m_Position.get_z();
            ac->m_DekaStarStonePos = math::Vec3(x, y, z);
            ac->m_DekaStarStoneScale = math::Vec3(0.0f, 0.0f, 1.0f);
            ac->m_DekaStarStoneEnd = math::Vec3(x, y + 50.0f, z - 1.0f);
            ac->m_DekaStarStoneStart = math::Vec3(x, y, z);
        }
        // fall through
    case 2: {
        ac->m_DekaStarStoneFrame += pouch::g_PouchData->fieldTimeStep;
        s32 frame = static_cast<s32>(ac->m_DekaStarStoneFrame);
        if (frame <= 100) {
            ac->m_DekaStarStonePos.set_x(
                IntplValue(ac->m_DekaStarStoneStart.get_x(), ac->m_DekaStarStoneEnd.get_x(), 0, frame, 100, false));
            ac->m_DekaStarStonePos.set_y(
                IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), 0,
                           static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false));
            ac->m_DekaStarStonePos.set_z(
                IntplValue(ac->m_DekaStarStoneStart.get_z(), ac->m_DekaStarStoneEnd.get_z(), 0,
                           static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false));
            f32 s = IntplValue(0.0f, 2.0f, 0, static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false);
            ac->m_DekaStarStoneScale.set_x(s);
            ac->m_DekaStarStoneScale.set_y(s);
        } else {
            ac->m_DekaStarStonePos = ac->m_DekaStarStoneEnd;
            ac->m_DekaStarStoneScale.Set(2.0f, 2.0f, 1.0f);
        }
        ac->m_DekaStarStoneRot.set_y(
            IntplValue(0.0f, 2160.0f, 4, static_cast<s32>(ac->m_DekaStarStoneFrame), 120, false));
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 120) {
            math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
            ac->m_DekaStarSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Dekaku_Star_Fall",
                                                pos.get_x(), pos.get_y(), pos.get_z(),
                                                snd::Fade(0.0f), 0.0f, 1.0f);
            ac->m_DekaStarStoneStep = 3;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneStart = ac->m_DekaStarStonePos;
            ac->m_DekaStarStoneEnd = math::Vec3(-100.0f, 30.0f, 50.0f);
        }
        break;
    }
    case 3: {
        f32 frame = ac->m_DekaStarStoneFrame + pouch::g_PouchData->fieldTimeStep;
        if (frame > 60.0f) {
            frame = 60.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        ac->m_DekaStarStonePos.set_x(
            IntplValue(ac->m_DekaStarStoneStart.get_x(), ac->m_DekaStarStoneEnd.get_x(), 4,
                       static_cast<s32>(frame), 60, false));
        ac->m_DekaStarStonePos.set_y(
            IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), 4,
                       static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false));
        ac->m_DekaStarStonePos.set_z(
            IntplValue(ac->m_DekaStarStoneStart.get_z(), ac->m_DekaStarStoneEnd.get_z(), 4,
                       static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false));
        f32 es = IntplValue(1.0f, 2.0f, 0, static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false);
        GetStarEffect(ac->m_DekaYuka.get())->m_Scale.Set(es, es, 1.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 60) {
            ac->m_DekaStarStoneStep = 4;
            ac->m_DekaStarStoneFrame = 0.0f;
            GetStarEffect(ac->m_DekaYuka.get())->m_Scale.Set(2.0f, 2.0f, 1.0f);
        }
        break;
    }
    case 6: {
        static const char* const s_GrowSe[] = {
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow1",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow2",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow3",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow4",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow5",
        };
        ac->m_DekaStarStoneStep = 7;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaStarScaleStart = ac->m_DekaStarStoneScale.get_x();
        ac->m_DekaStarScaleEnd = ac->m_DekaStarScaleStart + 1.0f;
            math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
            ac->m_DekaStarGrowSe = snd::se::PlayPos("", s_GrowSe[ac->m_DekaStarGrowCount],
                                                pos.get_x(), pos.get_y(), pos.get_z(),
                                                snd::Fade(0.0f), 0.0f, 1.0f);
        ac->m_DekaStarGrowCount++;
    }
        // fall through
    case 7: {
        f32 frame = ac->m_DekaStarStoneFrame + pouch::g_PouchData->fieldTimeStep;
        if (frame > 43.0f) {
            frame = 43.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        f32 s = IntplValue(ac->m_DekaStarScaleStart, ac->m_DekaStarScaleEnd, 4,
                           s_Wobble[static_cast<s32>(frame) / 4], 5, false);
        ac->m_DekaStarStoneScale.set_x(s);
        ac->m_DekaStarStoneScale.set_y(s);
        if (ac->m_DekaStarGrowCount < 3) {
            f32 es = (s + s) * 0.45f;
            GetStarEffect(ac->m_DekaYuka.get())->m_Scale.Set(es, es, 1.0f);
        }
        ac->m_DekaStarStonePos.set_y((ac->m_DekaStarStoneScale.get_y() - 2.0f) * 12.5f + 30.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 43) {
            ac->m_DekaStarStoneStep = 5;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneScale.set_x(ac->m_DekaStarScaleEnd);
            ac->m_DekaStarStoneScale.set_y(ac->m_DekaStarScaleEnd);
            s32 excess = ac->m_DekaStarGrowCount - 2;
            if (excess < 0) {
                excess = 0;
            }
            f32 es = (ac->m_DekaStarScaleEnd - static_cast<f32>(excess)) * 2.0f * 0.45f;
            GetStarEffect(ac->m_DekaYuka.get())->m_Scale.Set(es, es, 1.0f);
        }
        break;
    }
    case 8:
        ac->m_DekaStarStoneStep = 9;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaStarScaleStart = ac->m_DekaStarStoneScale.get_x();
        ac->m_DekaStarScaleEnd = 2.0f;
        // fall through
    case 9: {
        f32 frame = ac->m_DekaStarStoneFrame + pouch::g_PouchData->fieldTimeStep;
        if (frame > 43.0f) {
            frame = 43.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        f32 s = IntplValue(ac->m_DekaStarScaleStart, ac->m_DekaStarScaleEnd, 4,
                           s_Wobble[static_cast<s32>(frame) / 4], 5, false);
        ac->m_DekaStarStoneScale.set_x(s);
        ac->m_DekaStarStoneScale.set_y(s);
        ac->m_DekaStarStonePos.set_y((s - 2.0f) * 12.5f + 30.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 43) {
            ac->m_DekaStarStoneStep = 5;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneScale.set_x(ac->m_DekaStarScaleEnd);
            ac->m_DekaStarStoneScale.set_y(ac->m_DekaStarScaleEnd);
        }
        break;
    }
    case 10:
        ac->m_DekaStarStoneStep = 11;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaQuakeCount = 0;
        ac->m_DekaStarStoneVel.set_y(5.0f);
        ac->m_DekaStarStoneEnd.set_y(ac->m_DekaStarStonePos.get_y());
        snd::se::Play("", "SE_BTL_CMN_Sp_Dekaku_Quake_Start", snd::Fade(0.0f), 0.0f, 1.0f);
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "EffectSacOpen", 0, "EffectSacOpen", 0);
        // fall through
    case 11: {
        f32 left = pouch::g_PouchData->fieldTimeStep;
        while (left > 0.0f) {
            f32 step = fmaxf(left, 1.0f);
            left -= step;
            ac->m_DekaStarStonePos.set_y(ac->m_DekaStarStonePos.get_y() + ac->m_DekaStarStoneVel.get_y() * step);
            ac->m_DekaStarStoneVel.set_y(ac->m_DekaStarStoneVel.get_y() - 0.5f * step);
        }
        if (ac->m_DekaStarStonePos.get_y() < ac->m_DekaStarStoneEnd.get_y()) {
            if (ac->m_DekaQuakeCount == 0) {
                s32 floorIdx = g_BattleWork->m_StageWork->findObject("floor");
                if (floorIdx >= 0) {
                    static const char* const s_DokkanAnimes[] = {
                        "C1_Special_Dokkan1",
                        "C1_Special_Dokkan2",
                        "C1_Special_Dokkan3",
                        "C1_Special_Dokkan4",
                        "C1_Special_Dokkan5",
                        "C1_Special_Dokkan6",
                    };
                    mobj::Mobj* floor = g_BattleWork->m_StageWork->m_Objects[floorIdx].m_Mobj.get();
                    floor->changeAnime(s_DokkanAnimes[ac->m_DekaResult], 0.0f, 2, true, false);
                    floor->changeAnime("C2", 0.0f, 0, true, false);
                }
            }
            ac->m_DekaQuakeCount++;
            {
                static const f32 s_ShakeAmts[] = {1.0f, 1.3f, 2.0f, 2.6f, 3.3f, 3.8f};
                BattleCamera* camera = g_BattleWork->m_Camera;
                if (camera->m_PriLimit < 1) {
                    camera->m_ShakeH1 = 0.0f;
                    camera->m_ShakeTypeH = 0;
                    u32 flags = camera->m_Flags;
                    camera->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
                    camera->m_ShakeFrameH = 20;
                    camera->m_ShakeCountH = 20.0f;
                    camera->m_ShakeH0 = s_ShakeAmts[ac->m_DekaResult] * ac->m_DekaQuakeCount;
                    if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
                        pouch::g_PouchData->cameraShake[0] = 0;
                    }
                }
            }
            {
                static const char* const s_QuakeSe[] = {
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv1",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv2",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv3",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv4",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv5",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv6",
                };
                snd::se::Play("", s_QuakeSe[ac->m_DekaResult], snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (ac->m_DekaQuakeCount >= 6) {
                ac->m_DekaStarStoneStep = 12;
                ac->m_DekaStarStoneFrame = 30.0f;
                ac->m_DekaStarStoneStart = ac->m_DekaStarStonePos;
                ac->m_DekaStarStoneEnd = ac->m_DekaStarStoneStart;
                ac->m_DekaStarStoneEnd.set_y(ac->m_DekaStarStoneEnd.get_y() + 40.0f);
            } else {
                f32 bounce = ac->m_DekaQuakeCount * 4.0f + 20.0f;
                ac->m_DekaStarStonePos.set_y(ac->m_DekaStarStoneEnd.get_y());
                ac->m_DekaStarStoneVel.set_y((bounce * bounce * 0.5f) / (bounce + bounce));
            }
        }
        break;
    }
    case 12: {
        f32 frame = ac->m_DekaStarStoneFrame - pouch::g_PouchData->fieldTimeStep;
        if (frame < 0.0f) {
            frame = 0.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        ac->m_DekaStarStonePos.set_y(
            IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), 4,
                       30 - static_cast<s32>(frame), 30, false));
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) <= 0) {
            if (unit::Model* yuka = ac->m_DekaYuka.get()) {
                yuka->changeAnime("C1_Hidden_C2", 0.0f, 1, false, false);
                item::SetOriginalOpacityFade(yuka);
            }
            GetStarEffect(ac->m_DekaYuka.get())->kill();
            ac->m_DekaStarStoneStep = 13;
            ac->m_DekaStarStoneFrame = 0.0f;
        }
        break;
    }
    case 13: {
        f32 frame = ac->m_DekaStarStoneFrame + pouch::g_PouchData->fieldTimeStep;
        if (frame > 30.0f) {
            frame = 30.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        IntplValue(255.0f, 0.0f, 0, static_cast<s32>(frame), 30, false);
        s32 floorIdx = g_BattleWork->m_StageWork->findObject("floor");
        if (floorIdx >= 0) {
            mobj::Mobj* floor = g_BattleWork->m_StageWork->m_Objects[floorIdx].m_Mobj.get();
            if (floor->isAnimeEnd(2)) {
                floor->changeAnime("C1", 0.0f, 0, true, false);
            }
        }
        break;
    }
    }

    if (unit::Model* yuka = ac->m_DekaYuka.get()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        yuka->m_Position = pos;
        yuka->m_2ndRot = ac->m_DekaStarStoneRot;
        yuka->m_Scale.Set(ac->m_DekaStarStoneScale.get_x() * 1.5f, ac->m_DekaStarStoneScale.get_x() * 1.5f, 1.0f);
    }
    if (ac->m_DekaStarSe.isValid()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        snd::se::SetPos(ac->m_DekaStarSe, pos.get_x(), pos.get_y(), pos.get_z());
    }
    if (ac->m_DekaStarGrowSe.isValid()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        snd::se::SetPos(ac->m_DekaStarGrowSe, pos.get_x(), pos.get_y(), pos.get_z());
    }

    SacDekaWave* wave = *g_BattleWork->m_AC->m_DekaWave;
    s32 floorIdx = g_BattleWork->m_StageWork->findObject("floor");
    if (floorIdx >= 0) {
        StageObject& floorObj = g_BattleWork->m_StageWork->m_Objects[floorIdx];
        gfx::models::DefaultObj* obj = floorObj.m_Mobj->m_ModelLoads.m_Model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
        for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX; i++) {
            char name[256];
            sprintf(name, "Lct_Floor%d", i + 1);
            math::Vec3 lctPos = floorObj.m_Mobj->getLocatorWorldPos(name);
            wave->m_PrevPoints[i] = wave->m_Points[i];
            wave->m_PrevPoints[i].set_w(0.0f);
            f32 scale = ui::g_DispScale;
            f32 y = (lctPos.get_y() >= 0.1f ? lctPos.get_y() : 0.0f) / scale * 1.5f;
            if (y > 1.0f) {
                y += 5.0f;
            }
            wave->m_Points[i] = math::Vec4(lctPos.get_x() / scale, y, lctPos.get_z() / scale, 0.0f);
        }
    }

    s32 hitIdx = 0;
    for (s32 id = 0; id < BTLUNIT_MAX; id++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[id];
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
            continue;
        }
        unit->m_UnitFlags |= unit::UNITFLAG_DekaBounding;
        unit->m_RotateOffset = unit->m_RotateOffsetCenter;
        bool isWanwan =
            unit->m_Kind == "UNITKIND_ENEMY_WANWAN" || unit->m_Kind == "UNITKIND_ENEMY_BURST_WANWAN";

        math::Vec3 savedPos = unit->m_Position;
        f32 clampedX = savedPos.get_x() <= 0.0f ? 0.0f : savedPos.get_x();
        clampedX = clampedX < 250.0f ? clampedX : 250.0f;

        f32 left = pouch::g_PouchData->fieldTimeStep;
        while (left > 0.0f) {
            f32 step = fminf(left, 1.0f);
            ac->m_DekaEnemyVel[hitIdx].set_y(ac->m_DekaEnemyVel[hitIdx].get_y() - 1.25f * step);

            f32 maxWaveY = 0.0f;
            for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX; i++) {
                if (wave->m_Points[i].get_y() > maxWaveY) {
                    maxWaveY = wave->m_Points[i].get_y();
                }
            }
            s32 maxWaveInt = static_cast<s32>(maxWaveY);

            f32 segW = 1.1200008f / ui::g_DispScale;
            f32 startX = -17.35f / ui::g_DispScale;
            for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX - 1; i++) {
                f32 x0 = segW * i + startX;
                f32 x1 = segW + x0;
                if (clampedX >= x0 && clampedX < x1) {
                    f32 t = (clampedX - x0) / segW;
                    f32 waveY = (wave->m_Points[i + 1].get_y() - wave->m_Points[i].get_y()) * t +
                                wave->m_Points[i].get_y();
                    f32 unitY = unit->m_Position.get_y();
                    if (unitY >= waveY) {
                        if (ac->m_DekaEnemyIdleTime[hitIdx] > 30.0f) {
                            ac->m_DekaEnemyBounce[hitIdx] = false;
                        }
                        continue;
                    }
                    if ((unit->m_Attribute & unit::UNITATTR_Ceil) && waveY < 120.0f) {
                        break;
                    }
                    f32 dy = (wave->m_Points[i].get_y() - wave->m_PrevPoints[i].get_y()) * 0.25f;
                    dy = dy < 0.0f ? 0.0f : dy;
                    if (dy <= 0.0f) {
                        continue;
                    }
                    if (ac->m_DekaEnemyVel[hitIdx].get_y() < 0.0f) {
                        ac->m_DekaEnemyVel[hitIdx].set_y(0.0f);
                    }
                    if (!(unit->m_Attribute & 0x80)) {
                        unit->m_Rotate.set_z(0.0f);
                    }
                    ac->m_DekaEnemyRotVel[hitIdx] = 0.0f;

                    bool skipLift = false;
                    s32 res = ac->m_DekaResult;
                    if (res <= 1) {
                        if ((unit->m_Attribute & unit::UNITATTR_Ceil) ||
                            ((unit->m_Attribute & unit::UNITATTR_Fly) &&
                             (unit->getBodyParts()->m_Attribute & unit::PARTSATTR_HammerScopeOff))) {
                            skipLift = true;
                        }
                    } else if (res <= 3) {
                        if (unit->m_Attribute & unit::UNITATTR_Ceil) {
                            skipLift = true;
                        }
                    }
                    if (skipLift) {
                        ac->m_DekaEnemyVel[hitIdx].set_y(0.0f);
                    } else {
                        unit->m_Position.set_y(waveY + 0.0f);
                        ac->m_DekaEnemyVel[hitIdx].set_y(ac->m_DekaEnemyVel[hitIdx].get_y() + (dy * 0.5f) * step);
                    }
                    if ((unit->m_Position.get_y() + ac->m_DekaEnemyVel[hitIdx].get_y() * step) - unitY > 4.0f) {
                        if (!ac->m_DekaEnemyBounce[hitIdx]) {
                            ac->m_DekaEnemyHit[hitIdx] = true;
                            ac->m_DekaEnemyBounce[hitIdx] = true;
                        }
                        if (ac->m_DekaEnemyHit[hitIdx]) {
                            ac->m_DekaEnemyHit[hitIdx] = false;
                            f32 vol = IntplValue(0.2f, 1.0f, 0, maxWaveInt, 200, false);
                            unit->getBodyParts()->playSe("SE_BTL_CMN_Sp_Dekaku_Quake_Hit", 0.0f, vol, 0.0f);
                            ac->m_DekaEnemyIdleTime[hitIdx] = 0.0f;
                            unit::UNITPARTS* body = unit->getBodyParts();
                            if (isWanwan) {
                                body->m_Position.set_y(waveY + 0.0f);
                            }
                            if (body->m_Attribute & (unit::PARTSATTR_MirageBody | unit::PARTSATTR_Invincible)) {
                                continue;
                            }
                            s32 turn, power;
                            bool untouchable = body->m_DefenceAttr[unit::DEFENCE_NORMAL] == 2;
                            if (!((unit->m_KindBase == "UNITKIND_ENEMY_BLACK_PEACH" ||
                                   unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
                                   unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
                                   unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
                                   unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI") &&
                                  untouchable) &&
                                unit->m_KindBase != "UNITKIND_ENEMY_IRON_SINEMON" &&
                                unit->m_KindBase != "UNITKIND_ENEMY_IRON_SINEMON2" &&
                                unit->m_KindBase != "UNITKIND_ENEMY_FAKER_MARIO_GRA" &&
                                !(unit->m_KindBase == "UNITKIND_ENEMY_PRINCE_MASH" && untouchable) &&
                                !(unit->m_KindBase == "UNITKIND_ENEMY_BATTEN_LEADER" && untouchable) &&
                                unit->m_KindBase != "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN") {
                                if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                                    unit->getStatus(STATUS_DEAD, &turn, &power);
                                    if (turn == 0 && !(unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC)) {
                                        unit->getStatus(STATUS_FREEZE, &turn, &power);
                                        if (turn == 0) {
                                            unit->getStatus(STATUS_STAN, &turn, &power);
                                            if (turn == 0) {
                                                unit->getStatus(STATUS_SLEEP, &turn, &power);
                                                if (turn == 0) {
                                                    unit->changePoseType(POSETYPE_DMG_DEFAULT);
                                                    if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN") {
                                                        unit::BTLUNIT* queen =
                                                            static_cast<u32>(unit->m_Id) < BTLUNIT_MAX
                                                                ? g_BattleWork->m_Units[unit->m_Id]
                                                                : nullptr;
                                                        if (queen != nullptr) {
                                                            if (unit::UNITPARTS* head = queen->getParts(2)) {
                                                                unit::ChangePose(head, "N_Head_DamageA1", 0.0f, 3, false);
                                                                head->changePoseCh(1, "N_Face_DamageA1", false);
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                            math::Vec3 effPos(clampedX * ui::g_DispScale,
                                              unit->m_Position.get_y() * ui::g_DispScale,
                                              unit->m_Position.get_z() * ui::g_DispScale);
                            effect::Entry(1.0f, g_BattleWork->m_EffectManager, "star", "Eff_CMN_FLD_Star_Norotate",
                                          effPos, math::Vec3(0.0f, 0.0f, 0.0f));
                            if (!(unit->m_Attribute & unit::UNITATTR_NoSpin) &&
                                !(unit->m_Attribute & unit::UNITATTR_Corpse) &&
                                !(unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC)) {
                                unit->getStatus(STATUS_DEAD, &turn, &power);
                                if (turn == 0) {
                                    ac->m_DekaEnemyRotVel[hitIdx] = 20.0f;
                                    if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                                        ac->m_DekaEnemyRotVel[hitIdx] = -ac->m_DekaEnemyRotVel[hitIdx];
                                    }
                                }
                            }
                        }
                    }
                }
            }
            unit->m_Position.set_x(savedPos.get_x());
            unit->m_Position.set_x(savedPos.get_x() + ac->m_DekaEnemyVel[hitIdx].get_x() * step);
            unit->m_Position.set_y(unit->m_Position.get_y() + ac->m_DekaEnemyVel[hitIdx].get_y() * step);
            unit->m_Position.set_z(unit->m_Position.get_z() + ac->m_DekaEnemyVel[hitIdx].get_z() * step);
            if (isWanwan) {
                unit::UNITPARTS* body = unit->getBodyParts();
                body->m_Position.set_y(body->m_Position.get_y() + ac->m_DekaEnemyVel[hitIdx].get_y() * step);
            }
            if (!(unit->m_Attribute & 0x80)) {
                unit->m_RotateOffsetCenter.set_y(unit->m_Height * unit->m_StatusMg * 0.5f);
                unit->m_Rotate.set_z(unit->m_Rotate.get_z() + ac->m_DekaEnemyRotVel[hitIdx] * step);
            }
            ac->m_DekaEnemyIdleTime[hitIdx] += step;
            left -= step;
        }
        if (unit->m_Position.get_y() <= unit->m_HomePosition.get_y()) {
            unit->m_Position.set_y(unit->m_HomePosition.get_y());
            unit->m_RotateOffsetCenter.set_y(0.0f);
            ac->m_DekaEnemyVel[hitIdx].set_y(0.0f);
            s32 turn, power;
            if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn == 0) {
                    unit->m_Rotate.set_z(0.0f);
                    ac->m_DekaEnemyRotVel[hitIdx] = 0.0f;
                }
            }
            unit->m_UnitFlags &= ~unit::UNITFLAG_DekaBounding;
        }
        if (isWanwan) {
            unit::UNITPARTS* body = unit->getBodyParts();
            if (body->m_Position.get_y() <= body->m_HomePosition.get_y()) {
                body->m_Position.set_y(body->m_HomePosition.get_y());
            }
        }
        ac->m_DekaHitUnits[hitIdx++] = unit->m_Id;
    }
    for (s32 i = hitIdx; i < SAC_DEKA_ENEMY_MAX; i++) {
        ac->m_DekaHitUnits[i] = -1;
    }
    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
