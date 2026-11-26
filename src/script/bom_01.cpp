// The script namespace `bom_01`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace bom_01_native {
HIDDEN void bom_fall();
HIDDEN void evt_bom1000();
HIDDEN void check_bom1000_all_stay();
HIDDEN void bom1000_jump();
HIDDEN void bom1000_all_jump();
HIDDEN void bom1000_minnnanokoe();
HIDDEN void evt_ext_reset();
}  // namespace bom_01_native

using namespace bom_01_native;

namespace bom_01 {

// The bob-ombs' display (its first member: the flags).
struct BomDisp {
    u16 m_Flags;  // BOM_DISP_OFF hides them
};

const u16 BOM_DISP_OFF = 1;

struct Bom {
    BomDisp* m_Disp;
};

// 0x710260c160. Hidden: the bob-ombs' code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Bom* g_Bom;

}  // namespace bom_01

// The position of the bob-omb that speaks next, from the left (`mode` 0) or right half of the
// crowd, and the next speaker of that half (`x`, among 14).
static void bom1000_msg(s32& mode, s32& x, math::Vec3& vPos) {
    s32 base = 42;
    if (mode != 0) {
        base = 140;
    }
    mode = mode == 0;
    s32 index = base + x;
    x = (math::Randi(0, 1) * 4 + x + 4) % 14;
    wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
    vPos = math::Vec3(npc.pos.get_x(), 0.0f, npc.pos.get_z());
    as::Context::current()->done();
}

static void bom_01_bom_disp_off() {
    bom_01::g_Bom->m_Disp->m_Flags |= bom_01::BOM_DISP_OFF;
    as::Context::current()->done();
}

static void bom_01_bom_disp_on() {
    bom_01::g_Bom->m_Disp->m_Flags &= ~bom_01::BOM_DISP_OFF;
    as::Context::current()->done();
}


// The script API of namespace `bom_01`.
static as::RegisterGlobalFunction s_bom_01_bom_disp_off("bom_01", asFUNCTION(bom_01_bom_disp_off), "void bom_01_bom_disp_off()");
static as::RegisterGlobalFunction s_bom_01_bom_disp_on("bom_01", asFUNCTION(bom_01_bom_disp_on), "void bom_01_bom_disp_on()");
static as::RegisterGlobalFunction s_bom_fall("bom_01", asFUNCTION(bom_fall), "void bom_fall(const math::Vec3& vPosA, const math::Vec3& vPosB)");
static as::RegisterGlobalFunction s_evt_bom1000("bom_01", asFUNCTION(evt_bom1000), "void evt_bom1000()");
static as::RegisterGlobalFunction s_check_bom1000_all_stay("bom_01", asFUNCTION(check_bom1000_all_stay), "bool check_bom1000_all_stay()");
static as::RegisterGlobalFunction s_bom1000_msg("bom_01", asFUNCTION(bom1000_msg), "void bom1000_msg(as_s32& mode, as_s32& x, math::Vec3& vPos)");
static as::RegisterGlobalFunction s_bom1000_jump("bom_01", asFUNCTION(bom1000_jump), "void bom1000_jump()");
static as::RegisterGlobalFunction s_bom1000_all_jump("bom_01", asFUNCTION(bom1000_all_jump), "void bom1000_all_jump(const int& nDivide, const int& nNumber)");
static as::RegisterGlobalFunction s_bom1000_minnnanokoe("bom_01", asFUNCTION(bom1000_minnnanokoe), "void bom1000_minnnanokoe()");
static as::RegisterGlobalFunction s_evt_ext_reset("bom_01", asFUNCTION(evt_ext_reset), "void evt_ext_reset()");
