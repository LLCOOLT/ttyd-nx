// The script namespace `btl::unit::enemy`: natives for enemy battle units. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/enemy/constants.h"

using namespace wld::btl;

static s32 yoshi_exist() {
    s32 exist = pouch::g_PouchData->party[pouch::PARTY_YOSHI].joined;
    as::Context::current()->done();
    return exist;
}

__attribute__((visibility("hidden"))) s32 togenoko_getnum(s32);
__attribute__((visibility("hidden"))) void atmic_teresa_id_set(s32);
__attribute__((visibility("hidden"))) void target_id_set(s32, s32);
// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void kanbu_get_id(s32&, s32&);
__attribute__((visibility("hidden"))) void chorobon_copy_status(s32, s32);
__attribute__((visibility("hidden"))) void chorogun_entry();
__attribute__((visibility("hidden"))) void chorogun_appear();
__attribute__((visibility("hidden"))) void chorogun_escape_all();
__attribute__((visibility("hidden"))) void chorogun_escape();
__attribute__((visibility("hidden"))) s32 chorogun_get_alive_num();
__attribute__((visibility("hidden"))) void chorogun_set_target_id(s32);
__attribute__((visibility("hidden"))) void chorogun_approach_target();
__attribute__((visibility("hidden"))) s32 chorogun_dive_target(s32);
__attribute__((visibility("hidden"))) void chorogun_counterd(s32);
__attribute__((visibility("hidden"))) void chorogun_bound_target(s32);
__attribute__((visibility("hidden"))) void chorogun_after_attack();
__attribute__((visibility("hidden"))) void bubble_copy_status(s32, s32);
__attribute__((visibility("hidden"))) void get_id(s32&, s32&);
__attribute__((visibility("hidden"))) void honenoko_copy_status(s32, s32);
__attribute__((visibility("hidden"))) void teresa_entry();
__attribute__((visibility("hidden"))) void teresa_appear_bikkuri();
__attribute__((visibility("hidden"))) void teresa_wait_bikkuri();
__attribute__((visibility("hidden"))) void teresa_wait_bikkuri2();
__attribute__((visibility("hidden"))) void teresa_appear_breath(bool);
__attribute__((visibility("hidden"))) void teresa_wait_breath();
__attribute__((visibility("hidden"))) void teresa_wait_breath2();
__attribute__((visibility("hidden"))) void togezo_copy_status(s32, s32);
__attribute__((visibility("hidden"))) void _drop_item(s32, as::string&);
__attribute__((visibility("hidden"))) void barriernSatelliteToInside(s32);
__attribute__((visibility("hidden"))) void barriernSatelliteToOutside(s32, s32);
__attribute__((visibility("hidden"))) void outSplineTableSet(s32, s32);

static as::RegisterNamespace s_Namespace("btl::unit::enemy");
static as::RegisterGlobalFunction s_kanbu_get_id("btl::unit::enemy", asFUNCTION(kanbu_get_id), "void kanbu_get_id(as_s32& unit, as_s32& parts)");
static as::RegisterGlobalFunction s_chorobon_copy_status("btl::unit::enemy", asFUNCTION(chorobon_copy_status), "void chorobon_copy_status(as_s32 src_id, as_s32 dst_id)");
static as::RegisterGlobalFunction s_chorogun_entry("btl::unit::enemy", asFUNCTION(chorogun_entry), "void chorogun_entry()");
static as::RegisterGlobalFunction s_chorogun_appear("btl::unit::enemy", asFUNCTION(chorogun_appear), "void chorogun_appear()");
static as::RegisterGlobalFunction s_chorogun_escape_all("btl::unit::enemy", asFUNCTION(chorogun_escape_all), "void chorogun_escape_all()");
static as::RegisterGlobalFunction s_chorogun_escape("btl::unit::enemy", asFUNCTION(chorogun_escape), "void chorogun_escape()");
static as::RegisterGlobalFunction s_chorogun_get_alive_num("btl::unit::enemy", asFUNCTION(chorogun_get_alive_num), "as_s32 chorogun_get_alive_num()");
static as::RegisterGlobalFunction s_chorogun_set_target_id("btl::unit::enemy", asFUNCTION(chorogun_set_target_id), "void chorogun_set_target_id(as_s32 id)");
static as::RegisterGlobalFunction s_chorogun_approach_target("btl::unit::enemy", asFUNCTION(chorogun_approach_target), "void chorogun_approach_target()");
static as::RegisterGlobalFunction s_chorogun_dive_target("btl::unit::enemy", asFUNCTION(chorogun_dive_target), "as_s32 chorogun_dive_target(as_s32 frame)");
static as::RegisterGlobalFunction s_chorogun_counterd("btl::unit::enemy", asFUNCTION(chorogun_counterd), "void chorogun_counterd(as_s32 no)");
static as::RegisterGlobalFunction s_chorogun_bound_target("btl::unit::enemy", asFUNCTION(chorogun_bound_target), "void chorogun_bound_target(as_s32 no)");
static as::RegisterGlobalFunction s_chorogun_after_attack("btl::unit::enemy", asFUNCTION(chorogun_after_attack), "void chorogun_after_attack()");
static as::RegisterGlobalFunction s_bubble_copy_status("btl::unit::enemy", asFUNCTION(bubble_copy_status), "void bubble_copy_status(as_s32 unitIdSrc, as_s32 unitIdDst)");
static as::RegisterGlobalFunction s_get_id("btl::unit::enemy", asFUNCTION(get_id), "void get_id(int &id1, int &id2)");
static as::RegisterGlobalFunction s_yoshi_exist("btl::unit::enemy", asFUNCTION(yoshi_exist), "int yoshi_exist()");
static as::RegisterGlobalFunction s_honenoko_copy_status("btl::unit::enemy", asFUNCTION(honenoko_copy_status), "void honenoko_copy_status(as_s32 unitIdSrc, as_s32 unitIdDst)");
static as::RegisterGlobalFunction s_togenoko_getnum("btl::unit::enemy", asFUNCTION(togenoko_getnum), "int togenoko_getnum(int kind)");
static as::RegisterGlobalFunction s_teresa_entry("btl::unit::enemy", asFUNCTION(teresa_entry), "void teresa_entry()");
static as::RegisterGlobalFunction s_atmic_teresa_id_set("btl::unit::enemy", asFUNCTION(atmic_teresa_id_set), "void atmic_teresa_id_set(int unitId)");
static as::RegisterGlobalFunction s_target_id_set("btl::unit::enemy", asFUNCTION(target_id_set), "void target_id_set(int unitId, int partsId)");
static as::RegisterGlobalFunction s_teresa_appear_bikkuri("btl::unit::enemy", asFUNCTION(teresa_appear_bikkuri), "void teresa_appear_bikkuri()");
static as::RegisterGlobalFunction s_teresa_wait_bikkuri("btl::unit::enemy", asFUNCTION(teresa_wait_bikkuri), "void teresa_wait_bikkuri()");
static as::RegisterGlobalFunction s_teresa_wait_bikkuri2("btl::unit::enemy", asFUNCTION(teresa_wait_bikkuri2), "void teresa_wait_bikkuri2()");
static as::RegisterGlobalFunction s_teresa_appear_breath("btl::unit::enemy", asFUNCTION(teresa_appear_breath), "void teresa_appear_breath(bool hit)");
static as::RegisterGlobalFunction s_teresa_wait_breath("btl::unit::enemy", asFUNCTION(teresa_wait_breath), "void teresa_wait_breath()");
static as::RegisterGlobalFunction s_teresa_wait_breath2("btl::unit::enemy", asFUNCTION(teresa_wait_breath2), "void teresa_wait_breath2()");
static as::RegisterGlobalFunction s_togezo_copy_status("btl::unit::enemy", asFUNCTION(togezo_copy_status), "void togezo_copy_status(as_s32 unitIdSrc, as_s32 unitIdDst)");
static as::RegisterGlobalFunction s__drop_item("btl::unit::enemy", asFUNCTION(_drop_item), "void _drop_item(int id, as::string &reg)");
static as::RegisterGlobalFunction s_barriernSatelliteToInside("btl::unit::enemy", asFUNCTION(barriernSatelliteToInside), "void barriernSatelliteToInside(int unitId)");
static as::RegisterGlobalFunction s_barriernSatelliteToOutside("btl::unit::enemy", asFUNCTION(barriernSatelliteToOutside), "void barriernSatelliteToOutside(int unitId, int num)");
static as::RegisterGlobalFunction s_outSplineTableSet("btl::unit::enemy", asFUNCTION(outSplineTableSet), "void outSplineTableSet(int unitId, int num)");
