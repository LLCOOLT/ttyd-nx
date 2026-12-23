// The battle unit data file party/barrel (Admiral Bobbery): fixed data for the battle data
// module, and the flight of his thrown bomb.
// FIXME: data/units.csv puts these three functions (0x7100abb0e0-0x7100abbac0) at the end of
// ui/hud/tou_ranking; the static initialiser 0x7100abb920 fills PARTY_BARREL_BASIC_PARAM, so they
// are this data file's. The file name is invented after the data's names.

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

// The unit kind the throw counts to spread the shots' directions (BTLUNIT::m_KindId).
const s32 KIND_ID_SHOT_SPREAD = 3;

namespace party {

// One frame of the flight of the shot of unit `id`, thrown at `angle` degrees with `power`: it
// rises and falls by the unit's fall acceleration and moves along its move angle until it lands,
// on the stage or on the audience's area beyond its depth. The landing place and the move speed
// back in `*x`, `*y`, `*z` and `*speed`; 0 while it flies, 1 once it has landed.
// 0x7100abb0e0
s32 ShotMove(bool isFirstCall, u32 id, s32 angle, s32 power, f32* x, f32* y, f32* z, f32* speed) {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* unit = id < UNIT_MAX ? wp->m_Units[id] : nullptr;
    s32 strength = power * 0.1f;
    if (isFirstCall) {
        unit->m_MovePosition = unit->m_Position;
        s32 count = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (wp->m_Units[i] != nullptr && wp->m_Units[i]->m_KindId == KIND_ID_SHOT_SPREAD) {
                count++;
            }
        }
        // Straight along +X (90), fanned out one degree per shot.
        unit->m_MoveAngle = wld::AngleABf(0.0f, 0.0f, 1.0f, 0.0f) + static_cast<f32>(static_cast<s32>(id) % count);
        unit->m_FallAccel = 0.2f;
        f32 radians = nn::util::DegreeToRadian(static_cast<f32>(angle));
        f32 force = static_cast<f32>(strength);
        unit->m_JumpSpeed = nn::util::CosEst(radians) * force * 0.9f * 0.8f;
        unit->m_MoveSpeed = nn::util::SinEst(radians) * force * 0.75f * 0.8f;
    }
    f32 time = pouch::g_PouchData->fieldTimeStep;
    // Steps of at most one frame. The landing test is the negated rise test, and the step is taken
    // off with its own fmin, as the original's code shows.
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

// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyBarrel_weapons[] = {
    "PARTY_WEAPON_PBM_NORMAL",
    "PARTY_WEAPON_PBM_LV1",
    "PARTY_WEAPON_PBM_LV2",
    "PARTY_WEAPON_PBM_LV3",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on,
// counting them in `*num`.
// 0x7100abb4c0
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyBarrelMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyBarrel_weapons);
}

data::ENTRYUNIT entry_npc_barrel = {"NPCボムゾウ", 2, 0x4000001, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA barrel_data_table[] = {
    {5, "barrel_appeal_event"},
    {6, "attack_audience_event"},
    {1, reinterpret_cast<void*>(partyBarrelMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyBarrel_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {71, "lvup_delete_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {8, "partyBarrel_recovery_event"},
    {0, 0},
};

data::UNITFIXDATA unit_barrel("PARTY_BARREL_BASIC_PARAM", 0x2000000, "PARTY_BARREL_REGIST_STATUS", 1,
                              "unitpartsdata_Party_Barrel", "partyBarrel_init_event", barrel_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld

// 0x7100abb920 (_GLOBAL__sub_I_barrel.cpp): the initialisers of barrel_data_table and unit_barrel.
