// The script namespace `rsh_06`.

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

namespace rsh_06_native {
HIDDEN void MoamoaFusion();
HIDDEN void MoamoaFusionSkip();
HIDDEN void SetMoamoaKind();
}  // namespace rsh_06_native

using namespace rsh_06_native;

namespace rsh_06 {

// A part of Moamoa (0x90 bytes). Only what the natives use is mapped.
struct MoamoaPart {
    u16 m_Flags;  // MOAMOA_PART_FLAG_*
    u16 m_State;  // MoamoaBlow sets 0x49

    u8 pad_4[0x90 - 0x4];
};

// m_Flags of a MoamoaPart: cleared when Moamoa is blown away (MoamoaBlow).
const u16 MOAMOA_PART_FLAG_HOLD = 0x400;

// Moamoa (the boss). Only what the natives use is mapped.
struct Moamoa {
    u16 m_Flags;  // MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartCount;
    MoamoaPart* m_Parts;  // 0x90 bytes each
    u8 pad_10[0x20 - 0x10];
    math::Vec3 m_StampPos;  // where the stamp is
};

// 0x7102610990. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_06

namespace rsh_06 {

// The crowd's hooks (not decompiled yet; hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a68550
HIDDEN void updateCrowd();   // 0x7100a697a0

}  // namespace rsh_06

// The crowd (0x7100f022b0).
static const wld::fld::nannpc::Entry s_CrowdEntries[] = {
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
    {"モアモア", "N_DamageA1", 2.0f},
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
    {"グルメキノピオ", "N_PanicA1", 0.0f},
    {"グルメキノピオ", "N_PanicA1", 4.0f},
    {"グルメキノピオ", "N_PanicA1", 8.0f},
    {"コック", "N_SurpriseA1", 0.0f},
    {"コック", "N_SurpriseA1", 4.0f},
    {"コック", "N_SurpriseA1", 8.0f},
    {"ポワン探偵", "N_SurpriseA1", 0.0f},
    {"ポワン探偵", "N_SurpriseA1", 4.0f},
    {"ポワン探偵", "N_SurpriseA1", 8.0f},
    {"サラリーマン", "N_TalkB1", 0.0f},
    {"サラリーマン", "N_TalkB1", 4.0f},
    {"サラリーマン", "N_TalkB1", 8.0f},
    {"マダム", "N_PanicA1", 0.0f},
    {"マダム", "N_PanicA1", 4.0f},
    {"マダム", "N_PanicA1", 8.0f},
    {"ナリキンパパ", "N_RunB1", 0.0f},
    {"ナリキンパパ", "N_RunB1", 4.0f},
    {"ナリキンパパ", "N_RunB1", 8.0f},
    {"ナリキンママ", "N_RunB1", 0.0f},
    {"ナリキンママ", "N_RunB1", 4.0f},
    {"ナリキンママ", "N_RunB1", 8.0f},
    {"コナリキン", "N_RunC1", 0.0f},
    {"コナリキン", "N_RunC1", 4.0f},
    {"コナリキン", "N_RunC1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(800, s_CrowdEntries, rsh_06::prepareCrowd, rsh_06::updateCrowd, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    if (f) {
        moamoa->m_Flags |= flag;
    } else {
        moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

// Blows every part of Moamoa away.
static void MoamoaBlow() {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    rsh_06::MoamoaPart* parts = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++) {
        parts[i].m_State = 0x49;
        parts[i].m_Flags &= ~rsh_06::MOAMOA_PART_FLAG_HOLD;
    }
    as::Context::current()->done();
}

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

// Turns every crowd NPC of the boss back to the front.
static void MoamoaRYReset() {
    for (s32 i = 0; i < rsh_06::g_Moamoa->m_PartCount; i++) {
        wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[i];
        npc->ry = 0.0f;
        npc->reqRy = 0.0f;
    }
    as::Context::current()->done();
}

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
