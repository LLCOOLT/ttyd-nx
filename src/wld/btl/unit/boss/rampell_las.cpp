// The battle unit data file boss/rampell_las (Doopliss in chapter 8, as Mario and as each partner): fixed
// data for the battle data module.

#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT bossRampellLas_entry_marilyn = {"マリリン(las)", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT bossRampellLas_entry_majolyne = {"マジョリン(las)", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                 math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** Mario's double's events by index. */
data::BATTLEDATA data_table_fmarioRampellLas[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_fmario"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_fmario"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_fmario\t"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Goombella by index. */
data::BATTLEDATA data_table_christine[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_christine"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_christine"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_christine"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_christine"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Koops by index. */
data::BATTLEDATA data_table_nokotarou[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_nokotarou"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_nokotarou"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_nokotarou"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_nokotarou"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Flurrie by index. */
data::BATTLEDATA data_table_clauda[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_clauda"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_clauda"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_clauda"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_clauda"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Yoshi by index. */
data::BATTLEDATA data_table_yoshi[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_yoshi"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_yoshi"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_yoshi"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_yoshi"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Vivian by index. */
data::BATTLEDATA data_table_vivian[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_vivian"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_vivian"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_vivian"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_vivian"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Bobbery by index. */
data::BATTLEDATA data_table_barrel[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_barrel"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_barrel"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_barrel"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_barrel"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of Doopliss as Ms. Mowz by index. */
data::BATTLEDATA data_table_chuchurina[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event_chuchurina"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_chuchurina"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_chuchurina"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_chuchurina"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_rampell_las by index. */
data::BATTLEDATA bossRampellLas_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_rampell_las("ENEMY_RAMPELL_LAS_BASIC_PARAM", UNITATTR_NULL, "ENEMY_RAMPELL_LAS_REGIST_STATUS",
                                   2, "bossRampellLas_parts", "bossRampellLas_init_event", bossRampellLas_data_table);

/** Adds the boss's entry units and data tables to the battle data module. */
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
