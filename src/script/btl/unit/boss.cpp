// The script namespace `btl::unit::boss`: natives for boss battle units. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/boss/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void shadow_queen_1000();
__attribute__((visibility("hidden"))) void queen_kankyaku_delete_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_entry_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_recovery_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_dead_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_1000hand_set_offset_evt(f32, f32, f32);
__attribute__((visibility("hidden"))) void queen_hp_drain_1_evt();
__attribute__((visibility("hidden"))) void queen_hp_drain_2_evt();
__attribute__((visibility("hidden"))) void queen_hp_drain_3_evt();
__attribute__((visibility("hidden"))) void queen_hp_drain_5_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_drag_1_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_drag_2_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_drag_3_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_1000hand_1_evt();
__attribute__((visibility("hidden"))) void queen_hand_small_1000hand_2_evt();
__attribute__((visibility("hidden"))) void peach_hand1000_dark_drag_1_evt();
__attribute__((visibility("hidden"))) void evt_moamoa();
__attribute__((visibility("hidden"))) void moamoa_set_bodyScale();
__attribute__((visibility("hidden"))) void evt_moamoa_mainUnitIdClear();
__attribute__((visibility("hidden"))) void moamoa_guruguru();
__attribute__((visibility("hidden"))) void moamoa_bomb();
__attribute__((visibility("hidden"))) void moamoa1_on();
__attribute__((visibility("hidden"))) void moamoa2_on();
__attribute__((visibility("hidden"))) void zakogun_entry();
__attribute__((visibility("hidden"))) void zakogun_ext_init1();
__attribute__((visibility("hidden"))) void zakogun_ext_init2();
__attribute__((visibility("hidden"))) void zakogun_ext_init3();
__attribute__((visibility("hidden"))) void up_ceil();
__attribute__((visibility("hidden"))) void down_ceil();
__attribute__((visibility("hidden"))) void zakogun_escape1();
__attribute__((visibility("hidden"))) void zakogun_escape2();
__attribute__((visibility("hidden"))) void zakogun_escape3();
__attribute__((visibility("hidden"))) void zakogun_damage_pose();
__attribute__((visibility("hidden"))) void zakogun_start_sukima(s32);
__attribute__((visibility("hidden"))) void zakogun_damage_pose_cancel();
__attribute__((visibility("hidden"))) void zakogun_end_sukima();
__attribute__((visibility("hidden"))) void zakogun_dead1();
__attribute__((visibility("hidden"))) void zakogun_dead2();
__attribute__((visibility("hidden"))) void zakogun_dead3();
__attribute__((visibility("hidden"))) void zakogun_set_target_id(s32);
__attribute__((visibility("hidden"))) void zakogun_attack1();
__attribute__((visibility("hidden"))) void zakogun_attack2();
__attribute__((visibility("hidden"))) void zakogun_attack2_yusuri();
__attribute__((visibility("hidden"))) void shake_ceil();
__attribute__((visibility("hidden"))) s32 zakogun_get_kanbu_id_evtcmd();
__attribute__((visibility("hidden"))) void zakogun_attack3_1();
__attribute__((visibility("hidden"))) void zakogun_attack3_2();
__attribute__((visibility("hidden"))) void zakogun_attack3_3();
__attribute__((visibility("hidden"))) void zakogun_kanbu_on_ball();
__attribute__((visibility("hidden"))) void _gullible_party_init();
__attribute__((visibility("hidden"))) void _load_param(s32, s32);
__attribute__((visibility("hidden"))) void _save_param(s32, s32);
__attribute__((visibility("hidden"))) void majo3_sort(s32, s32, s32, s32&, s32&, s32&);
__attribute__((visibility("hidden"))) void battenSatelliteToInside(s32, s32);
__attribute__((visibility("hidden"))) void battenSatelliteToOutside(s32, s32);

static as::RegisterNamespace s_Namespace("btl::unit::boss");
static as::RegisterGlobalFunction s_shadow_queen_1000("btl::unit::boss", asFUNCTION(shadow_queen_1000), "void shadow_queen_1000()");
static as::RegisterGlobalFunction s_queen_kankyaku_delete_evt("btl::unit::boss", asFUNCTION(queen_kankyaku_delete_evt), "void queen_kankyaku_delete_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_entry_evt("btl::unit::boss", asFUNCTION(queen_hand_small_entry_evt), "void queen_hand_small_entry_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_recovery_evt("btl::unit::boss", asFUNCTION(queen_hand_small_recovery_evt), "void queen_hand_small_recovery_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_dead_evt("btl::unit::boss", asFUNCTION(queen_hand_small_dead_evt), "void queen_hand_small_dead_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_set_offset_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_set_offset_evt), "void queen_hand_small_1000hand_set_offset_evt(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_queen_hp_drain_1_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_1_evt), "void queen_hp_drain_1_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_2_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_2_evt), "void queen_hp_drain_2_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_3_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_3_evt), "void queen_hp_drain_3_evt()");
static as::RegisterGlobalFunction s_queen_hp_drain_5_evt("btl::unit::boss", asFUNCTION(queen_hp_drain_5_evt), "void queen_hp_drain_5_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_1_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_1_evt), "void queen_hand_small_drag_1_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_2_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_2_evt), "void queen_hand_small_drag_2_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_drag_3_evt("btl::unit::boss", asFUNCTION(queen_hand_small_drag_3_evt), "void queen_hand_small_drag_3_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_1_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_1_evt), "void queen_hand_small_1000hand_1_evt()");
static as::RegisterGlobalFunction s_queen_hand_small_1000hand_2_evt("btl::unit::boss", asFUNCTION(queen_hand_small_1000hand_2_evt), "void queen_hand_small_1000hand_2_evt()");
static as::RegisterGlobalFunction s_peach_hand1000_dark_drag_1_evt("btl::unit::boss", asFUNCTION(peach_hand1000_dark_drag_1_evt), "void peach_hand1000_dark_drag_1_evt()");
static as::RegisterGlobalFunction s_evt_moamoa("btl::unit::boss", asFUNCTION(evt_moamoa), "void evt_moamoa()");
static as::RegisterGlobalFunction s_moamoa_set_bodyScale("btl::unit::boss", asFUNCTION(moamoa_set_bodyScale), "void moamoa_set_bodyScale()");
static as::RegisterGlobalFunction s_evt_moamoa_mainUnitIdClear("btl::unit::boss", asFUNCTION(evt_moamoa_mainUnitIdClear), "void evt_moamoa_mainUnitIdClear()");
static as::RegisterGlobalFunction s_moamoa_guruguru("btl::unit::boss", asFUNCTION(moamoa_guruguru), "void moamoa_guruguru()");
static as::RegisterGlobalFunction s_moamoa_bomb("btl::unit::boss", asFUNCTION(moamoa_bomb), "void moamoa_bomb()");
static as::RegisterGlobalFunction s_moamoa1_on("btl::unit::boss", asFUNCTION(moamoa1_on), "void moamoa1_on()");
static as::RegisterGlobalFunction s_moamoa2_on("btl::unit::boss", asFUNCTION(moamoa2_on), "void moamoa2_on()");
static as::RegisterGlobalFunction s_zakogun_entry("btl::unit::boss", asFUNCTION(zakogun_entry), "void zakogun_entry()");
static as::RegisterGlobalFunction s_zakogun_ext_init1("btl::unit::boss", asFUNCTION(zakogun_ext_init1), "void zakogun_ext_init1()");
static as::RegisterGlobalFunction s_zakogun_ext_init2("btl::unit::boss", asFUNCTION(zakogun_ext_init2), "void zakogun_ext_init2()");
static as::RegisterGlobalFunction s_zakogun_ext_init3("btl::unit::boss", asFUNCTION(zakogun_ext_init3), "void zakogun_ext_init3()");
static as::RegisterGlobalFunction s_up_ceil("btl::unit::boss", asFUNCTION(up_ceil), "void up_ceil()");
static as::RegisterGlobalFunction s_down_ceil("btl::unit::boss", asFUNCTION(down_ceil), "void down_ceil()");
static as::RegisterGlobalFunction s_zakogun_escape1("btl::unit::boss", asFUNCTION(zakogun_escape1), "void zakogun_escape1()");
static as::RegisterGlobalFunction s_zakogun_escape2("btl::unit::boss", asFUNCTION(zakogun_escape2), "void zakogun_escape2()");
static as::RegisterGlobalFunction s_zakogun_escape3("btl::unit::boss", asFUNCTION(zakogun_escape3), "void zakogun_escape3()");
static as::RegisterGlobalFunction s_zakogun_damage_pose("btl::unit::boss", asFUNCTION(zakogun_damage_pose), "void zakogun_damage_pose()");
static as::RegisterGlobalFunction s_zakogun_start_sukima("btl::unit::boss", asFUNCTION(zakogun_start_sukima), "void zakogun_start_sukima(as_s32 arg)");
static as::RegisterGlobalFunction s_zakogun_damage_pose_cancel("btl::unit::boss", asFUNCTION(zakogun_damage_pose_cancel), "void zakogun_damage_pose_cancel()");
static as::RegisterGlobalFunction s_zakogun_end_sukima("btl::unit::boss", asFUNCTION(zakogun_end_sukima), "void zakogun_end_sukima()");
static as::RegisterGlobalFunction s_zakogun_dead1("btl::unit::boss", asFUNCTION(zakogun_dead1), "void zakogun_dead1()");
static as::RegisterGlobalFunction s_zakogun_dead2("btl::unit::boss", asFUNCTION(zakogun_dead2), "void zakogun_dead2()");
static as::RegisterGlobalFunction s_zakogun_dead3("btl::unit::boss", asFUNCTION(zakogun_dead3), "void zakogun_dead3()");
static as::RegisterGlobalFunction s_zakogun_set_target_id("btl::unit::boss", asFUNCTION(zakogun_set_target_id), "void zakogun_set_target_id(as_s32 id)");
static as::RegisterGlobalFunction s_zakogun_attack1("btl::unit::boss", asFUNCTION(zakogun_attack1), "void zakogun_attack1()");
static as::RegisterGlobalFunction s_zakogun_attack2("btl::unit::boss", asFUNCTION(zakogun_attack2), "void zakogun_attack2()");
static as::RegisterGlobalFunction s_zakogun_attack2_yusuri("btl::unit::boss", asFUNCTION(zakogun_attack2_yusuri), "void zakogun_attack2_yusuri()");
static as::RegisterGlobalFunction s_shake_ceil("btl::unit::boss", asFUNCTION(shake_ceil), "void shake_ceil()");
static as::RegisterGlobalFunction s_zakogun_get_kanbu_id_evtcmd("btl::unit::boss", asFUNCTION(zakogun_get_kanbu_id_evtcmd), "as_s32 zakogun_get_kanbu_id_evtcmd()");
static as::RegisterGlobalFunction s_zakogun_attack3_1("btl::unit::boss", asFUNCTION(zakogun_attack3_1), "void zakogun_attack3_1()");
static as::RegisterGlobalFunction s_zakogun_attack3_2("btl::unit::boss", asFUNCTION(zakogun_attack3_2), "void zakogun_attack3_2()");
static as::RegisterGlobalFunction s_zakogun_attack3_3("btl::unit::boss", asFUNCTION(zakogun_attack3_3), "void zakogun_attack3_3()");
static as::RegisterGlobalFunction s_zakogun_kanbu_on_ball("btl::unit::boss", asFUNCTION(zakogun_kanbu_on_ball), "void zakogun_kanbu_on_ball()");
static as::RegisterGlobalFunction s__gullible_party_init("btl::unit::boss", asFUNCTION(_gullible_party_init), "void _gullible_party_init()");
static as::RegisterGlobalFunction s__load_param("btl::unit::boss", asFUNCTION(_load_param), "void _load_param(as_s32 data_unit_id, as_s32 id)");
static as::RegisterGlobalFunction s__save_param("btl::unit::boss", asFUNCTION(_save_param), "void _save_param(as_s32 data_unit_id, as_s32 id)");
static as::RegisterGlobalFunction s_majo3_sort("btl::unit::boss", asFUNCTION(majo3_sort), "void majo3_sort(as_s32 hp0, as_s32 hp1, as_s32 hp2, as_s32& id0, as_s32& id1, as_s32& id2)");
static as::RegisterGlobalFunction s_battenSatelliteToInside("btl::unit::boss", asFUNCTION(battenSatelliteToInside), "void battenSatelliteToInside(int unitId, int num)");
static as::RegisterGlobalFunction s_battenSatelliteToOutside("btl::unit::boss", asFUNCTION(battenSatelliteToOutside), "void battenSatelliteToOutside(int unitId, int num)");
