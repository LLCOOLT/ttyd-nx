// The script namespace `eki_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace eki_00_native {
HIDDEN void ExtEntry();
HIDDEN void SetMoamoaFlag();
HIDDEN void SetMoamoaDisp();
HIDDEN void MoamoaExit();
HIDDEN void MoamoaEndWait();
HIDDEN void MoamoaKouraHitCheck();
}  // namespace eki_00_native

using namespace eki_00_native;

namespace eki_00 {

// Moamoa (the boss). Only what the natives use is mapped.
struct Moamoa {
    u8 pad_0[0x30];
    math::Vec3 m_StampPos;  // where the stamp is
};

// 0x7102610c00. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace eki_00

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return eki_00::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50750
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d50754
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50758
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d5075c

// The script API of namespace `eki_00`.
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("eki_00", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("eki_00", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("eki_00", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("eki_00", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("eki_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("eki_00", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_SetMoamoaDisp("eki_00", asFUNCTION(SetMoamoaDisp), "void SetMoamoaDisp(bool f)");
static as::RegisterGlobalFunction s_MoamoaExit("eki_00", asFUNCTION(MoamoaExit), "void MoamoaExit(void)");
static as::RegisterGlobalFunction s_MoamoaEndWait("eki_00", asFUNCTION(MoamoaEndWait), "void MoamoaEndWait(void)");
static as::RegisterGlobalFunction s_MoamoaKouraHitCheck("eki_00", asFUNCTION(MoamoaKouraHitCheck), "void MoamoaKouraHitCheck(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("eki_00", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");
