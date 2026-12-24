// The battle unit data file party/barrel (Admiral Bobbery): fixed data for the battle data module, and the flight of
// the Bob-ombs of his Bomb Squad. The file name is invented after the data's names.

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

namespace party {

/**
 * One frame of the flight of the shot of unit `id`, thrown at `angle` degrees with `power`: it rises and falls
 * by the unit's fall acceleration and moves along its move angle until it lands, on the stage or on the
 * audience's area beyond its depth. The landing place and the move speed back in `*x`, `*y`, `*z` and
 * `*speed`; 0 while it flies, 1 once it has landed.
 */
s32 ShotMove(bool isFirstCall, u32 id, s32 angle, s32 power, f32* x, f32* y, f32* z, f32* speed) {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* unit = id < UNIT_MAX ? wp->m_Units[id] : nullptr;
    s32 strength = power * 0.1f;
    if (isFirstCall) {
        unit->m_MovePosition = unit->m_Position;
        s32 count = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (wp->m_Units[i] != nullptr && wp->m_Units[i]->m_KindId == UNITKIND_NPC) {
                count++;
            }
        }
        // Straight to the right, fanned out one degree per shot (the NPCs of a battle are the shots).
        unit->m_MoveAngle = wld::AngleABf(0.0f, 0.0f, 1.0f, 0.0f) + static_cast<f32>(static_cast<s32>(id) % count);
        unit->m_FallAccel = 0.2f;
        f32 radians = nn::util::DegreeToRadian(static_cast<f32>(angle));
        f32 force = static_cast<f32>(strength);
        unit->m_JumpSpeed = nn::util::CosEst(radians) * force * 0.9f * 0.8f;
        unit->m_MoveSpeed = nn::util::SinEst(radians) * force * 0.75f * 0.8f;
    }
    f32 time = pouch::g_PouchData->fieldTimeStep;
    // Steps of at most one frame.
    // FAKE: the landing test is written as `!(posY > floor)`, and the step is worked out again to take it off, because
    // only so the code comes out as in the original.
    f32 floor;
    f32 posY;
    if (time > 0.0f) {
        do {
            f32 step = std::fmin(time, 1.0f);
            f32 jump = unit->m_JumpSpeed;
            f32 posX = unit->m_MovePosition.get_x();
            unit->m_JumpSpeed = jump - step * unit->m_FallAccel;
            unit->m_MovePosition.set_y(unit->m_MovePosition.get_y() + jump * step);
            f32 posZ = unit->m_MovePosition.get_z();
            MovePos(step * unit->m_MoveSpeed, unit->m_MoveAngle, &posX, &posZ);
            unit->m_MovePosition.set_x(posX);
            unit->m_MovePosition.set_z(posZ);
            floor = 0.0f;
            if (!(g_BattleWork->m_StageData->m_Depth >= posZ)) {
                floor = g_BattleWork->m_StageData->m_AudienceAreaHeight;
            }
            posY = unit->m_MovePosition.get_y();
            if (!(posY > floor)) {
                break;
            }
            time -= std::fmin(time, 1.0f);
        } while (time > 0.0f);
    } else {
        posY = unit->m_MovePosition.get_y();
    }
    unit->m_Position = unit->m_MovePosition;
    unit->m_Position.SetY(posY);
    unit->m_Position.SetZ(unit->m_MovePosition.get_z());
    bool landed = !(posY > floor);
    if (!landed) {
        return 0;
    }
    unit->m_Position = unit->m_MovePosition;
    unit->m_Position.SetY(floor);
    unit->m_Position.SetZ(unit->m_MovePosition.get_z());
    *x = unit->m_MovePosition.get_x();
    *y = floor;
    *z = unit->m_MovePosition.get_z();
    *speed = unit->m_MoveSpeed;
    return 1;
}

/** The partner's moves. */
// FAKE: `used`: without it the optimiser takes the table apart.
__attribute__((used)) const char* partyBarrel_weapons[] = {
    "PARTY_WEAPON_PBM_NORMAL",
    "PARTY_WEAPON_PBM_LV1",
    "PARTY_WEAPON_PBM_LV2",
    "PARTY_WEAPON_PBM_LV3",
};

/** Fills the command menu's list with the moves of the partner's rank, from entry `*num` on; counts them in `*num`. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyBarrelMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyBarrel_weapons);
}

data::ENTRYUNIT entry_npc_barrel = {"NPCボムゾウ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE,
                                    math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA barrel_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "barrel_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyBarrelMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyBarrel_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "party_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_EVT_LVUP_DELETE, "lvup_delete_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "partyBarrel_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_barrel("PARTY_BARREL_BASIC_PARAM", UNITATTR_HPGaugeOff, "PARTY_BARREL_REGIST_STATUS", 1,
                              "unitpartsdata_Party_Barrel", "partyBarrel_init_event", barrel_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
