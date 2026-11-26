// The script namespace `hei_10`.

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

namespace hei_10 {

// The chorobons' hooks of the crowd (not decompiled yet; hidden: they are in this file in main).
HIDDEN void prepareChorobons();  // 0x7100a4fac0
HIDDEN void updateChorobons();   // 0x7100a4ff10

// One chorobon of the crowd (0x40 bytes). Only what the natives use is mapped.
struct Chorobon {
    u8 pad_0[0x2];
    u16 m_State;  // 1: run away (evt_chorobon_escape); 99: gone (evt_chorobon_wait)
    u8 pad_4[0x30 - 0x4];
    u16 m_Escaping;  // set with the state by evt_chorobon_escape
    u8 pad_32[0x40 - 0x32];
};

// The chorobons (0x710260d000; the hooks allocate it).
struct ChorobonWork {
    u8 pad_0[0x4];
    s32 m_Count;
    Chorobon* m_Chorobons;
};

extern __attribute__((visibility("hidden"))) ChorobonWork* g_ChorobonWork;

}  // namespace hei_10

// The chorobons of the crowd (0x7100f014e0).
static const wld::fld::nannpc::Entry s_ChorobonEntries[] = {
    {"チョロボン", "N_WaitA1", 0.0f},
    {"チョロボン", "N_WaitA1", 2.0f},
    {"チョロボン", "N_WaitA1", 4.0f},
    {"チョロボン", "N_WaitA1", 6.0f},
    {"チョロボン", "N_WaitA1", 8.0f},
    {"チョロボン", "N_WaitA1", 10.0f},
    {"チョロボン", "N_WaitA1", 12.0f},
    {"チョロボン", "N_WaitA1", 14.0f},
    {"チョロボン", "N_WaitA1", 16.0f},
    {"チョロボン", "N_WaitA1", 18.0f},
    {"チョロボン", "N_WaitA1", 20.0f},
    {"チョロボン", "N_WaitA1", 22.0f},
    {"チョロボン", "N_WaitA1", 24.0f},
    {"チョロボン", "N_WaitA1", 26.0f},
    {"チョロボン", "N_WaitA1", 28.0f},
    {"チョロボン", "N_WaitA1", 30.0f},
    {"チョロボン", "N_WaitA1", 32.0f},
    {"チョロボン", "N_WaitA1", 34.0f},
    {"チョロボン", "N_WaitA1", 36.0f},
    {"チョロボン", "N_WaitA1", 38.0f},
    {nullptr, nullptr, 0.0f},
};

static void evt_ext_entry(s32 pose_num) {
    wld::fld::nannpc::SetupWithCount(pose_num, s_ChorobonEntries, hei_10::prepareChorobons,
                                     hei_10::updateChorobons, nullptr);
    as::Context::current()->done();
}

// Every chorobon runs away.
static void evt_chorobon_escape() {
    hei_10::ChorobonWork* work = hei_10::g_ChorobonWork;
    hei_10::Chorobon* chorobon = work->m_Chorobons;
    for (s32 i = 0; i < work->m_Count; i++, chorobon++) {
        chorobon->m_State = 1;
        chorobon->m_Escaping = 1;
    }
}

// Once every chorobon is gone, releases the crowd.
static void evt_chorobon_wait() {
    hei_10::ChorobonWork* work = hei_10::g_ChorobonWork;
    hei_10::Chorobon* chorobon = work->m_Chorobons;
    for (s32 i = 0; i < work->m_Count; i++, chorobon++) {
        if (chorobon->m_State != 99) {
            return;
        }
    }
    wld::fld::nannpc::ReleaseWithCount();
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(0.0f, 1.5f, 0.0f);

// The script API of namespace `hei_10`.
static as::RegisterGlobalFunction s_evt_ext_entry("hei_10", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num)");
static as::RegisterGlobalFunction s_evt_chorobon_escape("hei_10", asFUNCTION(evt_chorobon_escape), "void evt_chorobon_escape()");
static as::RegisterGlobalFunction s_evt_chorobon_wait("hei_10", asFUNCTION(evt_chorobon_wait), "void evt_chorobon_wait()");
