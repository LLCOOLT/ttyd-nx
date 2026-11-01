// The script namespace `muj_20`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace muj_20_native {
HIDDEN void elmos1000tai_nannpc_mode_setup();
HIDDEN void elmos1000tai_start();
HIDDEN void elmos1000tai_wait_start();
HIDDEN void elmos1000tai_body_attack();
HIDDEN void elmos1000tai_get_body_attack_phase();
HIDDEN void elmos1000tai_get_body_attack_hit_rate();
HIDDEN void elmos1000tai_leave_start();
HIDDEN void elmos1000tai_is_all_leave();
}  // namespace muj_20_native

using namespace muj_20_native;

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
