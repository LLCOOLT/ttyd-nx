// The script namespace `rsh_06`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace rsh_06_native {
HIDDEN void ExtEntry();
HIDDEN void SetMoamoaFlag();
HIDDEN void MoamoaRYReset();
HIDDEN void MoamoaFusion();
HIDDEN void MoamoaFusionSkip();
HIDDEN void SetMoamoaKind();
HIDDEN void MoamoaBlow();
}  // namespace rsh_06_native

using namespace rsh_06_native;

namespace rsh_06 {

// Moamoa (the boss). Only what the natives use is mapped.
struct Moamoa {
    u8 pad_0[0x20];
    math::Vec3 m_StampPos;  // where the stamp is
};

// 0x7102610990. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_06

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return rsh_06::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d506d8
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d506dc
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d506e0
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d506e4

// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(190.0f, -14.0f, 2.0f);

// The script API of namespace `rsh_06`.
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("rsh_06", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("rsh_06", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("rsh_06", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("rsh_06", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("rsh_06", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("rsh_06", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_MoamoaRYReset("rsh_06", asFUNCTION(MoamoaRYReset), "void MoamoaRYReset(void)");
static as::RegisterGlobalFunction s_MoamoaFusion("rsh_06", asFUNCTION(MoamoaFusion), "void MoamoaFusion(void)");
static as::RegisterGlobalFunction s_MoamoaFusionSkip("rsh_06", asFUNCTION(MoamoaFusionSkip), "void MoamoaFusionSkip(void)");
static as::RegisterGlobalFunction s_SetMoamoaKind("rsh_06", asFUNCTION(SetMoamoaKind), "void SetMoamoaKind(bool onoff, u32 mode)");
static as::RegisterGlobalFunction s_MoamoaBlow("rsh_06", asFUNCTION(MoamoaBlow), "void MoamoaBlow(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("rsh_06", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");
