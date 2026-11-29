// The battle unit data file boss/rampell_las: fixed data for the battle data module.

#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT bossRampellLas_entry_marilyn = {"マリリン(las)", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT bossRampellLas_entry_majolyne = {"マジョリン(las)", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA data_table_fmarioRampellLas[] = {
    {9, "attack_declare_event_fmario"},
    {51, "predead_event_fmario"},
    {52, "dead_event_fmario\t"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::BATTLEDATA data_table_christine[] = {
    {9, "attack_declare_event_christine"},
    {51, "predead_event_christine"},
    {52, "dead_event_christine"},
    {62, "btldefaultevt_Reaction_christine"},
    {0, 0},
};

data::BATTLEDATA data_table_nokotarou[] = {
    {9, "attack_declare_event_nokotarou"},
    {51, "predead_event_nokotarou"},
    {52, "dead_event_nokotarou"},
    {15, "dmg_turn_event"},
    {62, "btldefaultevt_Reaction_nokotarou"},
    {0, 0},
};

data::BATTLEDATA data_table_clauda[] = {
    {9, "attack_declare_event_clauda"},
    {51, "predead_event_clauda"},
    {52, "dead_event_clauda"},
    {62, "btldefaultevt_Reaction_clauda"},
    {0, 0},
};

data::BATTLEDATA data_table_yoshi[] = {
    {9, "attack_declare_event_yoshi"},
    {51, "predead_event_yoshi"},
    {52, "dead_event_yoshi"},
    {62, "btldefaultevt_Reaction_yoshi"},
    {0, 0},
};

data::BATTLEDATA data_table_vivian[] = {
    {9, "attack_declare_event_vivian"},
    {51, "predead_event_vivian"},
    {52, "dead_event_vivian"},
    {27, "counter_damage_event"},
    {28, "counter_damage_event"},
    {29, "counter_damage_event"},
    {30, "counter_damage_event"},
    {31, "counter_damage_event"},
    {32, "counter_damage_event"},
    {33, "counter_damage_event"},
    {34, "counter_damage_event"},
    {35, "counter_damage_event"},
    {36, "counter_damage_event"},
    {37, "counter_damage_event"},
    {62, "btldefaultevt_Reaction_vivian"},
    {0, 0},
};

data::BATTLEDATA data_table_barrel[] = {
    {9, "attack_declare_event_barrel"},
    {51, "predead_event_barrel"},
    {52, "dead_event_barrel"},
    {62, "btldefaultevt_Reaction_barrel"},
    {0, 0},
};

data::BATTLEDATA data_table_chuchurina[] = {
    {9, "attack_declare_event_chuchurina"},
    {51, "predead_event_chuchurina"},
    {52, "dead_event_chuchurina"},
    {62, "btldefaultevt_Reaction_chuchurina"},
    {0, 0},
};

data::BATTLEDATA bossRampellLas_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {9, "attack_declare_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_rampell_las("ENEMY_RAMPELL_LAS_BASIC_PARAM", 0, "ENEMY_RAMPELL_LAS_REGIST_STATUS", 2,
                                   "bossRampellLas_parts", "bossRampellLas_init_event", bossRampellLas_data_table);

// Adds the boss's entry units and data tables to the battle data module.
// 0x7100705860
void bossRampellLasAddData() {
    data::AddEntryUnit("bossRampellLas_entry_marilyn", &bossRampellLas_entry_marilyn);
    data::AddEntryUnit("bossRampellLas_entry_majolyne", &bossRampellLas_entry_majolyne);
    data::AddBattleData("bossRampellLas_data_table", bossRampellLas_data_table);
    data::AddBattleData("data_table_fmarioRampellLas", data_table_fmarioRampellLas);
    data::AddBattleData("data_table_christine", data_table_christine);
    data::AddBattleData("data_table_nokotarou", data_table_nokotarou);
    data::AddBattleData("data_table_clauda", data_table_clauda);
    data::AddBattleData("data_table_yoshi", data_table_yoshi);
    data::AddBattleData("data_table_vivian", data_table_vivian);
    data::AddBattleData("data_table_barrel", data_table_barrel);
    data::AddBattleData("data_table_chuchurina", data_table_chuchurina);
}

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
