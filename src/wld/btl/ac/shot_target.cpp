// The aimed shot action command (unit ui/hud_3, entry 14 of the action command table at
// 0x7100ecefe0): steer the swaying cursor onto the target with the stick before time runs out.

#include <math.h>
#include <random>

#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_shot_target.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIShotTarget* Manager::getUI<UIShotTarget>() {
    return DynamicCast<UIShotTarget>(m_UIs[UI_INDEX_SHOT_TARGET].get());
}

}  // namespace ui

namespace ac {

namespace {

// The chance in a hundred that the command played by itself succeeds (none).
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

// Where a part is hit (the GameCube release's BtlUnit_GetHitPos): the part's position (its own
// for a PARTSATTR_Independence part, else its unit's plus its offset, mirrored by the unit's
// facing) plus its hit offsets scaled by the unit's size, mirrored by its side's facing.
inline math::Vec3 GetHitPos(unit::BTLUNIT* unit, unit::UNITPARTS* parts) {
    f32 x, y, z;
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        unit::BTLUNIT* owner = parts->m_Unit;
        y = owner->m_Position.get_y() + parts->m_OffsetPos.get_y();
        x = owner->m_Position.get_x() + parts->m_OffsetPos.get_x() * static_cast<f32>(owner->m_FaceDirection);
        z = owner->m_Position.get_z() + parts->m_OffsetPos.get_z();
    } else {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    }
    f32 dir = static_cast<f32>(g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection);
    f32 size = unit->m_StatusMg;
    return math::Vec3(x + parts->m_HitBaseOffset.get_x() * size * dir + size * parts->m_HitOffset.get_x() * dir,
                      y + parts->m_HitBaseOffset.get_y() * size + size * parts->m_HitOffset.get_y(),
                      z + parts->m_HitBaseOffset.get_z() * size + size * parts->m_HitOffset.get_z());
}

// Draws a new swing of the cursor's sway on one axis: 120 to 239 frames, 25 either way scaled by
// `rate`.
inline void NewSway(f32& period, f32& frame, f32& amp, f32 rate) {
    s32 r = std::uniform_int_distribution<s32>(0, 119)(math::g_RandomEngine);
    amp = 25.0f;
    period = static_cast<f32>(r + 120);
    frame = static_cast<f32>(r + 120) - 1.0f;
    f32 a = std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) < 50 ? -amp : amp;
    amp = rate * a * 0.6f;
}

}  // namespace

// Runs a frame of the command: the cursor starts up and to the left of the part's hit position
// (unit m_Params[0], part m_Params[1]) and sways (m_Params[3] percent); the stick moves it
// (m_Params[5] percent). After m_Params[2] frames it is on target within m_Params[4]. Always 1.
// 0x71004bf460
s32 ShotTargetMain() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 sway = ac->m_Params[3];
    s32 step = ac->m_Timer;
    for (;;) {
        switch (step) {
        case 0: {
            g_BattleWork->m_UIManager->getUI<ui::UIShotTarget>()->start();
            ac->m_ResultAC = 0;
            ac->m_Result = 1;
            unit::BTLUNIT* unit = g_BattleWork->getUnit(ac->m_Params[0]);
            unit::UNITPARTS* parts = unit->getParts(ac->m_Params[1]);
            math::Vec3 pos = GetHitPos(unit, parts);
            ac->m_ShotOnTarget = false;
            ac->m_ShotAngle2 = 0.0f;
            ac->m_ShotTargetPos = math::Vec4(pos.get_x(), pos.get_y(), pos.get_z(), 0.0f);
            ac->m_ShotCursorPos = ac->m_ShotTargetPos + math::Vec4(-40.0f, 40.0f, 0.0f, 0.0f);
            ac->m_ShotCursorPos.set_w(0.0f);
            f32 rate = static_cast<f32>(sway) / 100.0f;
            NewSway(ac->m_ShotSwayPeriodX, ac->m_ShotSwayFrameX, ac->m_ShotSwayAmpX, rate);
            NewSway(ac->m_ShotSwayPeriodY, ac->m_ShotSwayFrameY, ac->m_ShotSwayAmpY, rate);
            ac->m_ShotSe.clear();
            ac->m_Timer = 99;
            return 1;
        }
        case 100:
            ac->m_Timer = 1000;
            ac->m_ShotTimeLeft = static_cast<f32>(ac->m_Params[2]);
            // fall through
        case 1000: {
            step = 1001;
            if (ac->m_AutoSuccessCount >= 1) {
                // A held success: no aiming.
                ac->m_AutoSuccessCount--;
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_Timer = 1001;
                ac->m_ResultCountAC++;
                continue;
            }
            f32 time = FrameStep();
            if (time > 0.0f) {
                // The sway and the stick, in steps of at most a frame (the stick is interpolated
                // between the last frame and this one).
                s8 prevX = static_cast<s8>(g_BtlPads[0].m_Data[1].stickX);
                s8 prevY = static_cast<s8>(g_BtlPads[0].m_Data[1].stickY);
                s8 nowX = static_cast<s8>(g_BtlPads[0].m_Data[0].stickX);
                s8 nowY = static_cast<s8>(g_BtlPads[0].m_Data[0].stickY);
                s32 total = static_cast<s32>(time * 1000.0f);
                f32 rate = static_cast<f32>(sway) / 100.0f;
                f32 done = 0.0f;
                do {
                    f32 sub = fminf(time, 1.0f);
                    ac->m_ShotSwayFrameX -= sub;
                    if (ac->m_ShotSwayFrameX < 0.0f) {
                        NewSway(ac->m_ShotSwayPeriodX, ac->m_ShotSwayFrameX, ac->m_ShotSwayAmpX, rate);
                    }
                    ac->m_ShotCursorPos.set_x(
                        ac->m_ShotCursorPos.get_x() +
                        (sub * ac->m_ShotSwayAmpX *
                             nn::util::SinEst(nn::util::DegreeToRadian(ac->m_ShotSwayFrameX * 180.0f /
                                                                        ac->m_ShotSwayPeriodX)) -
                         sub * ac->m_ShotSwayAmpX *
                             nn::util::SinEst(nn::util::DegreeToRadian((sub + ac->m_ShotSwayFrameX) * 180.0f /
                                                                        ac->m_ShotSwayPeriodX))));
                    ac->m_ShotSwayFrameY -= sub;
                    if (ac->m_ShotSwayFrameY < 0.0f) {
                        NewSway(ac->m_ShotSwayPeriodY, ac->m_ShotSwayFrameY, ac->m_ShotSwayAmpY, rate);
                    }
                    ac->m_ShotCursorPos.set_y(
                        ac->m_ShotCursorPos.get_y() +
                        (sub * ac->m_ShotSwayAmpY *
                             nn::util::SinEst(nn::util::DegreeToRadian(ac->m_ShotSwayFrameY * 180.0f /
                                                                        ac->m_ShotSwayPeriodY)) -
                         sub * ac->m_ShotSwayAmpY *
                             nn::util::SinEst(nn::util::DegreeToRadian((sub + ac->m_ShotSwayFrameY) * 180.0f /
                                                                        ac->m_ShotSwayPeriodY))));
                    done += sub;
                    f32 stickX = IntplValue(static_cast<f32>(prevX), static_cast<f32>(nowX), 0,
                                            static_cast<s32>(done * 1000.0f), total, false);
                    f32 stickY = IntplValue(static_cast<f32>(prevY), static_cast<f32>(nowY), 0,
                                            static_cast<s32>(done * 1000.0f), total, false);
                    f32 speed = static_cast<f32>(ac->m_Params[5]) / 100.0f;
                    f32 x = ac->m_ShotCursorPos.get_x() + stickX / 10.0f * speed;
                    f32 y = ac->m_ShotCursorPos.get_y() + stickY / 10.0f * speed;
                    ac->m_ShotCursorPos.set_x(x);
                    ac->m_ShotCursorPos.set_y(y);
                    f32 dx = ac->m_ShotTargetPos.get_x() - x;
                    f32 dy = ac->m_ShotTargetPos.get_y() - y;
                    f32 dist = sqrtf(dx * dx + dy * dy);
                    time -= sub;
                    ac->m_ShotOnTarget = fabsf(dist) <= static_cast<f32>(ac->m_Params[4]);
                } while (time > 0.0f);
                time = FrameStep();
            }
            f32 left = ac->m_ShotTimeLeft - time;
            ac->m_ShotTimeLeft = left;
            if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                    ac->m_ResultCountAC++;
                    ac->m_Result = AC_RESULT_SUCCESS;
                } else {
                    ac->m_ResultAC = 0;
                    ac->m_Result = AC_RESULT_MISS;
                }
            } else {
                if (left >= 0.0f) {
                    return 1;
                }
                if (ac->m_ShotOnTarget) {
                    ac->m_Result = AC_RESULT_SUCCESS;
                    ac->m_ResultCountAC++;
                    ac->m_ResultAC = 3;
                } else {
                    ac->m_Result = AC_RESULT_MISS;
                    ac->m_ResultAC = 4;
                }
            }
            ac->m_Timer = 1001;
            return 1;
        }
        case 1001:
            ac->m_Timer = 1002;
            return 1;
        case 1002:
            return 1;
        case 1003:
            ac->m_ShotEndWait = 30.0f;
            ac->m_Timer = 1004;
            if (ac->m_ShotSe.isValid()) {
                snd::se::Stop(ac->m_ShotSe, snd::Fade(0.0f));
                ac->m_ShotSe.clear();
            }
            return 1;
        case 1004: {
            ac->m_ShotEndWait -= FrameStep();
            if (!(ac->m_ShotEndWait <= 0.0f)) {
                return 1;
            }
            ui::UIShotTarget* disp = g_BattleWork->m_UIManager->getUI<ui::UIShotTarget>();
            disp->m_EndTimer = 30.0f;
            disp->m_State = ui::SHOT_TARGET_STATE_END;
            ac->m_Timer = 1005;
            return 1;
        }
        case 1005:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_DispFunc = nullptr;
            ac->m_StopFunc = nullptr;
            return 1;
        default:
            return 1;
        }
    }
}

// The action command's result (ACWork::m_Result).
s32 ShotTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void ShotTargetStop() {
    g_BattleWork->m_AC->m_Timer = 1003;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
