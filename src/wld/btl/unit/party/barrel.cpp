// The battle unit data file party/barrel (Admiral Bobbery): fixed data for the battle data
// module, and the flight of his thrown bomb.
// FIXME: data/units.csv puts these three functions (0x7100abb0e0-0x7100abbac0) at the end of
// ui/hud/tou_ranking; the static initialiser 0x7100abb920 fills PARTY_BARREL_BASIC_PARAM, so they
// are this data file's. The file name is invented after the data's names.

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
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
    if (isFirstCall) {
        unit->m_MovePosition = unit->m_Position;
        s32 count = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (wp->m_Units[i] != nullptr && wp->m_Units[i]->m_KindId == KIND_ID_SHOT_SPREAD) {
                count++;
            }
        }
        // FIXME: main adds a float global times 0 here (0x7100f0d000's target).
        unit->m_MoveAngle = 90.0f + static_cast<f32>(count != 0 ? static_cast<s32>(id) % count : static_cast<s32>(id));
        unit->m_FallAccel = 0.2f;
        f32 strength = static_cast<f32>(static_cast<s32>(power * 0.1f));
        f32 radians = nn::util::DegreeToRadian(static_cast<f32>(angle));
        unit->m_JumpSpeed = nn::util::CosEst(radians) * strength * 0.9f * 0.8f;
        unit->m_MoveSpeed = nn::util::SinEst(radians) * strength * 0.75f * 0.8f;
    }
    f32 time = pouch::g_PouchData->fieldTimeStep;
    math::Vec3 pos = unit->m_MovePosition;
    f32 floor = 0.0f;
    if (time <= 0.0f) {
        // FIXME: without time the position is copied with its components moved round (main's
        // lane shuffle), and the shot counts as landed.
        unit->m_Position = unit->m_MovePosition;
    } else {
        do {
            f32 step = std::fmin(time, 1.0f);
            f32 jump = unit->m_JumpSpeed;
            unit->m_JumpSpeed = jump - step * unit->m_FallAccel;
            pos.set_y(pos.get_y() + jump * step);
            unit->m_MovePosition = pos;
            f32 posX = pos.get_x();
            f32 posZ = pos.get_z();
            MovePos(step * unit->m_MoveSpeed, unit->m_MoveAngle, &posX, &posZ);
            pos.set_x(posX);
            pos.set_z(posZ);
            unit->m_MovePosition = pos;
            floor = 0.0f;
            if (pos.get_z() > g_BattleWork->m_StageData->m_Depth) {
                floor = g_BattleWork->m_StageData->m_AudienceAreaHeight;
            }
            if (!(floor < pos.get_y())) {
                break;
            }
            time -= step;
        } while (time > 0.0f);
        unit->m_Position = pos;
        if (floor < pos.get_y()) {
            return 0;
        }
    }
    unit->m_Position = math::Vec3(pos.get_x(), floor, pos.get_z());
    *x = pos.get_x();
    *y = floor;
    *z = unit->m_MovePosition.get_z();
    *speed = unit->m_MoveSpeed;
    return 1;
}

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on,
// counting them in `*num`.
// 0x7100abb4c0
__attribute__((visibility("hidden"))) void partyBarrelMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, "PARTY_WEAPON_PBM_NORMAL", "PARTY_WEAPON_PBM_LV1", "PARTY_WEAPON_PBM_LV2",
                         "PARTY_WEAPON_PBM_LV3");
}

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

// TODO: the static initialiser (0x7100abb920) also fills an object at 0x7102616e70 before the
// table: the name "NPCボムゾウ", the words 2 and 0x4000001, two 1000.0f and zeros (not mapped).

data::UNITFIXDATA unit_barrel("PARTY_BARREL_BASIC_PARAM", 0x2000000, "PARTY_BARREL_REGIST_STATUS", 1,
                              "unitpartsdata_Party_Barrel", "partyBarrel_init_event", barrel_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld

// 0x7100abb920 (_GLOBAL__sub_I_barrel.cpp): the initialisers of barrel_data_table and unit_barrel.
