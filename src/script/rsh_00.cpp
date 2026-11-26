// The script namespace `rsh_00`.

#include <cstring>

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

namespace rsh_00_native {
}  // namespace rsh_00_native

using namespace rsh_00_native;

namespace rsh_00 {

// The moamoas' hooks of the crowd (not decompiled yet; hidden: they are in this file in main).
HIDDEN void initMoamoa();    // 0x7100a5f7d0
HIDDEN void updateMoamoa();  // 0x7100a60220

// A moamoa of the crowd (0x40 bytes). Only what the natives use is mapped.
struct Moamoa {
    u16 m_Flags;      // 1: it has appeared (evt_moamoa_set_one)
    s16 m_Seq;        // its step (evt_moamoa_set_seq_all)
    s32 m_SeqTimer;   // cleared with the step by evt_moamoa_set_one
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Pos;  // 0x10 (evt_moamoa_set_one)
    s32 m_Phase;      // 0x20: cleared with the step by evt_moamoa_set_one
    u8 pad_24[0x40 - 0x24];
};

// The moamoas (0x7102610460; the crowd's hooks allocate them). Hidden: they are in this file in main.
struct MoamoaWork {
    u8 pad_0[0x4];
    s32 m_Count;
    Moamoa* m_Moamoas;
};

extern __attribute__((visibility("hidden"))) MoamoaWork* g_MoamoaWork;

}  // namespace rsh_00

// The moamoas of the crowd (0x7100f01e58).
static const wld::fld::nannpc::Entry s_Entries[] = {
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
    {nullptr, nullptr, 0.0f},
};

// Sets up the moamoa crowd of the map, sized after the map.
static void ExtEntry() {
    s32 num;
    const char* map = pouch::g_PouchData->mapName.c_str();
    if (std::strncmp(map, "rsh_00", 6) == 0) {
        num = 640;
    } else if (std::strncmp(map, "rsh_01", 6) == 0) {
        num = 160;
    } else if (std::strncmp(map, "rsh_02", 6) == 0) {
        num = 240;
    } else if (std::strncmp(map, "rsh_03", 6) == 0) {
        num = 320;
    } else if (std::strncmp(map, "rsh_04", 6) == 0) {
        num = 240;
    } else {
        num = 0;
    }
    wld::fld::nannpc::SetupWithCount(num, s_Entries, rsh_00::initMoamoa, rsh_00::updateMoamoa, nullptr);
    as::Context::current()->done();
}

// Makes moamoa `no` appear at `pos` (step 3), with its sound; the first time, its crowd NPC is
// turned to -45 degrees.
static void evt_moamoa_set_one(s32 no, math::Vec3& pos) {
    rsh_00::MoamoaWork* work = rsh_00::g_MoamoaWork;
    rsh_00::Moamoa* moamoa = &work->m_Moamoas[no];
    wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[no];
    moamoa->m_Seq = 3;
    moamoa->m_Pos = pos;
    moamoa->m_SeqTimer = 0;
    moamoa->m_Phase = 0;
    snd::se::PlayPos("", "SE_EVT_rsh_MOA_Appear1",
                     snd::fnd::Vec3(work->m_Moamoas->m_Pos.get_x(), work->m_Moamoas->m_Pos.get_y(),
                                    work->m_Moamoas->m_Pos.get_z()),
                     snd::Fade(0.0f), 0.0f, 1.0f);
    if (!(moamoa->m_Flags & 1)) {
        moamoa->m_Flags |= 1;
        npc->angle = -45.0f;
    }
    as::Context::current()->done();
}

// Brings every moamoa at least to step `seq`.
static void evt_moamoa_set_seq_all(s32 seq) {
    rsh_00::MoamoaWork* work = rsh_00::g_MoamoaWork;
    rsh_00::Moamoa* moamoa = work->m_Moamoas;
    for (s32 i = 0; i < work->m_Count; i++, moamoa++) {
        if (moamoa->m_Seq < seq) {
            moamoa->m_Seq = seq;
        }
    }
    as::Context::current()->done();
}

// The script API of namespace `rsh_00`.
static as::RegisterGlobalFunction s_ExtEntry("rsh_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_evt_moamoa_set_one("rsh_00", asFUNCTION(evt_moamoa_set_one), "void evt_moamoa_set_one(int no, math::Vec3& pos)");
static as::RegisterGlobalFunction s_evt_moamoa_set_seq_all("rsh_00", asFUNCTION(evt_moamoa_set_seq_all), "void evt_moamoa_set_seq_all(int seq)");
