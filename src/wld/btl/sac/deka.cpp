// The Deka (Power Lift) special move (unit ui/hud_3): the GameCube release's sac_deka.c.

#include <string.h>

#include "as/variable.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIDeka* Manager::getUI<UIDeka>() {
    return DynamicCast<UIDeka>(m_UIs[UI_INDEX_DEKA].get());
}

}  // namespace ui

namespace sac {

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
                if (pos < limit) {
                    limit = pos;
                }
                t.m_Pos = limit;
            } else {
                t.m_State = 0;
            }
        }
        // Their order along the gauge.
        s32 idx[SAC_DEKA_TIMING_MAX];
        f32 pos[SAC_DEKA_TIMING_MAX];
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
            if (share < diff) {
                cur = share + prev + math::Randf(diff - share);
                t.m_Pos = cur;
            } else if (diff < minGap) {
                cur = minGap + prev + math::Randf(share);
                t.m_Pos = cur;
            }
            prev = cur;
        }
        if (ac->m_DekaTimings[idx[n - 2]].m_Pos < last.m_Pos - minGap) {
            return;
        }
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
        // TODO: the first call (0x71004c7020-0x71004c75b0): clears the deka work from 0x2600 to
        // 0x2840 (handles at 0x2640/0x2650/0x2668, 0x10e bytes at 0x26c0), m_DekaGaugeSe,
        // stores `arg` in m_DekaArg, takes a free slot of the battle's pool at 0x710254cc30
        // (0x800 entries of 0x20 bytes; a new 0x4c0-byte SacDekaWave from the heap, the slot's
        // state set to 2) into m_DekaWave and spreads its 38 points across the screen
        // (x = (i * 1.12 - 17.35) / ui::g_DispScale, both copies).
        ac->m_DekaGaugeSe.clear();
        ac->m_DekaArg = arg;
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
        ac->m_DekaGaugeLen = GetParam("SAC_DEKA_TOTAL_TIME");
        ac->m_DekaWait = GetParam("SAC_DEKA_WAIT_FRAME") + 30.0f;
        DekaCreateTiming();
        ac->m_DekaDispStep = 1;
        // fall through
    case 2: {
        f32 wait = ac->m_DekaWait - pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaWait = wait <= 0.0f ? 0.0f : wait;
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
            f32 gauge = ac->m_DekaGauge +
                        pouch::g_PouchData->fieldTimeStep * (static_cast<f32>(result) * 0.1f + 0.8f);
            if (len < gauge) {
                gauge = len;
            }
            ac->m_DekaGauge = gauge;
            snd::se::SetPitch(ac->m_DekaGaugeSe,
                              (gauge * 4096.0f / len + static_cast<f32>(result) * 683.0f) * (1.0f / 8192.0f),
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
                // FIXME: main sets the event's first local work variable inline (it releases a
                // CScriptAny or a string value first); check the value (nice + 1).
                event.getLW_Var(0).setInt(nice + 1);
                if (ac->m_DekaRound < 6) {
                    // The next round, with more buttons.
                    ac->m_DekaStep = 4;
                    ac->m_DekaDispStep = 4;
                    ac->m_DekaGaugeDY = -40.0f;
                    ac->m_DekaWait = GetParam("SAC_DEKA_WAIT_FRAME") + 30.0f;
                    DekaCreateTiming();
                } else {
                    ac->m_DekaStep = 6;
                    ac->m_DekaDispStep = 7;
                }
                ac->m_AttackAC = 30;
                ac->m_ResultAC = 3;
            }
        }
        // TODO: the presses on the timings (0x71004c7a88-0x71004c8a20): each of
        // m_DekaTimings (SAC_DEKA_TIME_SPAN wide) is hit or missed as the gauge passes it, and
        // their displays move.
        break;
    case 4: {
        // The gauge drops back in for the next round.
        f32 wait = ac->m_DekaWait - pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaWait = wait <= 0.0f ? 0.0f : wait;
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

    // TODO: the rest (0x71004c8bb0-0x71004cafa0): the timings' display steps (m_DekaTimings'
    // states 0, 2 and 3 for each), the star stone (m_DekaStarStoneStep 1 to 13:
    // SE_BTL_CMN_Sp_Dekaku_Star_Fall, the star's fall, SE_BTL_CMN_Sp_Dekaku_Quake_Start, the
    // "EffectSacOpen" event, the wave over the "floor" map parts and m_DekaWave's points), the
    // quake's hits (the enemies but the untouchable bosses, the Clefts and the stand-ins, as in
    // bakuGameEnemySurprise; UNITKIND_ENEMY_WANWAN and _BURST_WANWAN; the Shadow Queen's head;
    // SE_BTL_CMN_Sp_Dekaku_Quake_Hit) and the "star" effect "Eff_CMN_FLD_Star_Norotate".
    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
