// The aimed shot action command (entry 14 of the action command table): steer the swaying cursor onto the
// target with the stick before time runs out.

#include <math.h>
#include <random>

#include "fake.h"
#include "math/math.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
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

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 SHOT_TARGET_STEP_AIM = 1000;  // the stick steers the cursor
const s32 SHOT_TARGET_STEP_DONE = 1001;
const s32 SHOT_TARGET_STEP_WAIT_STOP = 1002;  // waits for ShotTargetStop
const s32 SHOT_TARGET_STEP_STOP = 1003;  // keeps the display up for a while
const s32 SHOT_TARGET_STEP_CLOSE_WAIT = 1004;  // then closes it
const s32 SHOT_TARGET_STEP_CLOSED = 1005;

// The chance in a hundred that the command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

/**
 * Where a part is hit (the GameCube release's BtlUnit_GetHitPos): the part's position (its own
 * for a PARTSATTR_Independence part, else its unit's plus its offset, mirrored by the unit's
 * facing) plus its hit offsets scaled by the unit's size, mirrored by its side's facing.
 */
inline math::Vec3 GetHitPos(unit::BTLUNIT* unit, unit::UNITPARTS* parts) {
    s32 face = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    f32 x, y, z;
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        unit::BTLUNIT* owner = parts->m_Unit;
        f32 ux = owner->m_Position.get_x();
        f32 uy = owner->m_Position.get_y();
        f32 uz = owner->m_Position.get_z();
        f32 ox = parts->m_OffsetPos.get_x();
        f32 oy = parts->m_OffsetPos.get_y();
        f32 oz = parts->m_OffsetPos.get_z();
        f32 ownerFace = static_cast<f32>(owner->m_FaceDirection);
        x = ux + ox * ownerFace;
        y = uy + oy;
        z = uz + oz;
    } else {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    }
    x += parts->m_HitBaseOffset.get_x() * unit->m_StatusMg * static_cast<f32>(face);
    y += parts->m_HitBaseOffset.get_y() * unit->m_StatusMg;
    z += parts->m_HitBaseOffset.get_z() * unit->m_StatusMg;
    x += unit->m_StatusMg * parts->m_HitOffset.get_x() * static_cast<f32>(face);
    y += unit->m_StatusMg * parts->m_HitOffset.get_y();
    z += unit->m_StatusMg * parts->m_HitOffset.get_z();
    return math::Vec3(x, y, z);
}

/**
 * Draws a new swing of the cursor's sway on one axis: 120 to 239 frames, 25 either way (`amp` gets
 * the 25). Returns the signed swing, still to be scaled by m_Params[3] percent and 0.6.
 */
inline f32 NewSway(f32& period, f32& frame, f32& amp) {
    f32 length = static_cast<f32>(std::uniform_int_distribution<s32>(0, 119)(math::g_RandomEngine) + 120);
    amp = 25.0f;
    period = length;
    frame = length - 1.0f;
    return std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) < 50 ? -amp : amp;
}

}  // namespace

/**
 * Runs a frame of the command: the cursor starts up and to the left of the part's hit position (unit
 * m_Params[0], part m_Params[1]) and sways (m_Params[3] percent); the stick moves it (m_Params[5] percent).
 * After m_Params[2] frames it is on target within m_Params[4]. Always 1.
 */
s32 ShotTargetMain() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 sway = ac->m_Params[3];
    s32 step = ac->m_Timer;
    for (;;) {
        switch (step) {
        case AC_STEP_INIT: {
            g_BattleWork->m_UIManager->getUI<ui::UIShotTarget>()->start();
            ac->m_ResultAC = ACRESULT_NONE;
            ac->m_Result = ACSTATUS_WAIT;
            unit::BTLUNIT* unit = g_BattleWork->getUnit(ac->m_Params[0]);
            unit::UNITPARTS* parts = unit->getParts(ac->m_Params[1]);
            math::Vec3 pos = GetHitPos(unit, parts);
            ac->m_ShotOnTarget = false;
            ac->reserved_d54 = 0.0f;
            f32 z = pos.get_z();
            // FAKE: keeps z and w from being joined with x and y; the original sets them again.
            FAKE_VALUE_FP(pos._v);
            pos.set_z(z);
            ac->m_ShotTargetPos._v = pos._v;
            pos += math::Vec3(-40.0f, 40.0f, 0.0f);
            ac->m_ShotCursorPos._v = vsetq_lane_f32(0.0f, pos._v, 3);
            ac->m_ShotSwayAmpX = NewSway(ac->m_ShotSwayPeriodX, ac->m_ShotSwayFrameX, ac->m_ShotSwayAmpX) *
                                 (static_cast<f32>(sway) / 100.0f) * 0.6f;
            ac->m_ShotSwayAmpY = NewSway(ac->m_ShotSwayPeriodY, ac->m_ShotSwayFrameY, ac->m_ShotSwayAmpY) *
                                 (static_cast<f32>(sway) / 100.0f) * 0.6f;
            ac->m_ShotSe.clear();
            ac->m_Timer = AC_STEP_READY;
            return 1;
        }
        case AC_STEP_START:
            ac->m_Timer = SHOT_TARGET_STEP_AIM;
            ac->m_ShotTimeLeft = static_cast<f32>(ac->m_Params[2]);
            // fall through
        case SHOT_TARGET_STEP_AIM: {
            step = SHOT_TARGET_STEP_DONE;
            if (ac->m_AutoSuccessCount >= 1) {
                // A held success: no aiming.
                ac->m_AutoSuccessCount--;
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_Timer = SHOT_TARGET_STEP_DONE;
                ac->m_ResultCountAC++;
                continue;
            }
            f32 time = FrameStep();
            // The sway and the stick, in steps of at most a frame (the stick is interpolated
            // between the last frame and this one).
            f32 prevX = static_cast<s8>(g_BtlPads[0].m_Data[1].stickX);
            f32 prevY = static_cast<s8>(g_BtlPads[0].m_Data[1].stickY);
            f32 nowX = static_cast<s8>(g_BtlPads[0].m_Data[0].stickX);
            f32 nowY = static_cast<s8>(g_BtlPads[0].m_Data[0].stickY);
            f32 rate = static_cast<f32>(sway) / 100.0f;
            s32 total = static_cast<s32>(time * 1000.0f);
            f32 done = 0.0f;
            while (time > 0.0f) {
                f32 sub = fminf(time, 1.0f);
                ac->m_ShotSwayFrameX -= sub;
                if (ac->m_ShotSwayFrameX < 0.0f) {
                    ac->m_ShotSwayAmpX =
                        rate * NewSway(ac->m_ShotSwayPeriodX, ac->m_ShotSwayFrameX, ac->m_ShotSwayAmpX) * 0.6f;
                }
                ac->m_ShotCursorPos.set_x(
                    ac->m_ShotCursorPos.get_x() +
                    (sub * ac->m_ShotSwayAmpX *
                         math::SinDeg(ac->m_ShotSwayFrameX * 180.0f / ac->m_ShotSwayPeriodX) -
                     sub * ac->m_ShotSwayAmpX *
                         math::SinDeg((sub + ac->m_ShotSwayFrameX) * 180.0f / ac->m_ShotSwayPeriodX)));
                ac->m_ShotSwayFrameY -= sub;
                if (ac->m_ShotSwayFrameY < 0.0f) {
                    ac->m_ShotSwayAmpY =
                        rate * NewSway(ac->m_ShotSwayPeriodY, ac->m_ShotSwayFrameY, ac->m_ShotSwayAmpY) * 0.6f;
                }
                ac->m_ShotCursorPos.set_y(
                    ac->m_ShotCursorPos.get_y() +
                    (sub * ac->m_ShotSwayAmpY *
                         math::SinDeg(ac->m_ShotSwayFrameY * 180.0f / ac->m_ShotSwayPeriodY) -
                     sub * ac->m_ShotSwayAmpY *
                         math::SinDeg((sub + ac->m_ShotSwayFrameY) * 180.0f / ac->m_ShotSwayPeriodY)));
                done += sub;
                f32 stickX = IntplValue(prevX, nowX, 0,
                                        static_cast<s32>(done * 1000.0f), total, false);
                f32 stickY = IntplValue(prevY, nowY, 0,
                                        static_cast<s32>(done * 1000.0f), total, false);
                f32 speed = static_cast<f32>(ac->m_Params[5]) / 100.0f;
                f32 moveX = stickX / 10.0f * speed;
                f32 cursorY = ac->m_ShotCursorPos.get_y();
                f32 moveY = stickY / 10.0f * speed;
                f32 y = cursorY + moveY;
                f32 x = ac->m_ShotCursorPos.get_x() + moveX;
                ac->m_ShotCursorPos.set_x(x);
                ac->m_ShotCursorPos.set_y(y);
                f32 dy = ac->m_ShotTargetPos.get_y() - y;
                f32 dx = ac->m_ShotTargetPos.get_x() - x;
                f32 range = static_cast<f32>(ac->m_Params[4]);
                f32 dist = sqrtf(dx * dx + dy * dy);
                time -= sub;
                ac->m_ShotOnTarget = fabsf(dist) <= range;
            }
            f32 left = ac->m_ShotTimeLeft - FrameStep();
            ac->m_ShotTimeLeft = left;
            if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                    ac->m_ResultCountAC++;
                    ac->m_Result = ACSTATUS_SUCCESS;
                } else {
                    ac->m_Result = ACSTATUS_FAILED;
                }
                ac->m_Timer = SHOT_TARGET_STEP_DONE;
                return 1;
            } else {
                if (!(left < 0.0f)) {
                    return 1;
                }
                if (ac->m_ShotOnTarget) {
                    ac->m_ResultCountAC++;
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_ResultAC = ACRESULT_SUCCESS;
                } else {
                    ac->m_Result = ACSTATUS_FAILED;
                    ac->m_ResultAC = ACRESULT_MISS;
                }
                ac->m_Timer = SHOT_TARGET_STEP_DONE;
                return 1;
            }
        }
        case SHOT_TARGET_STEP_DONE:
            ac->m_Timer = SHOT_TARGET_STEP_WAIT_STOP;
            return 1;
        case SHOT_TARGET_STEP_WAIT_STOP:
            return 1;
        case SHOT_TARGET_STEP_STOP:
            ac->m_ShotEndWait = 30.0f;
            ac->m_Timer = SHOT_TARGET_STEP_CLOSE_WAIT;
            if (ac->m_ShotSe.isValid()) {
                snd::se::Stop(ac->m_ShotSe, snd::Fade(0.0f));
                ac->m_ShotSe.clear();
            }
            return 1;
        case SHOT_TARGET_STEP_CLOSE_WAIT: {
            ac->m_ShotEndWait -= FrameStep();
            if (!(ac->m_ShotEndWait <= 0.0f)) {
                return 1;
            }
            ui::UIShotTarget* disp = g_BattleWork->m_UIManager->getUI<ui::UIShotTarget>();
            disp->m_EndTimer = 30.0f;
            disp->m_State = ui::SHOT_TARGET_STATE_END;
            ac->m_Timer = SHOT_TARGET_STEP_CLOSED;
            return 1;
        }
        case SHOT_TARGET_STEP_CLOSED:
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

/** The action command's result (ACWork::m_Result). */
s32 ShotTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the action command: moves its step (ACWork::m_Timer) to the stopping one. */
void ShotTargetStop() {
    g_BattleWork->m_AC->m_Timer = SHOT_TARGET_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
