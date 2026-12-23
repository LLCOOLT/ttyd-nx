// The script namespace `btl::unit::enemy`: natives for enemy battle units. Most hand their work to
// the units' own code (wld/btl/unit/enemy).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/enemy/atomic_teresa.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/nannpc.h"
#include "wld/btl/unit/enemy/constants.h"

using namespace wld::btl;
using namespace wld::btl::unit;

// FAKE: hidden redeclarations: main reaches the nannpc set-ups' callbacks and tables with adrp/add.
namespace wld::btl::unit::enemy {
__attribute__((visibility("hidden"))) void ChorogunExtInit();
__attribute__((visibility("hidden"))) void ChorogunExtMain();
__attribute__((visibility("hidden"))) void TeresaExtInit();
__attribute__((visibility("hidden"))) void TeresaExtMain();
__attribute__((visibility("hidden"))) extern const fld::nannpc::Entry chorogun_ext_entries[];
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) extern const fld::nannpc::Entry teresa_ext_entries[];
}  // namespace wld::btl::unit::enemy

// The Bonetail's (KANBU3) unit and the part of its body: -1 and 0 when it is not in the battle.
// 0x71007c8390
static void kanbu_get_id(s32& unitId, s32& partsId) {
    s32 parts = 0;
    BTLUNIT* found = nullptr;
    s32 i;
    for (i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindBase == "UNITKIND_ENEMY_KANBU3") {
            found = unit;
            break;
        }
    }
    if (found == nullptr) {
        unitId = -1;
    } else {
        unitId = i;
        parts = -1;
        for (UNITPARTS* p = found->m_Parts; p != nullptr; p = p->m_Next) {
            if (p->m_Attribute & PARTSATTR_Body) {
                parts = p->getId();
                break;
            }
        }
    }
    partsId = parts;
    as::Context::current()->done();
}

// The HP (up to the new unit's maximum) and the size change of a split unit pass to its copy,
// and the copy's HP gauge shows the HP at once.
static inline void CopyHpAndSize(BTLUNIT* src, BTLUNIT* dst) {
    s32 hp = src->m_Hp;
    s32 maxHp = dst->m_MaxHp;
    if (hp > maxHp) {
        hp = maxHp;
    }
    dst->m_Hp = hp;
    dst->m_Status.m_SizeTurn = src->m_Status.m_SizeTurn;
    dst->m_Status.m_SizePower = src->m_Status.m_SizePower;
    dst->m_HpGaugeFrom = hp;
    dst->m_HpGaugeTo = hp;
    dst->m_HpGaugeRateFrom = (f32)hp / (f32)maxHp;
    dst->m_HpGaugeRateTo = (f32)hp / (f32)maxHp;
}

// Gives a new Fuzzy the HP and size of the one it split from.
// 0x71007c8530
static void chorobon_copy_status(s32 srcId, s32 dstId) {
    as::Context* context = as::Context::current();
    u32 src = BattleTransID(context, srcId);
    u32 dst = BattleTransID(context, dstId);
    CopyHpAndSize(g_BattleWork->m_Units[src], g_BattleWork->m_Units[dst]);
    as::Context::current()->done();
}

// Sets up the horde of Fuzzies.
// 0x71007c86b0
static void chorogun_entry() {
    wld::fld::nannpc::SetupWithCount(enemy::CHOROGUN_NUM, enemy::chorogun_ext_entries, enemy::ChorogunExtInit,
                                     enemy::ChorogunExtMain, nullptr);
    as::Context::current()->done();
}

// Every Fuzzy drops into the formation; finished once all have settled.
// 0x71007c8790
static void chorogun_appear() {
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++) {
            enemy::Chorogun* c = &enemy::chorogun[i];
            c->m_Flags |= enemy::CHOROGUN_FLAG_ALIVE;
            c->m_State = enemy::CHOROGUN_STATE_APPEAR;
        }
    }
    s32 num = wld::fld::nannpc::GetMassWork().num;
    s32 i;
    for (i = 0; i < static_cast<s64>(num); i++) {
        if (enemy::chorogun[i].m_State != enemy::CHOROGUN_STATE_SETTLED) {
            break;
        }
    }
    as::Context* context = as::Context::current();
    if (i != num) {
        context->wait();
        return;
    }
    context->done();
}

// Every Fuzzy still alive leaves the horde and runs off the stage.
// 0x71007c8990
static void chorogun_escape_all() {
    for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++) {
        enemy::Chorogun* c = &enemy::chorogun[i];
        if (c->m_Flags & enemy::CHOROGUN_FLAG_ALIVE) {
            c->m_Flags &= ~enemy::CHOROGUN_FLAG_ALIVE;
            c->m_State = enemy::CHOROGUN_STATE_ESCAPE;
        }
    }
    as::Context::current()->done();
}

// Lets the horde of Fuzzies leave the stage.
// 0x71007c8ae0
static void chorogun_escape() {
    enemy::ChorogunEscape();
    as::Context::current()->done();
}

// How many Fuzzies of the horde are left.
// 0x71007c8ba0
static s32 chorogun_get_alive_num() {
    s32 alive = 0;
    s64 num = wld::fld::nannpc::GetMassWork().num;
    for (s64 i = 0; i < num; i++) {
        u32 flags = enemy::chorogun[i].m_Flags;
        alive += flags & enemy::CHOROGUN_FLAG_ALIVE;
    }
    as::Context::current()->done();
    return alive;
}

// Sets the unit that the horde of Fuzzies attacks.
// 0x71007c8d00
static void chorogun_set_target_id(s32 id) {
    enemy::chorogun_targetId = id;
    as::Context::current()->done();
}

// Every Fuzzy alive moves to the target; finished once all have arrived.
// 0x71007c8dc0
static void chorogun_approach_target() {
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++) {
            if (enemy::chorogun[i].m_Flags & enemy::CHOROGUN_FLAG_ALIVE) {
                enemy::chorogun[i].m_State = enemy::CHOROGUN_STATE_APPROACH;
            }
        }
    }
    bool moving = false;
    s64 num = wld::fld::nannpc::GetMassWork().num;
    enemy::Chorogun* list = enemy::chorogun;
    if (num > 0) {
        s64 i = 0;
        do {
            enemy::Chorogun* c = &list[i];
            if ((c->m_Flags & enemy::CHOROGUN_FLAG_ALIVE) && c->m_State != enemy::CHOROGUN_STATE_APPROACHED) {
                moving = true;
                break;
            }
        } while (++i < num);
    }
    as::Context* context = as::Context::current();
    if (moving) {
        context->wait();
        return;
    }
    context->done();
}

// Lets one Fuzzy of the horde dive at the target within `frame` frames, and returns which one.
// 0x71007c8fd0
static s32 chorogun_dive_target(s32 frame) {
    s32 no = enemy::ChorogunDiveTarget(as::Context::running()->isFirstCall(), frame);
    as::Context::current()->done();
    return no;
}

// Knocks Fuzzy `no` of the horde away after a superguard.
// 0x71007c90d0
static void chorogun_counterd(s32 no) {
    enemy::chorogun[no].m_State = enemy::CHOROGUN_STATE_COUNTERED;
    as::Context::current()->done();
}

// Lets Fuzzy `no` of the horde bounce off the target.
// 0x71007c91a0
static void chorogun_bound_target(s32 no) {
    enemy::chorogun[no].m_State = enemy::CHOROGUN_STATE_BOUND;
    as::Context::current()->done();
}

// Every Fuzzy alive goes back to the formation (from a counter's flight by its own way).
// 0x71007c9270
static void chorogun_after_attack() {
    for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++) {
        enemy::Chorogun* c = &enemy::chorogun[i];
        if (c->m_Flags & enemy::CHOROGUN_FLAG_ALIVE) {
            c->m_State = c->m_State == enemy::CHOROGUN_STATE_COUNTER_FLY ? enemy::CHOROGUN_STATE_RETURN_FLY
                                                                          : enemy::CHOROGUN_STATE_RETURN;
        }
    }
    as::Context::current()->done();
}

// Gives a new flame enemy (Lava Bubble and its kin) the HP and size of the one it split from.
// 0x71007c93c0
static void bubble_copy_status(s32 unitIdSrc, s32 unitIdDst) {
    as::Context* context = as::Context::current();
    u32 src = BattleTransID(context, unitIdSrc);
    u32 dst = BattleTransID(context, unitIdDst);
    CopyHpAndSize(g_BattleWork->m_Units[src], g_BattleWork->m_Units[dst]);
    as::Context::current()->done();
}

// The units of the two Iron Clefts (IRON_SINEMON and IRON_SINEMON2); unchanged for one not in the
// battle.
// 0x71007c9540
static void get_id(s32& id1, s32& id2) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr) {
            if (unit->m_Kind == "UNITKIND_ENEMY_IRON_SINEMON") {
                id1 = i;
            }
            if (unit->m_Kind == "UNITKIND_ENEMY_IRON_SINEMON2") {
                id2 = i;
            }
        }
    }
    as::Context::current()->done();
}

// Whether the Yoshi has joined Mario.
static s32 yoshi_exist() {
    s32 exist = pouch::g_PouchData->party[pouch::PARTY_YOSHI].joined;
    as::Context::current()->done();
    return exist;
}

// The copy takes the size change; its status scale follows the change's sign.
// 0x71007c97b0
static void honenoko_copy_status(s32 unitIdSrc, s32 unitIdDst) {
    as::Context* context = as::Context::current();
    u32 srcIndex = BattleTransID(context, unitIdSrc);
    u32 dstIndex = BattleTransID(context, unitIdDst);
    BTLUNIT* src = g_BattleWork->m_Units[srcIndex];
    BTLUNIT* dst = g_BattleWork->m_Units[dstIndex];
    dst->m_Status.m_SizeTurn = src->m_Status.m_SizeTurn;
    dst->m_Status.m_SizePower = src->m_Status.m_SizePower;
    if (dst->m_Status.m_SizePower > 0) {
        dst->m_StatusMg = 2.0f;
    } else if (dst->m_Status.m_SizePower < 0) {
        dst->m_StatusMg = 0.5f;
    }
    as::Context::current()->done();
}

// The number of Togenoko (`kind` 1) or Togenoko Ace (2) units in the battle.
// 0x71007c9920
static s32 togenoko_getnum(s32 kind) {
    s32 num;
    if (kind == 1) {
        num = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            // FAKE: main reloads g_BattleWork at the top of every iteration (ours PREs the load into
            // the compare call's path); no code.
            FAKE_CLOBBER();
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && unit->m_Kind == "UNITKIND_ENEMY_TOGENOKO") {
                num++;
            }
        }
    } else if (kind == 2) {
        num = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            // FAKE: main reloads g_BattleWork at the top of every iteration (ours PREs the load into
            // the compare call's path); no code.
            FAKE_CLOBBER();
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && unit->m_Kind == "UNITKIND_ENEMY_TOGENOKO_ACE") {
                num++;
            }
        }
    } else {
        num = 0;
    }
    as::Context::current()->done();
    return num;
}

// Sets up the small Boos of the Atomic Boo.
// 0x71007c9ae0
static void teresa_entry() {
    wld::fld::nannpc::SetupWithCount(enemy::ATM_TERESA_NUM, enemy::teresa_ext_entries, enemy::TeresaExtInit,
                                     enemy::TeresaExtMain, nullptr);
    as::Context::current()->done();
}

// Notes which unit is the Atomic Boo.
// 0x71007c9bc0
static void atmic_teresa_id_set(s32 unitId) {
    enemy::atmic_teresa_id = BattleTransID(as::Context::current(), unitId);
    as::Context::current()->done();
}

// Notes the unit and the part that the Atomic Boo attacks.
// 0x71007c9cc0
static void target_id_set(s32 unitId, s32 partsId) {
    enemy::target_unit_id = BattleTransID(as::Context::current(), unitId);
    enemy::target_parts_id = partsId;
    as::Context::current()->done();
}

// The first eight small Boos start the startle.
// 0x71007c9de0
static void teresa_appear_bikkuri() {
    auto* t = enemy::teresa;
    for (s32 i = 0; i < enemy::ATM_TERESA_BIKKURI_NUM; i++) {
        t[i].state = enemy::ATM_TERESA_STATE_BIKKURI;
    }
    as::Context::current()->done();
}

// Finished once the eight small Boos have ended the startle.
// 0x71007c9ec0
static void teresa_wait_bikkuri() {
    bool waiting = false;
    for (s32 i = 0; i < enemy::ATM_TERESA_BIKKURI_NUM; i++) {
        if (enemy::teresa[i].state != enemy::ATM_TERESA_STATE_BIKKURI_END) {
            waiting = true;
            break;
        }
    }
    as::Context* context = as::Context::current();
    if (waiting) {
        context->wait();
        return;
    }
    context->done();
}

// Once the eight small Boos have gathered, they shrink away and the Atomic Boo's scale eases back
// to 1.
// 0x71007ca000
static void teresa_wait_bikkuri2() {
    bool waiting = false;
    for (s32 i = 0; i < enemy::ATM_TERESA_BIKKURI_NUM; i++) {
        if (enemy::teresa[i].state != enemy::ATM_TERESA_STATE_GATHERED) {
            waiting = true;
            break;
        }
    }
    if (!waiting) {
        auto* t = enemy::teresa;
        for (s32 i = 0; i < enemy::ATM_TERESA_BIKKURI_NUM; i++) {
            t[i].state = enemy::ATM_TERESA_STATE_SHRINK;
        }
        enemy::atmic_teresa_scale = 1.0f;
    }
    as::Context* context = as::Context::current();
    if (waiting) {
        context->wait();
        return;
    }
    context->done();
}

// Every small Boo starts the breath attack's stream, on target or not.
// 0x71007ca170
static void teresa_appear_breath(bool hit) {
    u8 state = hit ? enemy::ATM_TERESA_STATE_BREATH_HIT : enemy::ATM_TERESA_STATE_BREATH_MISS;
    for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++) {
        enemy::teresa[i].state = state;
    }
    as::Context::current()->done();
}

// Waits for the first step of the small Boos' breath attack to end.
// 0x71007ca2a0
static void teresa_wait_breath() {
    s32 result = enemy::TeresaWaitBreath();
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Waits for the second step of the small Boos' breath attack to end.
// 0x71007ca370
static void teresa_wait_breath2() {
    s32 result = enemy::TeresaWaitBreath2();
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Gives a Spiny the size change of the unit it comes from.
// 0x71007ca440
static void togezo_copy_status(s32 unitIdSrc, s32 unitIdDst) {
    as::Context* context = as::Context::current();
    u32 srcIndex = BattleTransID(context, unitIdSrc);
    u32 dstIndex = BattleTransID(context, unitIdDst);
    BTLUNIT* src = g_BattleWork->m_Units[srcIndex];
    BTLUNIT* dst = g_BattleWork->m_Units[dstIndex];
    dst->m_Status.m_SizeTurn = src->m_Status.m_SizeTurn;
    dst->m_Status.m_SizePower = src->m_Status.m_SizePower;
    as::Context::current()->done();
}

// Drops the item a Bandit has stolen when it is beaten. `reg` gets the item.
// 0x71007ca590
static void _drop_item(s32 id, as::string& reg) {
    enemy::BorodoDropItem(id, reg);
    as::Context::current()->done();
}

// Draws the small satellites of an X-Yux in to its body, and waits until they are there.
// 0x71007ca650
static void barriernSatelliteToInside(s32 unitId) {
    s32 result = enemy::BarriernSatelliteToInside(as::Context::running()->isFirstCall(), unitId);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Sends the `num` small satellites of an X-Yux back out around it, and waits until they are there.
// 0x71007ca770
static void barriernSatelliteToOutside(s32 unitId, s32 num) {
    s32 result = enemy::BarriernSatelliteToOutside(as::Context::running()->isFirstCall(), unitId, num);
    as::Context* context = as::Context::current();
    if (result == 0) {
        context->wait();
        return;
    }
    context->done();
}

// Works out the paths on which the `num` small satellites of an X-Yux fly out.
// 0x71007ca8b0
static void outSplineTableSet(s32 unitId, s32 num) {
    enemy::BarriernOutSplineTableSet(unitId, num);
    as::Context::current()->done();
}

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
