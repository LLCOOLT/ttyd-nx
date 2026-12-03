// The stick gauge action command (unit ui/hud, entry 5 of the action command table at
// 0x7100ecefe0).

#include <cmath>
#include <cstring>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_gauge_timing.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100472710
template <>
UIGaugeTiming* Manager::getUI<UIGaugeTiming>() {
    return DynamicCast<UIGaugeTiming>(m_UIs[UI_INDEX_GAUGE_TIMING].get());
}

}  // namespace ui

namespace ac {

namespace {

const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

inline f32 WrapDeg(f32 angle) {
    f32 r = std::fmod(angle, 360.0f);
    if (r < 0.0f) {
        r += 360.0f;
        if (r >= 360.0f) {
            r = 0.0f;
        }
    }
    return r;
}

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100471db0
s32 GaugeTimingMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0:
        ac->m_Timer = 99;
        ac->m_StickTime = 0.0f;
        ac->m_StickPauseTime = 0.0f;
        ac->m_StickLoopCount = 0;
        ac->m_Result = 1;
        ac->m_StickFillTime = 0.0f;
        ac->m_StickMaxFrames = ac->m_Params[1];
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[1] = 0;
        ac->m_ResultAC = 0;
        ac->m_StickHeld = false;
        ac->m_StickReleasedEarly = false;
        ac->m_StickSound.clear();
        for (s32 i = 0; i < 10; i++) {
            ac->m_StickGaugeLog[i] = 0.0f;
        }
        if (ac->m_Params[0] == 2) {
            ac->m_StickStep = 0;
            ac->m_StickReleased = 0;
            ac->m_StickKey = BTLPAD_STICK_LEFT;
        } else {
            ac->m_StickKey = ac->m_Params[0] == 0 ? BTLPAD_TRIGGERRIGHT : BTLPAD_A;
            ac->m_StickStep = 1;
            ac->m_StickReleased = 1;
            ac->m_OutputParams[0] = 1;
        }
        if (ac->m_Params[2] == 1) {
            ac->m_Params[4] &= ~1;
        } else {
            ac->m_StickGauge = 50.0f;
        }
        g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming>()->start();
        return 1;
    case 100: {
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            ac->m_StickAutoResult = dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE ? 1 : 0;
            ac->m_Delay = 30.0f;
            ac->m_Timer = 1002;
            return 1;
        }
        ac->m_Timer = ac->m_StickReleased == 0 ? 1000 : 1001;
    }
        // fallthrough
    case 1000:
    case 1001: {
        ac->m_StickTime += FrameStep();
        if (ac->m_StickStep == 1) {
            if (ac->m_StickReleased != 0) {
                if ((g_BtlPads[0].m_Hold[0] & ac->m_StickKey) && (g_BtlPads[0].m_Trigger[0] & ac->m_StickKey)) {
                    ac->m_StickStep = 2;
                }
            } else {
                if (!(g_BtlPads[0].m_Hold[0] & ac->m_StickKey) && (g_BtlPads[0].m_Up[0] & ac->m_StickKey)) {
                    ac->m_StickStep = 2;
                }
            }
        } else if (ac->m_StickStep == 0 && ac->m_StickReleased == 0) {
            if (g_BtlPads[0].m_Hold[0] & ac->m_StickKey) {
                ac->m_StickStep = 1;
                ac->m_Timer = 1001;
                ac->m_StickTime = 0.0f;
                ac->m_OutputParams[0] = 1;
            }
        }

        if (ac->m_Timer == 1000) {
            if (ac->m_StickTime > 120.0f) {
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_StickGauge = 0.0f;
                ac->m_Timer = 1003;
                ac->m_OutputParams[0] = 2;
                return 1;
            }
        } else {
            if (static_cast<s32>(ac->m_StickTime) > ac->m_StickMaxFrames) {
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_Timer = 1003;
                return 1;
            }
        }

        f32 prevDeg = WrapDeg(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4]));
        if (ac->m_StickPauseTime <= 0.0f) {
            ac->m_StickFillTime += FrameStep();
        }

        f32 gauge = ac->m_StickGauge;
        if (ac->m_Params[2] == 0) {
            if (ac->m_StickPauseTime > 0.0f) {
                ac->m_StickPauseTime -= FrameStep();
                if (ac->m_StickPauseTime <= 0.0f) {
                    memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
                    ac->m_StickGauge = 0.0f;
                    ac->m_StickGaugeLog[9] = 0.0f;
                    ac->m_StickHeld = false;
                    ac->m_OutputParams[1] = 0;
                    goto check_step;
                }
            } else {
                gauge = ac->m_StickFillTime * (static_cast<f32>(ac->m_Params[4]) / 100.0f) + 50.0f;
                ac->m_StickGauge = gauge;
                if (ac->m_Flag & 1) {
                    s32 ig = static_cast<s32>(gauge);
                    if (ac->m_Flag & 2) {
                        s32 loops = ig / 100;
                        if (loops > ac->m_StickLoopCount) {
                            ac->m_StickLoopCount = loops;
                            ac->m_StickGauge = 0.0f;
                            ac->m_StickHeld = false;
                            ac->m_StickPauseTime = 15.0f;
                            gauge = 0.0f;
                            goto check_step;
                        }
                    }
                    gauge = static_cast<f32>(ig % 100);
                    ac->m_StickGauge = gauge;
                }
            }
            memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
            ac->m_StickGaugeLog[9] = gauge;
            f32 half = static_cast<f32>(ac->m_Params[5]) * 0.5f;
            s32 count = ac->m_Params[6] < 10 ? ac->m_Params[6] : 10;
            if (count == 0) {
                if (std::fabs(gauge - 50.0f) <= half) {
                    ac->m_StickHeld = true;
                } else {
                    ac->m_StickHeld = false;
                }
            } else if (count >= 1) {
                for (s32 i = 0; i < count; i++) {
                    if (std::fabs(ac->m_StickGaugeLog[9 - i] - 50.0f) <= half) {
                        ac->m_StickHeld = true;
                        break;
                    }
                    ac->m_StickHeld = false;
                }
            }
        } else if (ac->m_Params[2] == 1) {
            f32 deg = WrapDeg(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4]));
            if (static_cast<s32>(prevDeg) / 90 != static_cast<s32>(deg) / 90) {
                ac->m_StickFillTime = static_cast<f32>(static_cast<s32>(deg) / 90 * 90);
            }
            if (deg <= 90.0f) {
                gauge = IntplValue(0.0f, 100.0f, 0, static_cast<s32>(deg), 90, false);
            } else if (deg <= 180.0f) {
                gauge = IntplValue(100.0f, 0.0f, 0, static_cast<s32>(deg - 90.0f), 90, false);
            } else if (deg <= 270.0f) {
                gauge = IntplValue(0.0f, -100.0f, 0, static_cast<s32>(deg - 180.0f), 90, false);
            } else {
                gauge = IntplValue(-100.0f, 0.0f, 0, static_cast<s32>(deg - 270.0f), 90, false);
            }
            ac->m_StickGauge = gauge;
            if (ac->m_StickPauseTime > 0.0f) {
                ac->m_StickPauseTime -= FrameStep();
                if (ac->m_StickPauseTime <= 0.0f) {
                    memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
                    ac->m_StickGauge = 0.0f;
                    ac->m_StickGaugeLog[9] = 0.0f;
                    ac->m_StickHeld = false;
                    ac->m_OutputParams[1] = 0;
                    goto check_step;
                }
            } else if ((ac->m_Flag & 2) && static_cast<s32>(gauge) <= 0) {
                ac->m_StickGauge = 0.0f;
                ac->m_StickHeld = false;
                ac->m_StickReleasedEarly = false;
                ac->m_StickPauseTime = 15.0f;
                gauge = 0.0f;
                goto check_step;
            }
            memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
            ac->m_StickGaugeLog[9] = gauge;
            s32 count = ac->m_Params[6];
            if (count == 0) {
                if (gauge >= static_cast<f32>(ac->m_Params[3])) {
                    ac->m_StickHeld = true;
                } else {
                    ac->m_StickHeld = false;
                }
            } else if (count >= 1) {
                for (s32 i = 0; i < count; i++) {
                    if (ac->m_StickGaugeLog[9 - i] >= static_cast<f32>(ac->m_Params[3])) {
                        if (!ac->m_StickHeld && !ac->m_StickReleasedEarly) {
                            ac->m_StickHeld = true;
                            ac->m_StickPauseTime = static_cast<f32>(ac->m_Params[7]);
                        }
                    } else {
                        ac->m_StickHeld = false;
                    }
                }
            }
        } else {
            if (ac->m_StickPauseTime > 0.0f) {
                ac->m_StickPauseTime -= FrameStep();
                if (ac->m_StickPauseTime <= 0.0f) {
                    memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
                    ac->m_StickGauge = 0.0f;
                    ac->m_StickGaugeLog[9] = 0.0f;
                    ac->m_StickHeld = false;
                    ac->m_OutputParams[1] = 0;
                    goto check_step;
                }
            }
            memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
            ac->m_StickGaugeLog[9] = gauge;
            s32 count = ac->m_Params[6];
            if (count == 0) {
                if (gauge >= static_cast<f32>(ac->m_Params[3]) && !ac->m_StickHeld && !ac->m_StickReleasedEarly) {
                    ac->m_StickHeld = true;
                    ac->m_StickPauseTime = static_cast<f32>(ac->m_Params[7]);
                } else {
                    ac->m_StickHeld = false;
                }
            } else if (count >= 1) {
                for (s32 i = 0; i < count; i++) {
                    if (ac->m_StickGaugeLog[9 - i] >= static_cast<f32>(ac->m_Params[3])) {
                        if (!ac->m_StickHeld && !ac->m_StickReleasedEarly) {
                            ac->m_StickHeld = true;
                            ac->m_StickPauseTime = static_cast<f32>(ac->m_Params[7]);
                        }
                    } else {
                        ac->m_StickHeld = false;
                    }
                }
            }
        }
        ac->m_OutputParams[1] = static_cast<s32>(gauge);
    check_step:
        if (ac->m_StickStep == 2) {
            if (ac->m_StickHeld) {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_ResultCountAC++;
            } else {
                ac->m_Result = AC_RESULT_MISS;
                if (ac->m_Params[2] != 0) {
                    f32 deg = WrapDeg(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4]));
                    if (deg > 90.0f && deg <= 180.0f) {
                        ac->m_ResultAC = 2;
                    } else if (deg > 180.0f && deg <= 270.0f) {
                        ac->m_ResultAC = 2;
                    } else {
                        ac->m_ResultAC = 1;
                    }
                } else {
                    f32 half = static_cast<f32>(ac->m_Params[5]) * 0.5f;
                    ac->m_ResultAC = gauge - 50.0f >= half ? 2 : 1;
                }
            }
            ac->m_Timer = 1003;
        }
        return 1;
    }
    case 1002:
        ac->m_Delay -= FrameStep();
        if (ac->m_Delay >= 0.0f) {
            return 1;
        }
        if (ac->m_StickAutoResult != 0) {
            ac->m_ResultCountAC++;
        }
        ac->m_Result = AC_RESULT_SUCCESS;
        ac->m_DispFlags |= 1;
        return 0;
    case 1003:
        ac->m_Timer = 1004;
        // fallthrough
    case 1004:
        ac->m_StickEndWait = 30.0f;
        ac->m_DispFlags |= 1;
        ac->m_Timer = 1005;
        if (ac->m_StickSound.isValid()) {
            snd::se::Stop(ac->m_StickSound, snd::Fade(0.0f));
        }
        // fallthrough
    case 1005:
        ac->m_StickEndWait -= FrameStep();
        if (ac->m_StickEndWait > 0.0f) {
            return 1;
        }
        {
            ui::UIGaugeTiming* disp = g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::GAUGE_TIMING_STATE_END;
            ac->m_Timer = 1006;
        }
        return 1;
    case 1006:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 1;
    default:
        return 1;
    }
}

// The command's result (ACWork::m_Result).
// 0x7100472810
s32 GaugeTimingResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one unless bit 0 of its display flags is
// set.
// 0x7100472830
void GaugeTimingStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & 1)) {
        ac->m_Timer = 1004;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
