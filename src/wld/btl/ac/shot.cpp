// The bomb shot action command (entry 13 of the action command table).

#include <cstdlib>
#include <random>

#include "fake.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_shot.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIShot* Manager::getUI<UIShot>() {
    return DynamicCast<UIShot>(m_UIs[UI_INDEX_SHOT].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Step from AC_STEP_START on. Names invented.
const s32 SHOT_STEP_AIM = 1000;  // the aim swings until A is pressed
const s32 SHOT_STEP_CHARGE = 1001;  // holding A gathers power, letting go fires
const s32 SHOT_STEP_DONE = 1002;
const s32 SHOT_STEP_WAIT_STOP = 1003;  // waits for ShotStop
const s32 SHOT_STEP_STOP = 1004;  // keeps the display up for a while
const s32 SHOT_STEP_CLOSE_WAIT = 1005;  // then goes on
const s32 SHOT_STEP_CLOSED = 1006;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/** The angle a shot leaves at: between two frames when the field clock runs slow. */
inline f32 ShotAimAngle(ACWork* ac, u32 parity) {
    f32 ang;
    if (FrameStep() <= 1.0f) {
        ang = ac->m_ShotAngle;
    } else {
        f32 odd = static_cast<f32>(parity & 1);
        ang = ac->m_ShotAngle - ac->m_ShotAngleStep * odd;
    }
    return ang;
}

/** The power output for gauge value `p`, at least the minimum power. */
inline void ShotSetPower(ACWork* ac, f32 p) {
    ac->m_OutputParams[ACOUTPUTPARAM_SHOT_POWER] = static_cast<s32>(p);
    if (static_cast<f32>(static_cast<s32>(p)) < ac->m_ShotPowerMin) {
        ac->m_OutputParams[ACOUTPUTPARAM_SHOT_POWER] = static_cast<s32>(ac->m_ShotPowerMin);
    }
}

/** Records the next shot. */
inline void ShotRecord(ACWork* ac, u32 parity, bool good) {
    ac->m_OutputParams[ACOUTPUTPARAM_SHOT_ANGLE] = static_cast<s32>(ShotAimAngle(ac, parity));
    ac->m_OutputParams[ACOUTPUTPARAM_SHOT_TRIGGER] = 1;
    ac->m_ShotAngles[ac->m_ShotIndex] = ShotAimAngle(ac, parity);
    ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
    ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
    ac->m_ShotGood[ac->m_ShotIndex] = good;
    ac->m_ShotIndex++;
    ac->m_OutputParams[ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT]++;
}

/** Fires the next shot. */
inline void ShotFire(ACWork* ac, bool good) {
    u32 parity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
    ac->m_ShotParity = parity;
    // FAKE: makes the code below read g_PouchData again, as the original does.
    FAKE_CLOBBER();
    ShotRecord(ac, parity, good);
}

/** Swings the aim between its limits. */
inline void ShotSwing(ACWork* ac) {
    if (ac->m_ShotAngleSpeed != 0.0f) {
        ac->m_ShotAngle += ac->m_ShotAngleSpeed * FrameStep();
        f32 ang = ac->m_ShotAngle;
        f32 dt = FrameStep();
        ac->m_ShotAngleStep = dt > 1.0f ? (ac->m_ShotAngleSpeed * dt) * 0.5f : 0.0f;
        if (ac->m_ShotAngleSpeed > 0.0f) {
            if (ang >= ac->m_ShotAngleMax) {
                ac->m_ShotAngle = ac->m_ShotAngleMax;
                ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
            }
        } else {
            if (ang <= ac->m_ShotAngleMin) {
                ac->m_ShotAngle = ac->m_ShotAngleMin;
                ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
            }
        }
    }
    ac->m_ShotTime += 8.0f;
}

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise. A
 * shot fired by the clock or by m_AutoSuccessCount runs the frame again.
 *
 * The parameters (ACWork::m_Params):
 * [0] the unit that shoots, [1] the number of shots
 * [2], [3] the least and the most power
 * [4], [5] the angles between which the aim swings, [6] its speed in tenths of a degree a frame
 */
s32 ShotMain() {
    ACWork* ac = g_BattleWork->m_AC;
    bool again;
    do {
        again = false;
        switch (ac->m_Step) {
        case AC_STEP_INIT: {
            g_BattleWork->m_UIManager->getUI<ui::UIShot>()->start();
            ac->m_Result = ACSTATUS_WAIT;
            ac->m_ResultAC = ACRESULT_NONE;
            ac->m_ShotPowerMin = static_cast<f32>(ac->m_Params[2]);
            ac->m_ShotPowerMax = static_cast<f32>(ac->m_Params[3]);
            ac->m_ShotAngleMin = static_cast<f32>(ac->m_Params[4]);
            ac->m_ShotAngleMax = static_cast<f32>(ac->m_Params[5]);
            f32 power = ac->m_ShotPowerMin * 100.0f / ac->m_ShotPowerMax;
            ac->m_ShotPowerStart = power;
            ac->m_ShotPower = power;
            ac->m_ShotAngle =
                ac->m_ShotAngleMin + static_cast<f32>(Irand(static_cast<s32>(ac->m_ShotAngleMax - ac->m_ShotAngleMin)));
            f32 speed = static_cast<f32>(ac->m_Params[6]);
            ac->m_ShotIndex = 0;
            ac->m_ShotAngleStep = 0.0f;
            // FAKE: a copy that is filled in one component at a time, as in the original.
            math::Vec3 origin(ac->m_ShotOrigin._v);
            ac->m_ShotParity = (sys::g_Counter << 1) | (sys::g_Counter >> 31);
            // FAKE: these keep the order of the original: the parity is stored before what follows.
            FAKE_CLOBBER();
            FAKE_USE_FP_VOLATILE(0.1f);
            ac->m_Delay = 30.0f;
            ac->m_ShotAngleSpeed = speed * 0.1f;
            s32 unitId = ac->m_Params[0];
            unit::BTLUNIT* unit = g_BattleWork->getUnit(unitId);
            origin.set_x(unit->m_Position.get_x());
            ac->m_ShotOrigin._v = origin._v;
            origin.set_y(unit->m_Position.get_y());
            ac->m_ShotOrigin._v = origin._v;
            origin.set_z(unit->m_Position.get_z());
            ac->m_ShotOrigin._v = origin._v;
            ac->m_ShotOrigin.set_w(0.0f);
            ac->m_ShotOrigin.set_y(ac->m_ShotOrigin.get_y() + static_cast<f32>(unit->m_Height) * unit->m_StatusMg * 0.5f);
            ac->m_OutputParams[ACOUTPUTPARAM_SHOT_TRIGGER] = 0;
            ac->m_OutputParams[ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT] = 0;
            for (s32 i = 0; i < 3; i++) {
                ac->m_ShotAngles[i] = -1000.0f;
                ac->m_ShotTimes[i] = 0.0f;
                ac->m_ShotGood[i] = false;
            }
            ac->m_ShotChargeSound.clear();
            ac->m_Step = AC_STEP_READY;
            break;
        }
        case AC_STEP_START:
            ac->m_ShotWaitTimer = 240.0f;
            ac->m_Step = SHOT_STEP_AIM;
            // fallthrough
        case SHOT_STEP_AIM: {
            if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (ac->m_Flags & ACPROPERTY_CONFUSE_ACT_WAIT) {
                    ac->m_Delay -= FrameStep();
                    if (ac->m_Delay >= 0.0f) {
                        return 1;
                    }
                }
                f32 power = ac->m_ShotPowerMax - ac->m_ShotPowerMin != 0.0f
                                ? ac->m_ShotPowerMin + static_cast<f32>(Irand(
                                                           static_cast<s32>(ac->m_ShotPowerMax - ac->m_ShotPowerMin)))
                                : ac->m_ShotPowerMin;
                f32 p = ac->m_ShotPowerMax * static_cast<f32>(static_cast<s32>(power)) / 100.0f;
                ac->m_OutputParams[ACOUTPUTPARAM_SHOT_POWER] =
                    ac->m_ShotPowerMin > static_cast<f32>(static_cast<s32>(p))
                                            ? static_cast<s32>(ac->m_ShotPowerMin)
                                            : static_cast<s32>(p);
                u32 parity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
                ac->m_ShotParity = parity;
                // FAKE: makes the code below read g_PouchData again, as the original does.
                FAKE_CLOBBER();
                ac->m_OutputParams[ACOUTPUTPARAM_SHOT_ANGLE] = static_cast<s32>(ShotAimAngle(ac, parity));
                ac->m_OutputParams[ACOUTPUTPARAM_SHOT_TRIGGER] = 1;
                ac->m_ShotAngles[ac->m_ShotIndex] = ShotAimAngle(ac, parity);
                ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
                ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
                ac->m_ShotIndex++;
                ac->m_OutputParams[ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT]++;
                if (ac->m_ShotIndex >= ac->m_Params[1]) {
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_ResultAC = ACRESULT_SUCCESS;
                    return 0;
                }
                if (ac->m_Flags & ACPROPERTY_CONFUSE_ACT_WAIT) {
                    ac->m_Delay = 30.0f;
                }
                return 1;
            }
            bool pressed = false;
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
                pressed = ac->m_OutputParams[ACOUTPUTPARAM_SHOT_TRIGGER] == 0;
            } else if (ac->m_OutputParams[ACOUTPUTPARAM_SHOT_TRIGGER] == 0) {
                if (ac->m_AutoSuccessCount > 0) {
                    pressed = true;
                } else {
                    ac->m_ShotWaitTimer -= FrameStep();
                    if (static_cast<s32>(ac->m_ShotWaitTimer) <= 0) {
                        ShotSetPower(ac, ac->m_ShotPowerMax * ac->m_ShotPower / 100.0f);
                        ShotFire(ac, false);
                        if (ac->m_ShotIndex >= ac->m_Params[1]) {
                            ac->m_Result = ACSTATUS_FAILED;
                            ac->m_ResultAC = ACRESULT_FAILED_LATE;
                            ac->m_Step = SHOT_STEP_DONE;
                        } else {
                            ac->m_ShotWaitTimer = 240.0f;
                            ac->m_ResultAC = ACRESULT_FAILED_LATE;
                        }
                        again = true;
                    }
                }
            }
            if (pressed) {
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_Step = SHOT_STEP_CHARGE;
            }
            ShotSwing(ac);
            break;
        }
        case SHOT_STEP_CHARGE: {
            s32 autoCount = ac->m_AutoSuccessCount;
            again = autoCount > 0;
            if (autoCount >= 1) {
                ShotSetPower(ac, ac->m_ShotPowerMax * 50.0f / 100.0f);
                ShotFire(ac, true);
                if (ac->m_ShotIndex >= ac->m_Params[1]) {
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_ResultAC = ACRESULT_SUCCESS;
                    ac->m_AutoSuccessCount--;
                    ac->m_Step = SHOT_STEP_DONE;
                } else {
                    ac->m_Step = SHOT_STEP_AIM;
                }
            }
            // BUG: nothing sets the power back after a throw, so the next one starts from what was charged before.
            f32 power = FrameStep() + ac->m_ShotPower;
            if (power > 100.0f) {
                power = 100.0f;
            }
            ac->m_ShotPower = power;
            if (ac->m_Flag & ACFLAG_SHOT_POWER_FIX) {
                f32 sum = ac->m_ShotPowerMin + ac->m_ShotPowerMax;
                u32 parity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
                ac->m_ShotParity = parity;
                ac->m_OutputParams[ACOUTPUTPARAM_SHOT_POWER] = static_cast<s32>(sum * 0.5f);
                // FAKE: makes the code below read g_PouchData again, as the original does.
                FAKE_CLOBBER();
                ShotRecord(ac, parity, true);
                if (ac->m_ShotIndex >= ac->m_Params[1]) {
                    ac->m_Step = SHOT_STEP_DONE;
                    ac->m_Result = ACSTATUS_SUCCESS;
                } else {
                    ac->m_Step = SHOT_STEP_AIM;
                }
            } else if (!(g_BtlPads[0].m_Hold[0] & BTLPAD_A)) {
                ShotSetPower(ac, power * ac->m_ShotPowerMax / 100.0f);
                ShotFire(ac, true);
                if (ac->m_ShotIndex >= ac->m_Params[1]) {
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_ResultAC = ACRESULT_SUCCESS;
                    ac->m_Step = SHOT_STEP_DONE;
                } else {
                    ac->m_Step = SHOT_STEP_AIM;
                }
            }
            break;
        }
        case SHOT_STEP_DONE:
            ac->m_Step = SHOT_STEP_WAIT_STOP;
            break;
        case SHOT_STEP_WAIT_STOP:
            break;
        case SHOT_STEP_STOP:
            ac->m_ShotCloseWait = 60.0f;
            ac->m_Step = SHOT_STEP_CLOSE_WAIT;
            if (ac->m_ShotChargeSound.isValid()) {
                snd::se::Stop(ac->m_ShotChargeSound, snd::Fade(0.0f));
            }
            {
                ui::UIShot* disp = g_BattleWork->m_UIManager->getUI<ui::UIShot>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::SHOT_STATE_END;
            }
            break;
        case SHOT_STEP_CLOSE_WAIT:
            ac->m_ShotCloseWait -= FrameStep();
            if (ac->m_ShotCloseWait <= 0.0f) {
                ac->m_Step = SHOT_STEP_CLOSED;
            }
            break;
        case SHOT_STEP_CLOSED:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_DispFunc = nullptr;
            ac->m_StopFunc = nullptr;
            return 1;
        default:
            break;
        }
    } while (again);
    return 1;
}

/** The command's result (ACWork::m_Result). */
s32 ShotResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command; a unit playing it itself closes its display first. */
void ShotStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIShot>()->isReady()) {
            ui::UIShot* disp = g_BattleWork->m_UIManager->getUI<ui::UIShot>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::SHOT_STATE_END;
        }
    }
    ac->m_Step = SHOT_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
