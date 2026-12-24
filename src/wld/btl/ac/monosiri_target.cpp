// Tattle's aiming action command (entry 15 of the action command table): a cursor sweeps across the target;
// press A while it is over it.

#include <math.h>

#include "fake.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_monosiri_target.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIMonosiriTarget* Manager::getUI<UIMonosiriTarget>() {
    return DynamicCast<UIMonosiriTarget>(m_UIs[UI_INDEX_MONOSIRI_TARGET].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 MONOSIRI_STEP_SWEEP = 1000;  // the cursor sweeps until A is pressed
const s32 MONOSIRI_STEP_UNUSED = 1001;  // never set
const s32 MONOSIRI_STEP_STOP = 1002;  // keeps the display up for a while
const s32 MONOSIRI_STEP_CLOSE_WAIT = 1003;  // then closes it
const s32 MONOSIRI_STEP_CLOSED = 1004;

// The width the cursor sweeps across the target, centred on it.
const f32 MONOSIRI_SWEEP_WIDTH = 160.0f;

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
    f32 bx = parts->m_HitBaseOffset.get_x();
    f32 dir = static_cast<f32>(face);
    x += bx * unit->m_StatusMg * dir;
    y += parts->m_HitBaseOffset.get_y() * unit->m_StatusMg;
    z += parts->m_HitBaseOffset.get_z() * unit->m_StatusMg;
    x += unit->m_StatusMg * parts->m_HitOffset.get_x() * dir;
    y += unit->m_StatusMg * parts->m_HitOffset.get_y();
    z += unit->m_StatusMg * parts->m_HitOffset.get_z();
    return math::Vec3(x, y, z);
}

}  // namespace

/**
 * Runs a frame of the command: the cursor sweeps from 80 left of the part's hit position (unit m_Params[0],
 * part m_Params[1]) to 80 right of it in m_Params[2] frames; A within m_Params[3] of the target succeeds. 0
 * once the command has closed, 1 otherwise.
 */
s32 MonosiriTargetMain() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* unit = g_BattleWork->getUnit(ac->m_Params[0]);
    unit::UNITPARTS* parts = unit->getParts(ac->m_Params[1]);
    if (ac->m_Timer == AC_STEP_START) {
        ac->m_MonosiriFrame = 0.0f;
        ac->m_Timer = MONOSIRI_STEP_SWEEP;
    }
    switch (ac->m_Timer) {
    case AC_STEP_INIT: {
        g_BattleWork->m_UIManager->getUI<ui::UIMonosiriTarget>()->start();
        ac->m_MonosiriFrame = 0.0f;
        ac->m_MonosiriMaxFrames = g_BattleWork->m_AC->m_Params[2];
        math::Vec3 pos = GetHitPos(unit, parts);
        f32 z = pos.get_z();
        // FAKE: keeps z and w from being joined with x and y; the original sets them again.
        FAKE_VALUE_FP(pos._v);
        ac->m_MonosiriHitPos._v = pos._v;
        pos.set_z(z);
        ac->m_MonosiriCursorPos._v = pos._v;
        ac->m_MonosiriTargetPos._v = pos._v;
        ac->m_MonosiriTargetEffect = false;
        ac->m_MonosiriAngle = 0.0f;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = ACRESULT_NONE;
        ac->m_Timer = AC_STEP_READY;
        ac->m_MonosiriSe.clear();
        return 1;
    }
    case MONOSIRI_STEP_SWEEP: {
        ac->m_MonosiriFrame = GetFrameStep() + ac->m_MonosiriFrame;
        f32 maxFrames = static_cast<f32>(ac->m_MonosiriMaxFrames);
        if (ac->m_MonosiriFrame > maxFrames) {
            ac->m_MonosiriFrame = maxFrames;
        }
        f32 x = (ac->m_MonosiriHitPos.get_x() - MONOSIRI_SWEEP_WIDTH * 0.5f) +
                IntplValue(0.0f, MONOSIRI_SWEEP_WIDTH, 0, static_cast<s32>(ac->m_MonosiriFrame),
                          ac->m_MonosiriMaxFrames, false);
        f32 dist = fabsf(x - ac->m_MonosiriTargetPos.get_x());
        f32 range = static_cast<f32>(ac->m_Params[3]);
        ac->m_MonosiriCursorPos.set_x(x);
        // In range when strictly closer than the window.
        if (dist < range) {
            ac->m_MonosiriTargetEffect = true;
            ac->m_MonosiriInRangeFrame += GetFrameStep();
        } else {
            ac->m_MonosiriTargetEffect = false;
            ac->m_MonosiriInRangeFrame = 0.0f;
        }
        if (static_cast<s32>(ac->m_MonosiriFrame) < ac->m_MonosiriMaxFrames) {
            if (!(g_BtlPads[0].m_Trigger[0] & BTLPAD_A)) {
                return 1;
            }
            if (dist < range) {
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_ResultCountAC++;
            } else {
                // Pressed off the target: too late (past it) or too early.
                ac->m_Result = ACSTATUS_FAILED;
                if (x - ac->m_MonosiriTargetPos.get_x() >= range) {
                    ac->m_ResultAC = ACRESULT_FAILED_LATE;
                } else {
                    ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                }
            }
        } else {
            // The cursor passed without a press.
            ac->m_ResultAC = ACRESULT_FAILED_LATE;
            ac->m_Result = ACSTATUS_FAILED;
        }
        ac->m_Timer = MONOSIRI_STEP_STOP;
        return 1;
    }
    case MONOSIRI_STEP_UNUSED:
        return 1;
    case MONOSIRI_STEP_STOP:
        ac->m_MonosiriEndWait = 30.0f;
        ac->m_Timer = MONOSIRI_STEP_CLOSE_WAIT;
        if (ac->m_MonosiriSe.isValid()) {
            snd::se::Stop(ac->m_MonosiriSe, snd::Fade(0.0f));
        }
        // fall through
    case MONOSIRI_STEP_CLOSE_WAIT: {
        ac->m_MonosiriEndWait -= GetFrameStep();
        if (!(ac->m_MonosiriEndWait <= 0.0f)) {
            return 1;
        }
        ui::UIMonosiriTarget* disp = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriTarget>();
        disp->m_EndTimer = 0.0f;
        disp->m_State = ui::MONOSIRI_TARGET_STATE_END;
        ac->m_Timer = MONOSIRI_STEP_CLOSED;
        return 1;
    }
    case MONOSIRI_STEP_CLOSED:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    default:
        return 1;
    }
}

/** The action command's result (ACWork::m_Result). */
s32 MonosiriTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the action command: moves its step (ACWork::m_Timer) to the stopping one. */
void MonosiriTargetStop() {
    g_BattleWork->m_AC->m_Timer = MONOSIRI_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
