// The battle unit data file party/yoshi: fixed data for the battle data module, and the wobbling
// jump of Yoshi's Ground Pound.

#include <cmath>

#include "as/context.h"
#include "math/math.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

/** The partner's moves. */
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyYoshi_weapons[] = {
    "PARTY_WEAPON_PYS_NORMAL",
    "PARTY_WEAPON_PYS_LV1_SHOT",
    "PARTY_WEAPON_PYS_LV2_MINIMINI",
    "PARTY_WEAPON_PYS_LV3",
};

/**
 * Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting them in
 * `*num`.
 */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyYoshiMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTableFlat(work, num, partyYoshi_weapons);
}

// The unit work slot of Yoshi's that scales the pitch of his steps (75 +- 25 with the wobble).
const s32 YOSHI_WORK_STEP_PITCH_SCALE = 5;
// The frames of the wobbling jump.
const s32 YOSHI_YOROYORO_JUMP_FRAMES = 180;

/**
 * The unit's wobbling move to (x, y, z): from where it is, over 180 frames, at the speed that covers the
 * distance along X; a speed above 0 in `*speed` is kept as the unit's move speed first. The speed and the
 * frames back in `*speed` and `*moveCount`; 2 (the GameCube release's btl_yoshi_yoroyoro_jump_calc_param).
 */
s32 YoshiYoroyoroJumpCalcParam(u32 id, f32 x, f32 y, f32 z, f32* speed, f32* moveCount) {
    f32 spd = *speed;
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    if (spd > 0.0f) {
        unit->m_MoveSpeed = spd;
    }
    if (unit->m_MoveSpeed <= 0.0f) {
        unit->m_MoveSpeed = 1.0f;
    }
    SetPositionKeep(unit->m_MoveTargetPosition, x, y, z);
    f32 px = unit->m_Position.get_x();
    f32 py = unit->m_Position.get_y();
    f32 pz = unit->m_Position.get_z();
    SetPositionKeep(unit->m_MoveStartPosition, px, py, pz);
    SetPositionKeep(unit->m_MovePosition, px, py, pz);
    unit->m_MoveAngle = AngleABf(px, pz, x, z);
    f32 dx = x - px;
    f32 dz = z - pz;
    unit->m_MoveDistance = std::sqrt(dx * dx + dz * dz);
    if (dx > 0.0f) {
        unit->m_MoveDirection = 1;
    } else if (dx < 0.0f) {
        unit->m_MoveDirection = -1;
    }
    f32 distance = std::fabs(dx);
    unit->m_MoveDistance = distance;
    unit->m_MoveFrame = YOSHI_YOROYORO_JUMP_FRAMES;
    unit->m_MoveTotalFrame = YOSHI_YOROYORO_JUMP_FRAMES;
    unit->m_JumpSpeed = 0.0f;
    unit->m_MoveSpeed = distance / 180.0f;
    *speed = distance / 180.0f;
    *moveCount = unit->m_MoveFrame;
    return 2;
}

// FAKE: math::SinDeg written out with no debug info. With -g, the DBG_VALUEs of SinEst's `y` and of the
// result's local fall between `x * y` and its use, so the A57 FP load balancing sees no kill and keeps x
// * y in s21; the original recolours it to s22 (irtarget: dropping those two llvm.dbg.value calls alone
// matches).
/** math::SinDeg. */
static __attribute__((nodebug)) f32 SinDegNoDebug(f32 degree) {
    namespace d = nn::util::detail;
    float sign;
    float x = d::ReduceRadian(&sign, nn::util::DegreeToRadian(degree));
    float x2 = x * x;
    float y = d::SinCoefficients[0];
    y = d::SinCoefficients[1] - y * x2;
    y = x2 * y - d::SinCoefficients[2];
    y = d::SinCoefficients[3] + x2 * y;
    y = x2 * y - d::SinCoefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}

/**
 * One frame of the wobbling move (the GameCube release's btl_yoshi_yoroyoro_jump_move): X and Z step towards
 * the target at the move speed, the height eases from the start to the target with a sine wobble of 10 on top,
 * and the step pitch follows the wobble. The native keeps a frame count (20 at the start) in the context's
 * second work variable; the next one, the sweat effect of the GameCube release, stays null. 0 while it moves, 2 once the frames are over (the
 * unit put at the target).
 */
s32 YoshiYoroyoroJumpMove(bool isFirstCall, u32 id, f32 x, f32 y, f32 z, f32 speed, f32 moveCount) {
    f32& timer = as::Context::current()->m_NativeWork2.refFloat();
    void*& sweat = as::Context::current()->m_NativeWorks[0].refPointer();
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    if (isFirstCall) {
        unit->m_MoveMode = MOVEMODE_MOVE;
        timer = 20.0f;
        sweat = nullptr;
    }
    f32 step = unit->m_MoveSpeed * pouch::g_PouchData->fieldTimeStep;
    f32 cx = unit->m_MovePosition.get_x();
    f32 tx = unit->m_MoveTargetPosition.get_x();
    if (cx != tx) {
        if (std::fabs(tx - cx) < step) {
            unit->m_MovePosition.set_x(tx);
        } else {
            unit->m_MovePosition.set_x(cx + step * unit->m_MoveDirection);
        }
    }
    f32 cz = unit->m_MovePosition.get_z();
    f32 tz = unit->m_MoveTargetPosition.get_z();
    if (cz != tz) {
        if (std::fabs(tz - cz) < step) {
            unit->m_MovePosition.set_z(tz);
        } else if (tz - unit->m_MoveStartPosition.get_z() > 0.0f) {
            unit->m_MovePosition.set_z(cz + step);
        } else {
            unit->m_MovePosition.set_z(cz - step);
        }
    }
    f32 total = unit->m_MoveTotalFrame;
    f32 phase = (total - static_cast<s32>(unit->m_MoveFrame) % 90) * 360.0f / 90.0f;
    // FAKE: nodebug: debug values would change the registers.
    __attribute__((nodebug)) f32 sj = SinDegNoDebug(phase + 180.0f);
    f32 sy = unit->m_MoveStartPosition.get_y();
    f32 posY = unit->m_JumpSpeed +
               (sy + (total - unit->m_MoveFrame) * (unit->m_MoveTargetPosition.get_y() - sy) / total);

    f32 jump = sj * 10.0f;
    unit->m_JumpSpeed = jump;
    unit->m_MovePosition.set_y(posY);
    unit->m_UnitWork[YOSHI_WORK_STEP_PITCH_SCALE] = UnitWork(static_cast<s32>(math::SinDeg(phase) * -25.0f + 75.0f));
    unit->m_Position = math::Vec3(unit->m_MovePosition.get_x(), posY, unit->m_MovePosition.get_z());
    f32 frame = pouch::g_PouchData->fieldTimeStep + timer;
    if (frame > 20.0f) {
        frame = 0.0f;
    }
    timer = frame;
    unit->m_MoveFrame -= pouch::g_PouchData->fieldTimeStep;
    if (unit->m_MoveFrame <= 0.0f) {
        unit->m_MoveFrame = 0.0f;
        unit->m_Position = unit->m_MoveTargetPosition;
        return 2;
    }
    return 0;
}

/** The unit's events by index. */
data::BATTLEDATA yoshi_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "yoshi_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyYoshiMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyYoshi_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "party_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER, "partyYoshi_ride_btl_entry_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_yoshi("PARTY_YOSHI_BASIC_PARAM", 0x2000000, "PARTY_YOSHI_REGIST_STATUS", 7,
                             "unitpartsdata_Party_Yoshi", "partyYoshi_init_event", yoshi_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
