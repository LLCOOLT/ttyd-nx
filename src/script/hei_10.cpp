// The script namespace `hei_10`.

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace hei_10 {

// The chorobons' hooks of the crowd.
void prepareChorobons();  // 0x7100a4fac0
void updateChorobons();   // 0x7100a4ff10

// One chorobon of the crowd (0x40 bytes). Only what the natives use is mapped.
struct Chorobon {
    u8 pad_0[0x2];
    u16 m_State;  // 1: run away (evt_chorobon_escape); 99: gone (evt_chorobon_wait); 100: jumping
    u16 m_Timer;  // 0x4
    u8 pad_6[0x10 - 0x6];
    math::Vec3 m_Target;  // 0x10: where a jump goes
    f32 m_SpeedY;   // 0x20
    u8 pad_24[0x2c - 0x24];
    f32 m_Gravity;  // 0x2c
    u16 m_Escaping;  // 0x30: set with the state by evt_chorobon_escape
    u8 pad_32[0x40 - 0x32];
};
static_assert(sizeof(Chorobon) == 0x40, "Chorobon layout");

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


// A position the natives place things from (the map's base point; 0x710260cf30).
static math::Vec3 s_BasePos(0.0f, 1.5f, 0.0f);

// The chorobons are scattered over the field, 23 by 10 round the centre.
// 0x7100a4fac0
void hei_10::prepareChorobons() {
    ChorobonWork* work = static_cast<ChorobonWork*>(g_ScriptAllocator.Allocate(sizeof(ChorobonWork), 0x20));
    g_ChorobonWork = work;
    std::memset(work, 0, sizeof(ChorobonWork));
    work->m_Count = wld::fld::nannpc::GetMassWork().num;
    work->m_Chorobons = static_cast<Chorobon*>(g_ScriptAllocator.Allocate(work->m_Count * sizeof(Chorobon), 0x20));
    std::memset(work->m_Chorobons, 0, work->m_Count * sizeof(Chorobon));
    for (s32 i = 0; i < work->m_Count; i++) {
        wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[i];
        Chorobon& chorobon = work->m_Chorobons[i];
        npc.flags |= 7;
        npc.mtx = math::Mtx44::Identity();
        npc.pos.set_x(math::Randf(-230.0f, 230.0f) * 0.1f);
        npc.pos.set_y(s_BasePos.get_y() - 1.5f);
        npc.pos.set_z(math::Randf(-100.0f, 100.0f) * 0.1f);
        chorobon.m_State = 0;
        chorobon.m_Timer = 0;
    }
}

// TODO: the chorobons' frame (0xc1c bytes): towards Mario ("mario"), each jumping chorobon
// (state 100) rises by m_SpeedY, which m_Gravity slows, and turns to m_Target (math::AngleABf);
// the others wait, hop round and, in state 1, run away until they are gone (99).
// 0x7100a4ff10
void hei_10::updateChorobons() {
    ChorobonWork* work = g_ChorobonWork;
    for (s32 i = 0; i < work->m_Count; i++) {
        wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[i];
        Chorobon& chorobon = work->m_Chorobons[i];
        if (chorobon.m_State == 100) {
            npc.pos.set_y(npc.pos.get_y() + chorobon.m_SpeedY);
            chorobon.m_SpeedY = chorobon.m_SpeedY - chorobon.m_Gravity;
            npc.dir = math::AngleABf(npc.pos.get_x(), npc.pos.get_z(), chorobon.m_Target.get_x(),
                                     chorobon.m_Target.get_z());
            // TODO: the landing and the other states.
        }
    }
}

// The script API of namespace `hei_10`.
static as::RegisterGlobalFunction s_evt_ext_entry("hei_10", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num)");
static as::RegisterGlobalFunction s_evt_chorobon_escape("hei_10", asFUNCTION(evt_chorobon_escape), "void evt_chorobon_escape()");
static as::RegisterGlobalFunction s_evt_chorobon_wait("hei_10", asFUNCTION(evt_chorobon_wait), "void evt_chorobon_wait()");
