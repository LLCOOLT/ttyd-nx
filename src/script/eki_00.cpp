// The script namespace `eki_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace eki_00_native {
HIDDEN void MoamoaKouraHitCheck();
}  // namespace eki_00_native

using namespace eki_00_native;

namespace eki_00 {

// Moamoa (the boss). Only what the natives use is mapped.
// One of Moamoa's parts (0x80 bytes).
struct MoamoaPart {
    u8 m_Flags;  // 0x00: bit 5 once the part has finished (MoamoaEndWait)
    u8 pad_1[0x80 - 0x1];
};

struct Moamoa {
    u16 m_Flags;  // 0x00: MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartNum;         // 0x04
    u8 pad_8[0x10 - 0x8];
    MoamoaPart* m_Parts;   // 0x10
    u8 pad_18[0x30 - 0x18];
    math::Vec3 m_StampPos;  // 0x30: where the stamp is
};

// 0x7102610c00. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

// The crowd's set-up and update (0x7100a6f010, 0x7100a6f5a0; not decompiled yet).
HIDDEN void initMoamoa();
HIDDEN void updateMoamoa();

}  // namespace eki_00

// The little Moamoas of the crowd.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"モアモア", "N_WaitA1", 0.0f},
    {"モアモア", "N_WaitA1", 2.0f},
    {"モアモア", "N_WaitA1", 4.0f},
    {"モアモア", "N_WaitA1", 6.0f},
    {"モアモア", "N_WaitA1", 8.0f},
    {"モアモア", "N_WaitA1", 10.0f},
    {"モアモア", "N_WaitA1", 12.0f},
    {"モアモア", "N_WaitA1", 14.0f},
    {"モアモア", "N_WaitA1", 16.0f},
    {"モアモア", "N_WaitA1", 18.0f},
    {"モアモア", "N_WaitA1", 20.0f},
    {"モアモア", "N_WaitA1", 22.0f},
    {"モアモア", "N_WaitA1", 24.0f},
    {"モアモア", "N_WaitA1", 26.0f},
    {"モアモア", "N_WaitA1", 28.0f},
    {"モアモア", "N_WaitA1", 30.0f},
    {"モアモア", "N_WaitA1", 32.0f},
    {"モアモア", "N_WaitA1", 34.0f},
    {"モアモア", "N_WaitA1", 36.0f},
    {"モアモア", "N_WaitA1", 38.0f},
    {"モアモア", "N_DamageA1", 0.0f},
    {"モアモア", "N_DamageA1", 4.0f},
    {"モアモア", "N_DamageA1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, eki_00::initMoamoa, eki_00::updateMoamoa, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    if (f) {
        eki_00::g_Moamoa->m_Flags |= flag;
    } else {
        eki_00::g_Moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

static void SetMoamoaDisp(bool f) {
    wld::fld::nannpc::GetMassWork().disp = f;
    as::Context::current()->done();
}

static void MoamoaExit() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

// Waits until every part has finished.
static void MoamoaEndWait() {
    eki_00::Moamoa* moamoa = eki_00::g_Moamoa;
    eki_00::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartNum; i++, part++) {
        if (!(part->m_Flags & 0x20)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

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
