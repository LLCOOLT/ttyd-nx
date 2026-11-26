// The script namespace `gon_03`.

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

namespace gon_03 {

// The state of the senkaron (Sir Swoop's hammer bros. fight) the event sets up.
struct Senkaron {
    bool m_AttackStart;   // senkaronAttackStart
    bool m_ToEscape;      // senkaronToEscape
    bool m_MesPushing;    // senkaronFlagOnMesPushing, senkaronFlagOffMesPushing
    bool m_MarioPushed;   // senkaronGetMarioPushedFlag
    f32 m_HammerHitX;     // 0x4: where the hammer last hit (senkaronGetHammerHitCnt)
    f32 m_HammerHitY;     // 0x8
    f32 m_HammerHitZ;     // 0xc
    s32 m_IntoBasePoint;  // 0x10: senkaronGetIntoBasePoint
    s32 m_HammerHitCnt;   // 0x14: senkaronGetHammerHitCnt
};

// 0x7102609a58. Hidden: the event that allocates it, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Senkaron* g_Senkaron;

// The crowd's set-up and update (0x7100a32510, 0x7100a32820; not decompiled yet).
HIDDEN void initSenkaron();
HIDDEN void updateSenkaron();

}  // namespace gon_03

// The thousand bony beetles of the senkaron.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"ホネノコ1000体", "N_RunA1", 0.0f},
    {"ホネノコ1000体", "N_RunA1", 2.0f},
    {"ホネノコ1000体", "N_RunA1", 4.0f},
    {"ホネノコ1000体", "N_RunA1", 6.0f},
    {"ホネノコ1000体", "N_RunA1", 8.0f},
    {"ホネノコ1000体", "N_RunA1", 10.0f},
    {"ホネノコ1000体", "N_RunA1", 12.0f},
    {"ホネノコ1000体", "N_RunA1", 14.0f},
    {"ホネノコ1000体", "N_RunA1", 16.0f},
    {"ホネノコ1000体", "N_RunA1", 18.0f},
    {"ホネノコ1000体", "N_RunA1", 20.0f},
    {"ホネノコ1000体", "N_RunA1", 22.0f},
    {"ホネノコ1000体", "N_DamageA1", 0.0f},
    {nullptr, nullptr, 0.0f},
};

static void senkaron_entry_event() {
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, gon_03::initSenkaron, gon_03::updateSenkaron, nullptr);
    as::Context::current()->done();
}

static void senkaronToEscape() {
    gon_03::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

static void senkaronFlagOnMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

static void senkaronFlagOffMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

static void senkaronAttackStart() {
    gon_03::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = gon_03::g_Senkaron->m_MarioPushed;
    as::Context::current()->done();
}

static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(gon_03::g_Senkaron->m_HammerHitX, gon_03::g_Senkaron->m_HammerHitY, gon_03::g_Senkaron->m_HammerHitZ);
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_HammerHitCnt;
}

static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_IntoBasePoint;
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(35.0f, 0.0f, 0.0f);

// The script API of namespace `gon_03`.
static as::RegisterGlobalFunction s_senkaron_entry_event("gon_03", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("gon_03", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("gon_03", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("gon_03", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("gon_03", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("gon_03", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("gon_03", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("gon_03", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
