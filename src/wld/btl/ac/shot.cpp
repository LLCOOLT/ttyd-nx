// The bomb shot action command (unit ui/hud, entry 13 of the action command table at
// 0x7100ecefe0).

#include <cstdlib>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_shot.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100476530
template <>
UIShot* Manager::getUI<UIShot>() {
    return DynamicCast<UIShot>(m_UIs[UI_INDEX_SHOT].get());
}

}  // namespace ui

namespace ac {

namespace {

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100475ad0
s32 ShotMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIShot>()->start();
        ac->m_Result = 1;
        ac->m_ResultAC = 0;
        ac->m_ShotPowerMin = static_cast<f32>(ac->m_Params[2]);
        ac->m_ShotPowerMax = static_cast<f32>(ac->m_Params[3]);
        ac->m_ShotAngleMin = static_cast<f32>(ac->m_Params[4]);
        ac->m_ShotAngleMax = static_cast<f32>(ac->m_Params[5]);
        f32 power = ac->m_ShotPowerMin * 100.0f / ac->m_ShotPowerMax;
        ac->m_ShotPowerStart = power;
        ac->m_ShotPower = power;
        s32 angleRange = static_cast<s32>(ac->m_ShotAngleMax - ac->m_ShotAngleMin);
        s32 angleOffset = 0;
        if (angleRange != 0) {
            std::uniform_int_distribution<s32> dist(0, std::abs(angleRange) - 1);
            angleOffset = dist(math::g_RandomEngine);
        }
        ac->m_ShotAngle = ac->m_ShotAngleMin + static_cast<f32>(angleOffset);
        ac->m_ShotIndex = 0;
        ac->m_ShotAngleStep = 0.0f;
        ac->m_ShotParity = (sys::g_Counter << 1) | (sys::g_Counter >> 31);
        ac->m_ShotAngleSpeed = static_cast<f32>(ac->m_Params[6]) * 0.1f;
        unit::BTLUNIT* unit = g_BattleWork->m_Units[ac->m_Params[0]];
        ac->m_ShotOrigin = math::Vec4(unit->m_Position.get_x(),
                                      unit->m_Position.get_y() +
                                          static_cast<f32>(unit->m_Height) * unit->m_StatusMg * 0.5f,
                                      unit->m_Position.get_z(), 0.0f);
        ac->m_Delay = 30.0f;
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[3] = 0;
        for (s32 i = 0; i < 3; i++) {
            ac->m_ShotAngles[i] = -1000.0f;
            ac->m_ShotTimes[i] = 0.0f;
            ac->m_ShotGood[i] = false;
        }
        ac->m_ShotChargeSound.clear();
        ac->m_Timer = 99;
        return 1;
    }
    case 100: {
        ac->m_ShotWaitTimer = 240.0f;
        ac->m_Timer = 1000;
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Flags & AC_FLAG_DELAY) {
                ac->m_Delay -= FrameStep();
                if (ac->m_Delay >= 0.0f) {
                    return 1;
                }
            }
            s32 powerRange = static_cast<s32>(ac->m_ShotPowerMax - ac->m_ShotPowerMin);
            s32 powerOffset = 0;
            if (ac->m_ShotPowerMax - ac->m_ShotPowerMin != 0.0f && powerRange != 0) {
                std::uniform_int_distribution<s32> dist(0, std::abs(powerRange) - 1);
                powerOffset = dist(math::g_RandomEngine);
            }
            f32 p = static_cast<f32>(static_cast<s32>(ac->m_ShotPowerMin + static_cast<f32>(powerOffset))) *
                    ac->m_ShotPowerMax / 100.0f;
            ac->m_OutputParams[1] = static_cast<s32>(p) > static_cast<s32>(ac->m_ShotPowerMin)
                                        ? static_cast<s32>(p)
                                        : static_cast<s32>(ac->m_ShotPowerMin);
            ac->m_ShotParity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
            f32 ang = ac->m_ShotAngle;
            ac->m_OutputParams[2] = static_cast<s32>(ang);
            ac->m_OutputParams[0] = 1;
            if (FrameStep() > 1.0f) {
                ang -= ac->m_ShotAngleStep * static_cast<f32>(ac->m_ShotParity & 1);
            }
            ac->m_ShotAngles[ac->m_ShotIndex] = ang;
            ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
            ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
            ac->m_OutputParams[3]++;
            ac->m_ShotIndex++;
            if (ac->m_ShotIndex >= ac->m_Params[1]) {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                return 0;
            }
            if (ac->m_Flags & AC_FLAG_DELAY) {
                ac->m_Delay = 30.0f;
            }
            return 1;
        }
        // fallthrough
    }
    case 1000: {
        bool pressed = false;
        if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
            pressed = ac->m_OutputParams[0] == 0;
        } else if (ac->m_OutputParams[0] == 0) {
            if (ac->m_AutoSuccessCount > 0) {
                pressed = true;
            } else {
                ac->m_ShotWaitTimer -= FrameStep();
                if (static_cast<s32>(ac->m_ShotWaitTimer) <= 0) {
                    f32 p = ac->m_ShotPower * ac->m_ShotPowerMax / 100.0f;
                    ac->m_OutputParams[1] = static_cast<s32>(p) > static_cast<s32>(ac->m_ShotPowerMin)
                                                ? static_cast<s32>(p)
                                                : static_cast<s32>(ac->m_ShotPowerMin);
                    ac->m_ShotParity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
                    f32 ang = ac->m_ShotAngle;
                    ac->m_OutputParams[2] = static_cast<s32>(ang);
                    ac->m_OutputParams[0] = 1;
                    if (FrameStep() > 1.0f) {
                        ang -= ac->m_ShotAngleStep * static_cast<f32>(ac->m_ShotParity & 1);
                    }
                    ac->m_ShotAngles[ac->m_ShotIndex] = ang;
                    ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
                    ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
                    ac->m_ShotGood[ac->m_ShotIndex] = false;
                    ac->m_OutputParams[3]++;
                    ac->m_ShotIndex++;
                    if (ac->m_ShotIndex >= ac->m_Params[1]) {
                        ac->m_Result = AC_RESULT_MISS;
                        ac->m_ResultAC = 2;
                        ac->m_Timer = 1002;
                        goto update_angle;
                    }
                    ac->m_ShotWaitTimer = 240.0f;
                }
            }
        }
        if (pressed) {
            ac->m_OutputParams[0] = 0;
            ac->m_ResultAC = 3;
            ac->m_Timer = 1001;
        }
    update_angle:
        if (ac->m_ShotAngleSpeed != 0.0f) {
            f32 dt = FrameStep();
            f32 ang = ac->m_ShotAngle + ac->m_ShotAngleSpeed * dt;
            ac->m_ShotAngle = ang;
            ac->m_ShotAngleStep = dt > 1.0f ? (ac->m_ShotAngleSpeed * dt) * 0.5f : 0.0f;
            if (ac->m_ShotAngleSpeed > 0.0f) {
                if (ang >= ac->m_ShotAngleMax) {
                    ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
                }
            } else {
                if (ang <= ac->m_ShotAngleMin) {
                    ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
                }
            }
        }
        ac->m_ShotTime += 8.0f;
        return 1;
    }
    case 1001: {
        f32 power = ac->m_ShotPower + FrameStep();
        if (power > 100.0f) {
            power = 100.0f;
        }
        ac->m_ShotPower = power;
        bool release = false;
        if (ac->m_Flag & 1) {
            release = true;
            f32 mid = (ac->m_ShotPowerMin + ac->m_ShotPowerMax) * 0.5f;
            ac->m_OutputParams[1] = static_cast<s32>(mid);
            ac->m_ShotParity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
            f32 ang = ac->m_ShotAngle;
            ac->m_OutputParams[2] = static_cast<s32>(ang);
            ac->m_OutputParams[0] = 1;
            if (FrameStep() > 1.0f) {
                ang -= ac->m_ShotAngleStep * static_cast<f32>(ac->m_ShotParity & 1);
            }
            ac->m_ShotAngles[ac->m_ShotIndex] = ang;
            ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
            ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
            ac->m_ShotGood[ac->m_ShotIndex] = true;
            ac->m_OutputParams[3]++;
            ac->m_ShotIndex++;
            if (ac->m_ShotIndex >= ac->m_Params[1]) {
                ac->m_Timer = 1002;
                ac->m_Result = AC_RESULT_SUCCESS;
                goto update_angle2;
            }
        } else if (g_BtlPads[0].m_Up[0] & BTLPAD_A) {
            release = true;
            f32 p = power * ac->m_ShotPowerMax / 100.0f;
            ac->m_OutputParams[1] = static_cast<s32>(p) > static_cast<s32>(ac->m_ShotPowerMin)
                                        ? static_cast<s32>(p)
                                        : static_cast<s32>(ac->m_ShotPowerMin);
            ac->m_ShotParity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
            f32 ang = ac->m_ShotAngle;
            ac->m_OutputParams[2] = static_cast<s32>(ang);
            ac->m_OutputParams[0] = 1;
            if (FrameStep() > 1.0f) {
                ang -= ac->m_ShotAngleStep * static_cast<f32>(ac->m_ShotParity & 1);
            }
            ac->m_ShotAngles[ac->m_ShotIndex] = ang;
            ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
            ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
            ac->m_ShotGood[ac->m_ShotIndex] = true;
            ac->m_OutputParams[3]++;
            ac->m_ShotIndex++;
            if (ac->m_ShotIndex >= ac->m_Params[1]) {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_Timer = 1002;
                goto update_angle2;
            }
            ac->m_Timer = 1000;
        }
        if (!release && !(g_BtlPads[0].m_Hold[0] & BTLPAD_A)) {
            f32 p = power * ac->m_ShotPowerMax / 100.0f;
            ac->m_OutputParams[1] = static_cast<s32>(p) > static_cast<s32>(ac->m_ShotPowerMin)
                                        ? static_cast<s32>(p)
                                        : static_cast<s32>(ac->m_ShotPowerMin);
            ac->m_ShotParity = (ac->m_ShotParity >> 1) | (ac->m_ShotParity << 31);
            f32 ang = ac->m_ShotAngle;
            ac->m_OutputParams[2] = static_cast<s32>(ang);
            ac->m_OutputParams[0] = 1;
            if (FrameStep() > 1.0f) {
                ang -= ac->m_ShotAngleStep * static_cast<f32>(ac->m_ShotParity & 1);
            }
            ac->m_ShotAngles[ac->m_ShotIndex] = ang;
            ac->m_ShotTimes[ac->m_ShotIndex] = ac->m_ShotTime;
            ac->m_ShotPowers[ac->m_ShotIndex] = 70.0f;
            ac->m_ShotGood[ac->m_ShotIndex] = true;
            ac->m_OutputParams[3]++;
            ac->m_ShotIndex++;
            if (ac->m_ShotIndex >= ac->m_Params[1]) {
                ac->m_AutoSuccessCount--;
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_Timer = 1002;
            } else {
                ac->m_Timer = 1000;
            }
        }
    update_angle2:
        if (ac->m_ShotAngleSpeed != 0.0f) {
            f32 dt = FrameStep();
            f32 ang = ac->m_ShotAngle + ac->m_ShotAngleSpeed * dt;
            ac->m_ShotAngle = ang;
            ac->m_ShotAngleStep = dt > 1.0f ? (ac->m_ShotAngleSpeed * dt) * 0.5f : 0.0f;
            if (ac->m_ShotAngleSpeed > 0.0f) {
                if (ang >= ac->m_ShotAngleMax) {
                    ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
                }
            } else {
                if (ang <= ac->m_ShotAngleMin) {
                    ac->m_ShotAngleSpeed = -ac->m_ShotAngleSpeed;
                }
            }
        }
        ac->m_ShotTime += 8.0f;
        return 1;
    }
    case 1002:
        ac->m_ShotCloseWait = 60.0f;
        ac->m_Timer = 1003;
        if (ac->m_ShotChargeSound.isValid()) {
            snd::se::Stop(ac->m_ShotChargeSound, snd::Fade(0.0f));
        }
        {
            ui::UIShot* disp = g_BattleWork->m_UIManager->getUI<ui::UIShot>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::SHOT_STATE_END;
        }
        return 1;
    case 1003:
        ac->m_ShotCloseWait -= FrameStep();
        if (ac->m_ShotCloseWait <= 0.0f) {
            ac->m_Timer = 1004;
        }
        return 1;
    case 1004:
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
// 0x7100476630
s32 ShotResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command; a unit playing it itself closes its display first.
// 0x7100476650
void ShotStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIShot>()->isReady()) {
            ui::UIShot* disp = g_BattleWork->m_UIManager->getUI<ui::UIShot>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::SHOT_STATE_END;
        }
    }
    ac->m_Timer = 1004;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
