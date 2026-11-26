// The script namespace `las_05`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace las_05 {

// The state of the senkaron fight the event sets up.
struct Senkaron {
    bool m_AttackStart;  // senkaronAttackStart
    bool m_ToEscape;     // senkaronToEscape
    bool m_MesPushing;   // senkaronFlagOnMesPushing, senkaronFlagOffMesPushing
    u8 pad_3[0x8 - 0x3];
    u32 m_PushFlags;  // senkaronGetMarioPushedFlag: any but bit 2
};

// 0x7102610e38. Hidden: the event that allocates it, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Senkaron* g_Senkaron;

// Where the hammer last hit the crowd, how many it hit and how far it got into the base
// (0x7102610e20 to 0x7102610e30). Hidden: the crowd's update, not decompiled yet, writes them.
extern HIDDEN f32 g_HammerHitZ;
extern HIDDEN f32 g_HammerHitX;
extern HIDDEN f32 g_HammerHitY;
extern HIDDEN s32 g_IntoBasePoint;
extern HIDDEN s32 g_HammerHitCnt;

// The crowd's set-up and update (0x7100a74670, 0x7100a74970; not decompiled yet).
HIDDEN void initSenkaron();
HIDDEN void updateSenkaron();

// The sound of a Karon the hammer sends flying at `pos`, louder the more it has hit
// (0x7100a76300; called by updateSenkaron).
HIDDEN void PlayFlyOffSe(const math::Vec3& pos);

}  // namespace las_05

// The skeletal Karons of the senkaron.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"カロン", "N_RunA1", 0.0f},
    {"カロン", "N_RunA1", 2.0f},
    {"カロン", "N_RunA1", 4.0f},
    {"カロン", "N_RunA1", 6.0f},
    {"カロン", "N_RunA1", 8.0f},
    {"カロン", "N_RunA1", 10.0f},
    {"カロン", "N_RunA1", 12.0f},
    {"カロン", "N_RunA1", 14.0f},
    {"カロン", "N_RunA1", 16.0f},
    {"カロン", "N_RunA1", 18.0f},
    {"カロン", "N_RunA1", 20.0f},
    {"カロン", "N_RunA1", 22.0f},
    {"カロン", "N_DamageA1", 0.0f},
    {nullptr, nullptr, 0.0f},
};

void las_05::PlayFlyOffSe(const math::Vec3& pos) {
    if (las_05::g_HammerHitCnt < 2) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_1", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 3) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_2", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 5) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_3", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 8) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_4", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 11) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_5", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_6", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

static void senkaron_entry_event() {
    las_05::g_HammerHitZ = 0.0f;
    las_05::g_HammerHitX = 0.0f;
    las_05::g_HammerHitY = -1000.0f;
    las_05::g_IntoBasePoint = 0;
    las_05::g_HammerHitCnt = 0;
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, las_05::initSenkaron, las_05::updateSenkaron, nullptr);
    as::Context::current()->done();
}

static void senkaronToEscape() {
    las_05::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

static void senkaronFlagOnMesPushing() {
    las_05::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

static void senkaronFlagOffMesPushing() {
    las_05::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

static void senkaronAttackStart() {
    las_05::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = (las_05::g_Senkaron->m_PushFlags & ~4u) != 0;
    as::Context::current()->done();
}

static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return las_05::g_IntoBasePoint;
}

static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(las_05::g_HammerHitX, las_05::g_HammerHitY, las_05::g_HammerHitZ);
    as::Context::current()->done();
    return las_05::g_HammerHitCnt;
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(54.0f, 0.0f, 0.0f);

// The script API of namespace `las_05`.
static as::RegisterGlobalFunction s_senkaron_entry_event("las_05", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("las_05", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("las_05", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("las_05", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("las_05", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("las_05", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("las_05", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("las_05", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
