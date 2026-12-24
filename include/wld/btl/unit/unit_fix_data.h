#pragma once

// The fixed data of the battle unit kinds and the units they place, defined by the data files under
// src/wld/btl/unit/{boss,enemy,mario,mapobj,npc,party}. Each file holds a kind's UNITFIXDATA, its
// data tables (data::BATTLEDATA, wld/btl/unit/btlunit.h) and the ENTRYUNITs of the units it summons.
// The files' static initialisers fill them all; the battle data module registers them by name (g_UnitFixDataTable
// by the kind's Japanese name, g_EntryUnitTable and g_BattleDataTable by the variable's name, in
// src/wld/btl/data/). The strings name script functions and rows of the battle's data files. What a unit does is
// in its scripts, which are not part of this repository.

#include "math/vector.h"
#include "types.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace data {

/**
 * The fixed data of a unit kind (RTTI wld::btl::data::UNITFIXDATA, the entries of
 * g_UnitFixDataTable, registered under the kind's Japanese name).
 */
struct UNITFIXDATA {
    UNITFIXDATA(const char* basicParam, u32 attribute, const char* registStatus, u8 partsNum, const char* parts,
                const char* initEvent, BATTLEDATA* dataTable)
        : m_BasicParam(basicParam), m_Attribute(attribute), m_RegistStatus(registStatus), m_PartsNum(partsNum),
          m_Parts(parts), m_InitEvent(initEvent), m_DataTable(dataTable), pad_38(0) {}

    // The names of the kind's entries in g_UnitDataTable ("ENEMY_KURIBOO_BASIC_PARAM") and
    // g_RegistTable.
    const char* m_BasicParam;
    // The attributes the unit starts with (unit::UNITATTR_*).
    u32 m_Attribute;
    const char* m_RegistStatus;
    // The number of its parts.
    u8 m_PartsNum;
    // The name of the kind's parts in g_UnitPartsFixDataTable.
    const char* m_Parts;
    // The event the unit starts with.
    const char* m_InitEvent;
    // The events and values the unit gives by index (BTLUNIT::getData), ended by an index of 0.
    BATTLEDATA* m_DataTable;
    s32 pad_38;
};

/**
 * A unit a battle places (RTTI wld::btl::data::ENTRYUNIT, the entries of g_EntryUnitTable), laid
 * out like the GameCube game's BattleUnitSetup.
 */
struct ENTRYUNIT {
    // The unit kind, by its name in g_UnitFixDataTable.
    const char* m_Name;
    // unit::BTL_BELONG_*.
    s32 m_Alliance;
    // The phase the unit moves in (seq::UNITMOVEPHASE_*).
    u32 m_AttackPhase;
    math::Vec3 m_Position;
    s16 m_HitSortOffset;         // 0x20
    s16 pad_22;                  // 0x22
    s32 m_UnitWork[4];           // 0x24
    const void* m_ItemDropTable; // 0x38
};
static_assert(sizeof(ENTRYUNIT) == 0x40, "ENTRYUNIT layout");

}  // namespace data

// The unit kinds' fixed data, which data::SetupTables registers by the kinds' Japanese names.
namespace unit {
// Names invented from the kinds' Japanese names.
extern data::UNITFIXDATA unit_barrel;
extern data::UNITFIXDATA unit_shudan_chorobon;
extern data::UNITFIXDATA unit_batten_leader;
extern data::UNITFIXDATA unit_hyper_togezo;
extern data::UNITFIXDATA unit_tatsujin_kinopio;
extern data::UNITFIXDATA unit_koburon;
extern data::UNITFIXDATA unit_prince_mush;
extern data::UNITFIXDATA unit_prince_mush_bunshin;
}  // namespace unit
namespace unit {
namespace boss {
extern data::UNITFIXDATA unit_kanbu1;
extern data::UNITFIXDATA unit_gesso;
extern data::UNITFIXDATA unit_gesso_left_arm;
extern data::UNITFIXDATA unit_gesso_right_arm;
extern data::UNITFIXDATA unit_vivian1;
extern data::UNITFIXDATA unit_marilyn1;
extern data::UNITFIXDATA unit_majolyne1;
extern data::UNITFIXDATA unit_magnum_battender;
extern data::UNITFIXDATA unit_rocket_punch;
extern data::UNITFIXDATA unit_champion;
extern data::UNITFIXDATA unit_macho_gance;
extern data::UNITFIXDATA unit_koopa_tou;
extern data::UNITFIXDATA unit_rampell;
extern data::UNITFIXDATA unit_cortez;
extern data::UNITFIXDATA unit_cortez_claw;
extern data::UNITFIXDATA unit_cortez_rapier;
extern data::UNITFIXDATA unit_cortez_sword;
extern data::UNITFIXDATA unit_cortez_saber;
extern data::UNITFIXDATA unit_gundan_zako_group1;
extern data::UNITFIXDATA unit_gundan_zako_group2;
extern data::UNITFIXDATA unit_gundan_zako_group3;
extern data::UNITFIXDATA unit_kanbu3;
extern data::UNITFIXDATA unit_moamoa;
extern data::UNITFIXDATA unit_moamoa_tentacle_a;
extern data::UNITFIXDATA unit_moamoa_tentacle_b;
extern data::UNITFIXDATA unit_moamoa_tentacle_c;
extern data::UNITFIXDATA unit_moamoa_mouth;
extern data::UNITFIXDATA unit_magnum_battender_mkii;
extern data::UNITFIXDATA unit_rocket_punch_mkii;
extern data::UNITFIXDATA unit_rampell_las;
extern data::UNITFIXDATA unit_marilyn4;
extern data::UNITFIXDATA unit_majolyne4;
extern data::UNITFIXDATA unit_koopa;
extern data::UNITFIXDATA unit_kamec_obaba;
extern data::UNITFIXDATA unit_bunbaba;
extern data::UNITFIXDATA unit_batten_satellite;
extern data::UNITFIXDATA unit_black_peach;
extern data::UNITFIXDATA unit_shadow_hand_big1_muteki;
extern data::UNITFIXDATA unit_shadow_hand_big2_muteki;
extern data::UNITFIXDATA unit_shadow_hand_small_muteki;
extern data::UNITFIXDATA unit_shadow_queen;
extern data::UNITFIXDATA unit_shadow_hand_big1;
extern data::UNITFIXDATA unit_shadow_hand_big2;
extern data::UNITFIXDATA unit_shadow_hand_small;
extern data::UNITFIXDATA unit_zonbaba;
}  // namespace boss
}  // namespace unit
namespace unit {
namespace boss {
namespace weapon {
extern data::UNITFIXDATA unit_gonbaba;
}  // namespace weapon
}  // namespace boss
}  // namespace unit
namespace unit {
namespace enemy {
extern data::UNITFIXDATA unit_lecture_frankli;
extern data::UNITFIXDATA unit_monban;
extern data::UNITFIXDATA unit_lecture_christine;
extern data::UNITFIXDATA unit_lecture_frankli_sac;
extern data::UNITFIXDATA unit_kuriboo;
extern data::UNITFIXDATA unit_togekuri;
extern data::UNITFIXDATA unit_patakuri;
extern data::UNITFIXDATA unit_lecture_frankli_kuriboo;
extern data::UNITFIXDATA unit_hinnya;
extern data::UNITFIXDATA unit_kamec;
extern data::UNITFIXDATA unit_kamec_bunsin;
extern data::UNITFIXDATA unit_patapata;
extern data::UNITFIXDATA unit_togenoko;
extern data::UNITFIXDATA unit_hannya;
extern data::UNITFIXDATA unit_nokonoko;
extern data::UNITFIXDATA unit_hammer_bros;
extern data::UNITFIXDATA unit_sinnosuke;
extern data::UNITFIXDATA unit_togedaruma;
extern data::UNITFIXDATA unit_monochrome_sinemon;
extern data::UNITFIXDATA unit_chorobon;
extern data::UNITFIXDATA unit_gold_chorobon;
extern data::UNITFIXDATA unit_act_mario;
extern data::UNITFIXDATA unit_act_clauda;
extern data::UNITFIXDATA unit_act_teresa;
extern data::UNITFIXDATA unit_act_atmic_teresa;
extern data::UNITFIXDATA unit_act_kinopio;
extern data::UNITFIXDATA unit_act_kinopiko;
extern data::UNITFIXDATA unit_red_honenoko;
extern data::UNITFIXDATA unit_honenoko;
extern data::UNITFIXDATA unit_monochrome_kurokumorn;
extern data::UNITFIXDATA unit_monochrome_pakkun;
extern data::UNITFIXDATA unit_gundan_zako;
extern data::UNITFIXDATA unit_piders;
extern data::UNITFIXDATA unit_barriern;
extern data::UNITFIXDATA unit_barriern_satellite;
extern data::UNITFIXDATA unit_kurikuri;
extern data::UNITFIXDATA unit_nokonoko_fighter;
extern data::UNITFIXDATA unit_patapata_fighter;
extern data::UNITFIXDATA unit_sambo;
extern data::UNITFIXDATA unit_togezo;
extern data::UNITFIXDATA unit_hyper_sinnosuke;
extern data::UNITFIXDATA unit_bomhei;
extern data::UNITFIXDATA unit_jyugem;
extern data::UNITFIXDATA unit_borodo;
extern data::UNITFIXDATA unit_borodo_king;
extern data::UNITFIXDATA unit_iron_sinemon;
extern data::UNITFIXDATA unit_iron_sinemon2;
extern data::UNITFIXDATA unit_crimson_met;
extern data::UNITFIXDATA unit_crimson_togemet;
extern data::UNITFIXDATA unit_crimson_patamet;
extern data::UNITFIXDATA unit_crimson_patatogemet;
extern data::UNITFIXDATA unit_ura_noko;
extern data::UNITFIXDATA unit_ura_pata;
extern data::UNITFIXDATA unit_green_chorobon;
extern data::UNITFIXDATA unit_flower_chorobon;
extern data::UNITFIXDATA unit_kamec_red;
extern data::UNITFIXDATA unit_kamec_red_bunsin;
extern data::UNITFIXDATA unit_kamec_white;
extern data::UNITFIXDATA unit_kamec_white_bunsin;
extern data::UNITFIXDATA unit_kamec_green;
extern data::UNITFIXDATA unit_kamec_green_bunsin;
extern data::UNITFIXDATA unit_dark_keeper;
extern data::UNITFIXDATA unit_fire_bros;
extern data::UNITFIXDATA unit_boomerang_bros;
extern data::UNITFIXDATA unit_burst_wanwan;
extern data::UNITFIXDATA unit_togenoko_ace;
extern data::UNITFIXDATA unit_basabasa;
extern data::UNITFIXDATA unit_hyper_kuriboo;
extern data::UNITFIXDATA unit_faker_mario_gra;
extern data::UNITFIXDATA unit_hyper_patakuri;
extern data::UNITFIXDATA unit_pansy;
extern data::UNITFIXDATA unit_hyper_togekuri;
extern data::UNITFIXDATA unit_twinkling_pansy;
extern data::UNITFIXDATA unit_hyper_sinemon;
extern data::UNITFIXDATA unit_teresa;
extern data::UNITFIXDATA unit_faker_mario;
extern data::UNITFIXDATA unit_gullible_christine;
extern data::UNITFIXDATA unit_gullible_nokotarou;
extern data::UNITFIXDATA unit_gullible_clauda;
extern data::UNITFIXDATA unit_gullible_yoshi;
extern data::UNITFIXDATA unit_atmic_teresa;
extern data::UNITFIXDATA unit_met;
extern data::UNITFIXDATA unit_togemet;
extern data::UNITFIXDATA unit_hermos;
extern data::UNITFIXDATA unit_poison_pakkun;
extern data::UNITFIXDATA unit_bubble;
extern data::UNITFIXDATA unit_killer_cannon;
extern data::UNITFIXDATA unit_heavy_bom;
extern data::UNITFIXDATA unit_killer;
extern data::UNITFIXDATA unit_patamet;
extern data::UNITFIXDATA unit_kurokumorn;
extern data::UNITFIXDATA unit_patatogemet;
extern data::UNITFIXDATA unit_sambo_mummy;
extern data::UNITFIXDATA unit_purple_teresa;
extern data::UNITFIXDATA unit_bllizard;
extern data::UNITFIXDATA unit_ice_pakkun;
extern data::UNITFIXDATA unit_sinemon;
extern data::UNITFIXDATA unit_barriern_z;
extern data::UNITFIXDATA unit_barriern_satellite_z;
extern data::UNITFIXDATA unit_gundan_zako_elite;
extern data::UNITFIXDATA unit_gundan_zako_magician;
extern data::UNITFIXDATA unit_barriern_custom;
extern data::UNITFIXDATA unit_barriern_custom_satellite;
extern data::UNITFIXDATA unit_karon;
extern data::UNITFIXDATA unit_black_karon;
extern data::UNITFIXDATA unit_basabasa_chururu;
extern data::UNITFIXDATA unit_super_killer_cannon;
extern data::UNITFIXDATA unit_super_killer;
extern data::UNITFIXDATA unit_phantom;
extern data::UNITFIXDATA unit_super_mahorn;
extern data::UNITFIXDATA unit_super_mahorn_bunsin;
extern data::UNITFIXDATA unit_wanwan;
extern data::UNITFIXDATA unit_churantalar;
extern data::UNITFIXDATA unit_pakkun_flower;
extern data::UNITFIXDATA unit_giant_bomb;
extern data::UNITFIXDATA unit_dokugassun;
extern data::UNITFIXDATA unit_hennya;
extern data::UNITFIXDATA unit_mahorn;
extern data::UNITFIXDATA unit_mahorn_custom;
extern data::UNITFIXDATA unit_mahorn_custom_bunsin;
extern data::UNITFIXDATA unit_hyper_jyugem;
extern data::UNITFIXDATA unit_yami_kuriboo;
extern data::UNITFIXDATA unit_yami_patakuri;
extern data::UNITFIXDATA unit_yami_togekuri;
extern data::UNITFIXDATA unit_yami_noko;
extern data::UNITFIXDATA unit_yami_pata;
extern data::UNITFIXDATA unit_badge_borodo;
extern data::UNITFIXDATA unit_yamitogedaruma;
extern data::UNITFIXDATA unit_basabasa_green;
extern data::UNITFIXDATA unit_board_kuribo;
}  // namespace enemy
}  // namespace unit
namespace unit {
namespace mapobj {
extern data::UNITFIXDATA unit_tree;
extern data::UNITFIXDATA unit_switch;
}  // namespace mapobj
}  // namespace unit
namespace unit {
namespace mario {
extern data::UNITFIXDATA unit_mario;
extern data::UNITFIXDATA unit_koura;
}  // namespace mario
}  // namespace unit
namespace unit {
namespace npc {
extern data::UNITFIXDATA unit_christine;
extern data::UNITFIXDATA unit_bomzou;
extern data::UNITFIXDATA unit_system;
extern data::UNITFIXDATA unit_lecture_audience;
}  // namespace npc
}  // namespace unit
namespace unit {
namespace party {
extern data::UNITFIXDATA unit_christine;
extern data::UNITFIXDATA unit_nokotarou;
extern data::UNITFIXDATA unit_clauda;
extern data::UNITFIXDATA unit_vivian;
extern data::UNITFIXDATA unit_yoshi;
extern data::UNITFIXDATA unit_chuchurina;
}  // namespace party
}  // namespace unit

}  // namespace btl
}  // namespace wld
