// The script namespace `usu_00`.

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

namespace usu_00_native {
}  // namespace usu_00_native

using namespace usu_00_native;


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(25.0f, 0.0f, -13.0f);

namespace usu_00 {

// The crowd's hooks (not decompiled yet; hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a57e40
HIDDEN void updateCrowd();   // 0x7100a584b0

// One soldier of Bowser's army in the crowd (0x40 bytes). Only what the natives use is mapped.
struct Soldier {
    u8 m_Mode;  // 0: gather (KpaSenZakoSyugo, KpaSenTogeSyugo)
    u8 pad_1[0x40 - 0x1];
};

// The number of minions and of spinies; the spinies follow the minions.
const s32 ZAKO_NUM = 100;
const s32 TOGE_NUM = 100;

// The soldiers (0x710260fd30; the hooks allocate them). Hidden: they are in this file in main.
extern __attribute__((visibility("hidden"))) Soldier* g_Soldiers;

}  // namespace usu_00

// The crowd (0x7100f016d8).
static const wld::fld::nannpc::Entry s_CrowdEntries[] = {
    {"軍団ザコ敵", "N_WaitA1", 0.0f},
    {"軍団ザコ敵", "N_WaitA1", 8.0f},
    {"軍団ザコ敵", "N_WaitA1", 16.0f},
    {"軍団ザコ敵", "N_WaitA1", 24.0f},
    {"軍団ザコ敵", "N_WaitA1", 32.0f},
    {"軍団ザコ敵", "N_WaitA1", 40.0f},
    {"軍団ザコ敵", "N_RunA1", 0.0f},
    {"軍団ザコ敵", "N_RunA1", 7.0f},
    {"軍団ザコ敵", "N_RunA1", 14.0f},
    {"トゲノコ", "N_WaitA1", 0.0f},
    {"トゲノコ", "N_WaitA1", 8.0f},
    {"トゲノコ", "N_WaitA1", 16.0f},
    {"トゲノコ", "N_WaitA1", 24.0f},
    {"トゲノコ", "N_WaitA1", 32.0f},
    {"トゲノコ", "N_WaitA1", 40.0f},
    {"トゲノコ", "N_RunA1", 0.0f},
    {"トゲノコ", "N_RunA1", 7.0f},
    {"トゲノコ", "N_RunA1", 14.0f},
    {"ハンマーブロス", "N_WaitA1", 0.0f},
    {"ハンマーブロス", "N_WaitA1", 8.0f},
    {"ハンマーブロス", "N_WaitA1", 16.0f},
    {"ハンマーブロス", "N_WaitA1", 24.0f},
    {"ハンマーブロス", "N_WaitA1", 32.0f},
    {"ハンマーブロス", "N_WaitA1", 40.0f},
    {"ハンマーブロス", "N_RunA1", 0.0f},
    {"ハンマーブロス", "N_RunA1", 7.0f},
    {"ハンマーブロス", "N_RunA1", 14.0f},
    {"カメック_地上", "N_WaitA1", 0.0f},
    {"カメック_地上", "N_WaitA1", 8.0f},
    {"カメック_地上", "N_WaitA1", 16.0f},
    {"カメック_地上", "N_WaitA1", 24.0f},
    {"カメック_地上", "N_WaitA1", 32.0f},
    {"カメック_地上", "N_WaitA1", 40.0f},
    {"カメック_地上", "N_WaitA1", 48.0f},
    {"カメック_地上", "N_WaitA1", 56.0f},
    {"カメック_地上", "N_RunA1", 0.0f},
    {"カメック_地上", "N_RunA1", 7.0f},
    {"カメック_地上", "N_RunA1", 14.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_CrowdEntries, usu_00::prepareCrowd, usu_00::updateCrowd, nullptr);
    as::Context::current()->done();
}

// The minions gather.
static void KpaSenZakoSyugo() {
    usu_00::Soldier* soldiers = usu_00::g_Soldiers;
    for (s32 i = 0; i < usu_00::ZAKO_NUM; i++) {
        soldiers[i].m_Mode = 0;
    }
    as::Context::current()->done();
}

// The spinies gather.
static void KpaSenTogeSyugo() {
    usu_00::Soldier* soldiers = usu_00::g_Soldiers;
    for (s32 i = usu_00::ZAKO_NUM; i < usu_00::ZAKO_NUM + usu_00::TOGE_NUM; i++) {
        soldiers[i].m_Mode = 0;
    }
    as::Context::current()->done();
}

// The script API of namespace `usu_00`.
static as::RegisterGlobalFunction s_ExtEntry("usu_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_KpaSenZakoSyugo("usu_00", asFUNCTION(KpaSenZakoSyugo), "void KpaSenZakoSyugo()");
static as::RegisterGlobalFunction s_KpaSenTogeSyugo("usu_00", asFUNCTION(KpaSenTogeSyugo), "void KpaSenTogeSyugo()");
