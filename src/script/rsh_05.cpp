// The script namespace `rsh_05`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace rsh_05_native {
HIDDEN void ExtEntry();
HIDDEN void SetMoamoaFlag();
HIDDEN void MoamoaTargetOff();
HIDDEN void MoamoaExit();
HIDDEN void MoamoaRYReset();
HIDDEN void MoamoaEndWait();
HIDDEN void MoamoaKouraHitCheck();
}  // namespace rsh_05_native

using namespace rsh_05_native;

namespace rsh_05 {

// Moamoa (the boss). Only what the natives use is mapped.
struct Moamoa {
    u8 pad_0[0x70];
    math::Vec3 m_StampPos;  // where the stamp is
};

// 0x71026106e8. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_05

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return rsh_05::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50618
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d5061c
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50620
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d50624

// The script API of namespace `rsh_05`.
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("rsh_05", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("rsh_05", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("rsh_05", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("rsh_05", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("rsh_05", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("rsh_05", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_MoamoaTargetOff("rsh_05", asFUNCTION(MoamoaTargetOff), "void MoamoaTargetOff(int no)");
static as::RegisterGlobalFunction s_MoamoaExit("rsh_05", asFUNCTION(MoamoaExit), "void MoamoaExit(void)");
static as::RegisterGlobalFunction s_MoamoaRYReset("rsh_05", asFUNCTION(MoamoaRYReset), "void MoamoaRYReset(void)");
static as::RegisterGlobalFunction s_MoamoaEndWait("rsh_05", asFUNCTION(MoamoaEndWait), "void MoamoaEndWait(void)");
static as::RegisterGlobalFunction s_MoamoaKouraHitCheck("rsh_05", asFUNCTION(MoamoaKouraHitCheck), "void MoamoaKouraHitCheck(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("rsh_05", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");
