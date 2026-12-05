// The battle unit data that main defines itself, added to the battle data module before the
// unit ELFs load (wld::btl::data::AddMainUnitData, called once the ELFs are read).

#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {

namespace unit {
// FAKE: hidden declarations: main reaches the unit tables with adrp/add (docs/FAKES.md).
#pragma GCC visibility push(hidden)
// TODO: each table is defined in its unit's file, in that file's namespace (unit::enemy,
// unit::party, unit::boss, ...); these declarations stand in for those headers.
extern data::ENTRYUNIT entry_koura;
extern data::ENTRYUNIT partyBarrel_entry_bomzou;
extern data::BATTLEDATA data_table_kuribo[];
extern data::ENTRYUNIT entry_npc_christine;
extern data::BATTLEDATA nokonoko_data_table[];
extern data::ENTRYUNIT entry_gesso_left_arm_entry_data;
extern data::ENTRYUNIT entry_gesso_right_arm_entry_data;
extern data::BATTLEDATA btl_kamec_data_table_sky[];
extern data::BATTLEDATA btl_kamec_data_table_sky_bunsin[];
extern data::ENTRYUNIT btl_kamec_entry_kamec;
extern data::ENTRYUNIT entry_togenoko;
extern data::ENTRYUNIT entry_chorogun;
extern data::UNITPARTSFIXDATA chorobonGundan_parts[];
extern data::ENTRYUNIT entry_honenoko;
extern data::ENTRYUNIT entry_barriern_satellite_normal;
extern data::ENTRYUNIT entry_barriern_satellite_z;
extern data::ENTRYUNIT entry_barriern_satellite_custom;
extern data::ENTRYUNIT entry_rocket_punch;
extern data::ENTRYUNIT entry_rocket_punch_Mkii;
extern data::ENTRYUNIT entry_marilyn;
extern data::ENTRYUNIT entry_majolyne;
extern data::ENTRYUNIT entry_sambo;
extern data::ENTRYUNIT entry_sambo_mummy;
extern data::ENTRYUNIT entry_togezo_hyper;
extern data::BATTLEDATA bomhei_data_table_spark[];
extern data::BATTLEDATA kamecRed_data_table_sky_bunsin[];
extern data::ENTRYUNIT kamecRed_entry_kamec;
extern data::BATTLEDATA kamecWhite_data_table_sky_bunsin[];
extern data::ENTRYUNIT kamecWhite_entry_kamec;
extern data::BATTLEDATA kamecGreen_data_table_sky_bunsin[];
extern data::ENTRYUNIT kamecGreen_entry_kamec;
extern data::ENTRYUNIT entry_kamec_obaba;
extern data::ENTRYUNIT entry_gullible_christine;
extern data::ENTRYUNIT entry_gullible_nokotarou;
extern data::ENTRYUNIT entry_gullible_clauda;
extern data::ENTRYUNIT entry_gullible_yoshi;
extern data::ENTRYUNIT entry_hermos;
extern data::ENTRYUNIT entry_phantom;
extern data::ENTRYUNIT entry_kenkyu;
extern data::ENTRYUNIT entry_group1;
extern data::ENTRYUNIT entry_group2;
extern data::ENTRYUNIT entry_group3;
extern data::ENTRYUNIT entry_rapier;
extern data::ENTRYUNIT entry_sword;
extern data::ENTRYUNIT entry_saber;
extern data::ENTRYUNIT entry_killer;
extern data::ENTRYUNIT entry_boss_moamoa_tentacle_a;
extern data::ENTRYUNIT entry_boss_moamoa_tentacle_b;
extern data::ENTRYUNIT entry_boss_moamoa_tentacle_c;
extern data::ENTRYUNIT entry_boss_moamoa_mouth;
extern data::ENTRYUNIT entry_karon;
extern data::ENTRYUNIT entry_killer_super;
extern data::ENTRYUNIT entry_mahorn_super;
extern data::ENTRYUNIT entry_mahorn_custom;
extern data::ENTRYUNIT entry_batten_satellite;
extern data::ENTRYUNIT entry_shadow_queen;
extern data::ENTRYUNIT entry_shadow_hand_1;
extern data::ENTRYUNIT entry_shadow_hand_2;
extern data::ENTRYUNIT entry_shadow_hand_small;
extern data::ENTRYUNIT entry_shadow_hand_1_muteki;
extern data::ENTRYUNIT entry_shadow_hand_2_muteki;
extern data::ENTRYUNIT entry_shadow_hand_small_muteki;
extern data::ENTRYUNIT entry_prince_mash;
namespace boss {
void bossRampellLasAddData();
}  // namespace boss
extern data::ENTRYUNIT entry_togezo;
extern data::ENTRYUNIT entry_chorobon;
extern data::BATTLEDATA kamecRed_data_table_sky[];
extern data::BATTLEDATA kamecWhite_data_table_sky[];
extern data::BATTLEDATA kamecGreen_data_table_sky[];
extern data::ENTRYUNIT entry_togenoko_ace;
extern data::ENTRYUNIT entry_bubble;
extern data::ENTRYUNIT entry_claw;
// The actors of the play (enemy::act_mario_entry): main reaches the array with adrp/add, but a global
// defined in another file is reached through the GOT, so this stands in for it.
extern data::ENTRYUNIT act_mario_actors[];
extern data::ENTRYUNIT entry_lecture_frankli;
#pragma GCC visibility pop
extern data::BATTLEDATA bossKanbu3_data_table2[];
extern data::BATTLEDATA togezo_data_table[];
extern data::BATTLEDATA met_data_table[];
extern data::BATTLEDATA kamecRed_data_table[];
extern data::BATTLEDATA kamecWhite_data_table[];
extern data::BATTLEDATA kamecGreen_data_table[];
extern data::BATTLEDATA togenokoAce_data_table[];
extern data::BATTLEDATA bossRampell_data_table_fmario[];
extern data::BATTLEDATA btl_kamec_data_table[];
extern data::BATTLEDATA btl_kamec_data_table_bunsin[];
extern data::BATTLEDATA togenokoNormal_data_table[];
extern data::BATTLEDATA togenokoNormal_data_table_turn[];
extern data::BATTLEDATA togenokoNormal_data_table_guard[];
extern data::BATTLEDATA togezo_data_table_turn[];
extern data::BATTLEDATA togezo_data_table_guard[];
extern data::BATTLEDATA met_data_table_ceil[];
extern data::BATTLEDATA togemet_data_table[];
extern data::BATTLEDATA togemet_data_table_ceil[];
extern data::BATTLEDATA crimson_met_data_table[];
extern data::BATTLEDATA crimson_met_data_table_ceil[];
extern data::BATTLEDATA crimson_togemet_data_table[];
extern data::BATTLEDATA crimson_togemet_data_table_ceil[];
extern data::BATTLEDATA kamecRed_data_table_bunsin[];
extern data::BATTLEDATA kamecWhite_data_table_bunsin[];
extern data::BATTLEDATA kamecGreen_data_table_bunsin[];
extern data::BATTLEDATA togenokoAce_data_table_turn[];
extern data::BATTLEDATA togenokoAce_data_table_guard[];
namespace enemy {
// christine, yoshi and vivian entries are every other element of one table
extern data::ENTRYUNIT entry_party_christine[];
}  // namespace enemy
}  // namespace unit

namespace data {

// 0x71004702e0
void AddMainUnitData() {
    AddEntryUnit("entry_koura", &unit::entry_koura);
    AddEntryUnit("partyBarrel_entry_bomzou", &unit::partyBarrel_entry_bomzou);
    AddBattleData("data_table_kuribo", unit::data_table_kuribo);
    AddEntryUnit("entry_npc_christine", &unit::entry_npc_christine);
    AddBattleData("nokonoko_data_table", unit::nokonoko_data_table);
    AddEntryUnit("entry_gesso_left_arm_entry_data", &unit::entry_gesso_left_arm_entry_data);
    AddEntryUnit("entry_gesso_right_arm_entry_data", &unit::entry_gesso_right_arm_entry_data);
    AddBattleData("btl_kamec_data_table", unit::btl_kamec_data_table);
    AddBattleData("btl_kamec_data_table_bunsin", unit::btl_kamec_data_table_bunsin);
    AddBattleData("btl_kamec_data_table_sky", unit::btl_kamec_data_table_sky);
    AddBattleData("btl_kamec_data_table_sky_bunsin", unit::btl_kamec_data_table_sky_bunsin);
    AddEntryUnit("btl_kamec_entry_kamec", &unit::btl_kamec_entry_kamec);
    AddBattleData("togenokoNormal_data_table", unit::togenokoNormal_data_table);
    AddBattleData("togenokoNormal_data_table_turn", unit::togenokoNormal_data_table_turn);
    AddBattleData("togenokoNormal_data_table_guard", unit::togenokoNormal_data_table_guard);
    AddEntryUnit("entry_togenoko", &unit::entry_togenoko);
    AddEntryUnit("entry_chorogun", &unit::entry_chorogun);
    AddUnitPartsFixData("chorobonGundan_parts", unit::chorobonGundan_parts);
    AddEntryUnit("entry_honenoko", &unit::entry_honenoko);
    AddEntryUnit("entry_barriern_satellite_normal", &unit::entry_barriern_satellite_normal);
    AddEntryUnit("entry_barriern_satellite_z", &unit::entry_barriern_satellite_z);
    AddEntryUnit("entry_barriern_satellite_custom", &unit::entry_barriern_satellite_custom);
    AddEntryUnit("entry_rocket_punch", &unit::entry_rocket_punch);
    AddEntryUnit("entry_rocket_punch_Mkii", &unit::entry_rocket_punch_Mkii);
    AddEntryUnit("entry_marilyn", &unit::entry_marilyn);
    AddEntryUnit("entry_majolyne", &unit::entry_majolyne);
    AddEntryUnit("entry_sambo", &unit::entry_sambo);
    AddEntryUnit("entry_sambo_mummy", &unit::entry_sambo_mummy);
    AddBattleData("togezo_data_table", unit::togezo_data_table);
    AddBattleData("togezo_data_table_turn", unit::togezo_data_table_turn);
    AddBattleData("togezo_data_table_guard", unit::togezo_data_table_guard);
    AddEntryUnit("entry_togezo", &unit::entry_togezo);
    AddEntryUnit("entry_togezo_hyper", &unit::entry_togezo_hyper);
    AddBattleData("bomhei_data_table_spark", unit::bomhei_data_table_spark);
    AddEntryUnit("entry_party_christine", unit::enemy::entry_party_christine);
    AddEntryUnit("entry_party_yoshi", &unit::enemy::entry_party_christine[2]);
    AddBattleData("met_data_table", unit::met_data_table);
    AddBattleData("met_data_table_ceil", unit::met_data_table_ceil);
    AddBattleData("togemet_data_table", unit::togemet_data_table);
    AddBattleData("togemet_data_table_ceil", unit::togemet_data_table_ceil);
    AddBattleData("crimson_met_data_table", unit::crimson_met_data_table);
    AddBattleData("crimson_met_data_table_ceil", unit::crimson_met_data_table_ceil);
    AddBattleData("crimson_togemet_data_table", unit::crimson_togemet_data_table);
    AddBattleData("crimson_togemet_data_table_ceil", unit::crimson_togemet_data_table_ceil);
    AddEntryUnit("entry_chorobon", &unit::entry_chorobon);
    AddBattleData("kamecRed_data_table", unit::kamecRed_data_table);
    AddBattleData("kamecRed_data_table_bunsin", unit::kamecRed_data_table_bunsin);
    AddBattleData("kamecRed_data_table_sky", unit::kamecRed_data_table_sky);
    AddBattleData("kamecRed_data_table_sky_bunsin", unit::kamecRed_data_table_sky_bunsin);
    AddEntryUnit("kamecRed_entry_kamec", &unit::kamecRed_entry_kamec);
    AddBattleData("kamecWhite_data_table", unit::kamecWhite_data_table);
    AddBattleData("kamecWhite_data_table_bunsin", unit::kamecWhite_data_table_bunsin);
    AddBattleData("kamecWhite_data_table_sky", unit::kamecWhite_data_table_sky);
    AddBattleData("kamecWhite_data_table_sky_bunsin", unit::kamecWhite_data_table_sky_bunsin);
    AddEntryUnit("kamecWhite_entry_kamec", &unit::kamecWhite_entry_kamec);
    AddBattleData("kamecGreen_data_table", unit::kamecGreen_data_table);
    AddBattleData("kamecGreen_data_table_bunsin", unit::kamecGreen_data_table_bunsin);
    AddBattleData("kamecGreen_data_table_sky", unit::kamecGreen_data_table_sky);
    AddBattleData("kamecGreen_data_table_sky_bunsin", unit::kamecGreen_data_table_sky_bunsin);
    AddEntryUnit("kamecGreen_entry_kamec", &unit::kamecGreen_entry_kamec);
    AddBattleData("togenokoAce_data_table", unit::togenokoAce_data_table);
    AddBattleData("togenokoAce_data_table_turn", unit::togenokoAce_data_table_turn);
    AddBattleData("togenokoAce_data_table_guard", unit::togenokoAce_data_table_guard);
    AddEntryUnit("entry_togenoko_ace", &unit::entry_togenoko_ace);
    AddEntryUnit("entry_kamec_obaba", &unit::entry_kamec_obaba);
    AddEntryUnit("entry_gullible_christine", &unit::entry_gullible_christine);
    AddEntryUnit("entry_gullible_nokotarou", &unit::entry_gullible_nokotarou);
    AddEntryUnit("entry_gullible_clauda", &unit::entry_gullible_clauda);
    AddEntryUnit("entry_gullible_yoshi", &unit::entry_gullible_yoshi);
    AddEntryUnit("entry_party_vivian", &unit::enemy::entry_party_christine[4]);
    AddBattleData("bossRampell_data_table_fmario", unit::bossRampell_data_table_fmario);
    unit::boss::bossRampellLasAddData();
    AddEntryUnit("entry_bubble", &unit::entry_bubble);
    AddEntryUnit("entry_hermos", &unit::entry_hermos);
    AddEntryUnit("entry_phantom", &unit::entry_phantom);
    AddEntryUnit("entry_kenkyu", &unit::entry_kenkyu);
    AddEntryUnit("entry_group1", &unit::entry_group1);
    AddEntryUnit("entry_group2", &unit::entry_group2);
    AddEntryUnit("entry_group3", &unit::entry_group3);
    AddBattleData("bossKanbu3_data_table2", unit::bossKanbu3_data_table2);
    AddEntryUnit("entry_claw", &unit::entry_claw);
    AddEntryUnit("entry_rapier", &unit::entry_rapier);
    AddEntryUnit("entry_sword", &unit::entry_sword);
    AddEntryUnit("entry_saber", &unit::entry_saber);
    AddEntryUnit("entry_killer", &unit::entry_killer);
    AddEntryUnit("entry_boss_moamoa_tentacle_a", &unit::entry_boss_moamoa_tentacle_a);
    AddEntryUnit("entry_boss_moamoa_tentacle_b", &unit::entry_boss_moamoa_tentacle_b);
    AddEntryUnit("entry_boss_moamoa_tentacle_c", &unit::entry_boss_moamoa_tentacle_c);
    AddEntryUnit("entry_boss_moamoa_mouth", &unit::entry_boss_moamoa_mouth);
    AddEntryUnit("entry_karon", &unit::entry_karon);
    AddEntryUnit("entry_killer_super", &unit::entry_killer_super);
    AddEntryUnit("entry_mahorn_super", &unit::entry_mahorn_super);
    AddEntryUnit("entry_mahorn_custom", &unit::entry_mahorn_custom);
    AddEntryUnit("entry_batten_satellite", &unit::entry_batten_satellite);
    AddEntryUnit("entry_shadow_queen", &unit::entry_shadow_queen);
    AddEntryUnit("entry_shadow_hand_1", &unit::entry_shadow_hand_1);
    AddEntryUnit("entry_shadow_hand_2", &unit::entry_shadow_hand_2);
    AddEntryUnit("entry_shadow_hand_small", &unit::entry_shadow_hand_small);
    AddEntryUnit("entry_shadow_hand_1_muteki", &unit::entry_shadow_hand_1_muteki);
    AddEntryUnit("entry_shadow_hand_2_muteki", &unit::entry_shadow_hand_2_muteki);
    AddEntryUnit("entry_shadow_hand_small_muteki", &unit::entry_shadow_hand_small_muteki);
    AddEntryUnit("entry_prince_mash", &unit::entry_prince_mash);
    AddEntryUnit("act_clauda", &unit::act_mario_actors[0]);
    AddEntryUnit("act_teresa1", &unit::act_mario_actors[1]);
    AddEntryUnit("act_teresa2", &unit::act_mario_actors[2]);
    AddEntryUnit("act_atomic_teresa", &unit::act_mario_actors[3]);
    AddEntryUnit("act_kinopio1", &unit::act_mario_actors[4]);
    AddEntryUnit("act_kinopio2", &unit::act_mario_actors[5]);
    AddEntryUnit("act_kinopiko", &unit::act_mario_actors[6]);
    AddEntryUnit("act_christine", &unit::act_mario_actors[7]);
    AddEntryUnit("entry_lecture_frankli", &unit::entry_lecture_frankli);
}

}  // namespace data

}  // namespace btl
}  // namespace wld
