// The script namespace `rsh_05`.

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

namespace rsh_05_native {
HIDDEN void MoamoaKouraHitCheck();
}  // namespace rsh_05_native

using namespace rsh_05_native;

namespace rsh_05 {

// A part of Moamoa (0x80 bytes). Only what the natives use is mapped.
struct MoamoaPart {
    u16 m_Flags;  // MOAMOA_PART_FLAG_*

    u8 pad_2[0x80 - 0x2];
};

// m_Flags of a MoamoaPart: the part has finished its end (MoamoaEndWait).
const u16 MOAMOA_PART_FLAG_END = 0x20;

// Moamoa (the boss). Only what the natives use is mapped.
struct Moamoa {
    u16 m_Flags;  // MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartCount;
    MoamoaPart* m_Parts;  // 0x80 bytes each
    math::Vec3 m_Targets[2];  // the two places the player can hit (MoamoaTargetOff)
    u8 pad_30[0x70 - 0x30];
    math::Vec3 m_StampPos;  // where the stamp is
    s16 m_HitCount;           // MoamoaKouraHitCheck
    s16 m_TargetCounts[2];    // 100 once a target is off (MoamoaTargetOff)
};

// m_Flags of Moamoa: target 0 or 1 is off (MoamoaTargetOff).
const u16 MOAMOAWORK_FLAG_Target0Off = 0x1000;
const u16 MOAMOAWORK_FLAG_Target1Off = 0x2000;

// 0x71026106e8. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_05

namespace rsh_05 {

// The crowd's hooks (not decompiled yet; hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a61280
HIDDEN void updateCrowd();   // 0x7100a619f0

}  // namespace rsh_05

// The crowd (0x7100f02050).
static const wld::fld::nannpc::Entry s_CrowdEntries[] = {
    {"モアモア", "N_WaitC1", 0.0f},
    {"モアモア", "N_WaitC1", 2.0f},
    {"モアモア", "N_WaitC1", 4.0f},
    {"モアモア", "N_WaitC1", 6.0f},
    {"モアモア", "N_WaitC1", 8.0f},
    {"モアモア", "N_WaitC1", 10.0f},
    {"モアモア", "N_WaitC1", 12.0f},
    {"モアモア", "N_WaitC1", 14.0f},
    {"モアモア", "N_WaitC1", 16.0f},
    {"モアモア", "N_WaitC1", 18.0f},
    {"モアモア", "N_WaitC1", 20.0f},
    {"モアモア", "N_WaitC1", 22.0f},
    {"モアモア", "N_WaitC1", 24.0f},
    {"モアモア", "N_WaitC1", 26.0f},
    {"モアモア", "N_WaitC1", 28.0f},
    {"モアモア", "N_WaitC1", 30.0f},
    {"モアモア", "N_WaitC1", 32.0f},
    {"モアモア", "N_WaitC1", 34.0f},
    {"モアモア", "N_WaitC1", 36.0f},
    {"モアモア", "N_WaitC1", 38.0f},
    {"モアモア", "N_DamageA1", 0.0f},
    {"モアモア", "N_DamageA1", 4.0f},
    {"モアモア", "N_DamageA1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(300, s_CrowdEntries, rsh_05::prepareCrowd, rsh_05::updateCrowd, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    if (f) {
        moamoa->m_Flags |= flag;
    } else {
        moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

// Turns target `no` off: it takes the place of the other one.
static void MoamoaTargetOff(s32 no) {
    if (no <= 1) {
        rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
        moamoa->m_Targets[no] = moamoa->m_Targets[1 - no];
        moamoa->m_TargetCounts[no] = 100;
        if (no == 0) {
            moamoa->m_Flags |= rsh_05::MOAMOAWORK_FLAG_Target0Off;
        } else {
            moamoa->m_Flags |= rsh_05::MOAMOAWORK_FLAG_Target1Off;
        }
    }
    as::Context::current()->done();
}

static void MoamoaExit() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

// Waits until every part of Moamoa has finished its end.
static void MoamoaEndWait() {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    rsh_05::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        if (!(part->m_Flags & rsh_05::MOAMOA_PART_FLAG_END)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return rsh_05::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50618
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d5061c
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50620
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d50624

// Turns every crowd NPC of the boss back to the front.
static void MoamoaRYReset() {
    for (s32 i = 0; i < rsh_05::g_Moamoa->m_PartCount; i++) {
        wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[i];
        npc->ry = 0.0f;
        npc->reqRy = 0.0f;
    }
    as::Context::current()->done();
}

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
