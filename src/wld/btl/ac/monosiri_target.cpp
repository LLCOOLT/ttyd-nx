// Tattle's aiming action command (unit ui/hud_3, entry 15 of the action command table at
// 0x7100ecefe0): a cursor sweeps across the target; press A while it is over it.

#include <math.h>

#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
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

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

// The width the cursor sweeps across the target, centred on it.
const f32 MONOSIRI_SWEEP_WIDTH = 160.0f;

// Where a part is hit (the GameCube release's BtlUnit_GetHitPos): the part's position (its own
// for a PARTSATTR_Independence part, else its unit's plus its offset, mirrored by the unit's
// facing) plus its hit offsets scaled by the unit's size, mirrored by its side's facing.
inline math::Vec3 GetHitPos(unit::BTLUNIT* unit, unit::UNITPARTS* parts) {
    f32 x, y, z;
    // Main reads the side's facing before the part test, and the offsets before the owner's position.
    s32 face = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        unit::BTLUNIT* owner = parts->m_Unit;
        f32 offX = parts->m_OffsetPos.get_x();
        f32 offY = parts->m_OffsetPos.get_y();
        f32 offZ = parts->m_OffsetPos.get_z();
        s32 ownerFace = owner->m_FaceDirection;
        f32 posX = owner->m_Position.get_x();
        f32 posY = owner->m_Position.get_y();
        f32 posZ = owner->m_Position.get_z();
        x = posX + offX * static_cast<f32>(ownerFace);
        y = posY + offY;
        z = posZ + offZ;
    } else {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    }
    f32 size = unit->m_StatusMg;
    f32 dir = static_cast<f32>(face);
    return math::Vec3(x + parts->m_HitBaseOffset.get_x() * size * dir + size * parts->m_HitOffset.get_x() * dir,
                      y + parts->m_HitBaseOffset.get_y() * size + size * parts->m_HitOffset.get_y(),
                      z + parts->m_HitBaseOffset.get_z() * size + size * parts->m_HitOffset.get_z());
}

}  // namespace

// Runs a frame of the command: the cursor sweeps from 80 left of the part's hit position (unit
// m_Params[0], part m_Params[1]) to 80 right of it in m_Params[2] frames; A within m_Params[3]
// of the target succeeds. 0 once the command has closed, 1 otherwise.
// 0x71004c0c10
s32 MonosiriTargetMain() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* unit = g_BattleWork->getUnit(ac->m_Params[0]);
    unit::UNITPARTS* parts = unit->getParts(ac->m_Params[1]);
    f32 frame;
    switch (ac->m_Timer) {
    case 100:
        ac->m_MonosiriFrame = 0.0f;
        frame = 0.0f;
        ac->m_Timer = 1000;
        break;
    case 1000:
        frame = ac->m_MonosiriFrame;
        break;
    case 1001:
        return 1;
    case 1002:
        ac->m_MonosiriEndWait = 30.0f;
        ac->m_Timer = 1003;
        if (ac->m_MonosiriSe.isValid()) {
            snd::se::Stop(ac->m_MonosiriSe, snd::Fade(0.0f));
        }
        // fall through
    case 1003: {
        ac->m_MonosiriEndWait -= FrameStep();
        if (ac->m_MonosiriEndWait > 0.0f) {
            return 1;
        }
        ui::UIMonosiriTarget* disp = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriTarget>();
        disp->m_EndTimer = 0.0f;
        disp->m_State = ui::MONOSIRI_TARGET_STATE_END;
        ac->m_Timer = 1004;
        return 1;
    }
    case 1004:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    // Written last: main lays case 0 out after the others and tests 0 before 100, which the
    // switch lowering does when case 100's block, not case 0's, follows the switch.
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIMonosiriTarget>()->start();
        ac->m_MonosiriFrame = 0.0f;
        ac->m_MonosiriMaxFrames = g_BattleWork->m_AC->m_Params[2];
        math::Vec3 pos = GetHitPos(unit, parts);
        ac->m_MonosiriTargetEffect = false;
        ac->m_MonosiriAngle = 0.0f;
        ac->m_ResultAC = 0;
        ac->m_Result = 1;
        ac->m_MonosiriSe.clear();
        ac->m_Timer = 99;
        ac->m_MonosiriHitPos = math::Vec4(pos.get_x(), pos.get_y(), pos.get_z(), 0.0f);
        math::Vec4 hit(pos.get_x(), pos.get_y(), pos.get_z(), 0.0f);
        ac->m_MonosiriCursorPos = hit;
        ac->m_MonosiriTargetPos = hit;
        return 1;
    }
    default:
        return 1;
    }

    // The sweep.
    frame += FrameStep();
    ac->m_MonosiriFrame = frame;
    f32 maxFrames = static_cast<f32>(ac->m_MonosiriMaxFrames);
    if (frame > maxFrames) {
        ac->m_MonosiriFrame = maxFrames;
        frame = maxFrames;
    }
    f32 x = (ac->m_MonosiriHitPos.get_x() - MONOSIRI_SWEEP_WIDTH * 0.5f) +
            IntplValue(0.0f, MONOSIRI_SWEEP_WIDTH, 0, static_cast<s32>(frame), ac->m_MonosiriMaxFrames, false);
    f32 dist = fabsf(x - ac->m_MonosiriTargetPos.get_x());
    f32 range = static_cast<f32>(ac->m_Params[3]);
    ac->m_MonosiriCursorPos.set_x(x);
    // In range when strictly closer than the window (main's b.pl: NaN is out of range).
    if (dist < range) {
        ac->m_MonosiriTargetEffect = true;
        ac->m_MonosiriInRangeFrame += FrameStep();
    } else {
        ac->m_MonosiriTargetEffect = false;
        ac->m_MonosiriInRangeFrame = 0.0f;
    }
    if (static_cast<s32>(ac->m_MonosiriFrame) < ac->m_MonosiriMaxFrames) {
        if (!(g_BtlPads[0].m_Trigger[0] & BTLPAD_A)) {
            return 1;
        }
        if (dist < range) {
            ac->m_Result = AC_RESULT_SUCCESS;
            ac->m_ResultAC = 3;
            ac->m_ResultCountAC++;
        } else {
            // Pressed off the target: too late (past it) or too early.
            ac->m_Result = AC_RESULT_MISS;
            if (x - ac->m_MonosiriTargetPos.get_x() >= range) {
                ac->m_ResultAC = 2;
            } else {
                ac->m_ResultAC = 1;
            }
        }
    } else {
        // The cursor passed without a press.
        ac->m_Result = AC_RESULT_MISS;
        ac->m_ResultAC = 2;
    }
    ac->m_Timer = 1002;
    return 1;
}

// The action command's result (ACWork::m_Result).
s32 MonosiriTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void MonosiriTargetStop() {
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
