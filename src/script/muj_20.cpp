// The script namespace `muj_20`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include <math.h>

#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace muj_20_native {
HIDDEN void elmos1000tai_nannpc_mode_setup();
HIDDEN void elmos1000tai_body_attack();
}  // namespace muj_20_native

using namespace muj_20_native;

namespace muj_20 {

// The NPCs' behaviour (0x7100a3c1a0, not decompiled yet).
HIDDEN void updateNpc(wld::fld::nannpc::NanNpc* npc);

// The body attack's counters. Hidden: the behaviour above is in this file in main.
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackHits;    // 0x710260ae88
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackCount;   // 0x710260ae8c
extern __attribute__((visibility("hidden"))) f32 g_LeaveDistance;     // 0x710260ae90

}  // namespace muj_20

static void elmos1000tai_start() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = muj_20::updateNpc;
        npc->mode = 0;
    }
    muj_20::g_BodyAttackCount = 0;
    muj_20::g_BodyAttackHits = 0;
    as::Context::current()->done();
}

static void elmos1000tai_wait_start() {
    // FAKE: the guard keeps the table's load out of the size's block, so the two are addressed
    // separately as in main (see docs/FAKES.md)
    if (wld::fld::nannpc::g_Work.tableSize > 0) {
        wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
        for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
            if ((u32)table[i].mode < 2) {
                as::Context::running()->wait();
                return;
            }
        }
    }
    as::Context::current()->done();
}

static s32 elmos1000tai_get_body_attack_phase() {
    as::Context::current()->done();
    if (muj_20::g_BodyAttackCount == 0) {
        return 0;
    }
    return muj_20::g_BodyAttackHits != 0 ? 2 : 1;
}

static f32 elmos1000tai_get_body_attack_hit_rate() {
    as::Context::current()->done();
    as::Context::current()->done();
    if (muj_20::g_BodyAttackCount == 0 || muj_20::g_BodyAttackHits == 0) {
        return 0.0f;
    }
    f32 rate = (f32)muj_20::g_BodyAttackHits / (f32)muj_20::g_BodyAttackCount;
    return std::fmin(std::fmax(rate, 0.0f), 1.0f);
}

static void elmos1000tai_leave_start(f32 nDistance) {
    muj_20::g_LeaveDistance = nDistance;
    // FAKE: the count kept in a local and reread after the store gives main's reload order
    // (count, then table)
    s32 num = wld::fld::nannpc::g_Work.tableSize;
    for (s32 i = 0; i < num; i++) {
        if (wld::fld::nannpc::g_Work.table[i].mode == 3) {
            wld::fld::nannpc::g_Work.table[i].mode = 200;
            num = wld::fld::nannpc::g_Work.tableSize;
        }
    }
    as::Context::current()->done();
}

static bool elmos1000tai_is_all_leave() {
    as::Context::current()->done();
    s32 leaving = 0;
    // FAKE: the guard, as in elmos1000tai_wait_start
    if (wld::fld::nannpc::g_Work.tableSize > 0) {
        wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
        for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
            if ((table[i].mode & ~3) == 200) {
                leaving++;
            }
        }
    }
    return leaving == wld::fld::nannpc::g_Work.tableSize;
}

const s32 Elmos1000TaiPhase_Stay = 0;  // 0x7100d4fd70
const s32 Elmos1000TaiPhase_Start = 1;  // 0x7100d4fd74
const s32 Elmos1000TaiPhase_Hit = 2;  // 0x7100d4fd78
const s32 Elmos1000TaiPhase_num = 3;  // 0x7100d4fd7c

// The script API of namespace `muj_20`.
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Stay("muj_20", "const as_s32 Elmos1000TaiPhase_Stay", &Elmos1000TaiPhase_Stay);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Start("muj_20", "const as_s32 Elmos1000TaiPhase_Start", &Elmos1000TaiPhase_Start);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Hit("muj_20", "const as_s32 Elmos1000TaiPhase_Hit", &Elmos1000TaiPhase_Hit);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_num("muj_20", "const as_s32 Elmos1000TaiPhase_num", &Elmos1000TaiPhase_num);
static as::RegisterGlobalFunction s_elmos1000tai_nannpc_mode_setup("muj_20", asFUNCTION(elmos1000tai_nannpc_mode_setup), "void elmos1000tai_nannpc_mode_setup(u32 initFixedSeed)");
static as::RegisterGlobalFunction s_elmos1000tai_start("muj_20", asFUNCTION(elmos1000tai_start), "void elmos1000tai_start()");
static as::RegisterGlobalFunction s_elmos1000tai_wait_start("muj_20", asFUNCTION(elmos1000tai_wait_start), "void elmos1000tai_wait_start()");
static as::RegisterGlobalFunction s_elmos1000tai_body_attack("muj_20", asFUNCTION(elmos1000tai_body_attack), "void elmos1000tai_body_attack(const math::Vec3& hit_pos, const math::Vec3& hit_normal, f32 hit_power)");
static as::RegisterGlobalFunction s_elmos1000tai_get_body_attack_phase("muj_20", asFUNCTION(elmos1000tai_get_body_attack_phase), "s32 elmos1000tai_get_body_attack_phase()");
static as::RegisterGlobalFunction s_elmos1000tai_get_body_attack_hit_rate("muj_20", asFUNCTION(elmos1000tai_get_body_attack_hit_rate), "f32 elmos1000tai_get_body_attack_hit_rate()");
static as::RegisterGlobalFunction s_elmos1000tai_leave_start("muj_20", asFUNCTION(elmos1000tai_leave_start), "void elmos1000tai_leave_start(f32 nDistance)");
static as::RegisterGlobalFunction s_elmos1000tai_is_all_leave("muj_20", asFUNCTION(elmos1000tai_is_all_leave), "bool elmos1000tai_is_all_leave()");
