// The script namespace `jin_00`.

#include <algorithm>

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

namespace jin_00_native {
HIDDEN void Syugo();
HIDDEN void Huttobu();
}  // namespace jin_00_native

using namespace jin_00_native;

namespace jin_00 {

// One of the event's sequences (0x70 bytes).
struct Seq {
    u8 pad_0[0x60];
    f32 m_Time;  // 0x60: set far ahead by TikadukuStop and Turiageru
    u8 pad_64[0x68 - 0x64];
    u8 m_Seq;  // GetSeq
    u8 pad_69[0x70 - 0x69];
};

// The state of the event. Hidden: the event, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Seq* g_Seqs;            // 0x71026101c0
extern __attribute__((visibility("hidden"))) s32 g_EndProcNum;       // 0x71026101c8
extern __attribute__((visibility("hidden"))) s32 g_HaritukiNum;      // 0x71026101cc
extern __attribute__((visibility("hidden"))) s32 g_HuttobiNum;       // 0x71026101d0
extern __attribute__((visibility("hidden"))) bool g_EventFlag;       // 0x71026101ec
// FAKE: `used` keeps its loads while the event that sets it is not written (0x71026101f0).
__attribute__((used)) math::Vec3 g_RotCenter;

// The crowd's set-up and update (0x7100a59ee0, 0x7100a5a700; not decompiled yet).
HIDDEN void initTeresa();
HIDDEN void updateTeresa();

}  // namespace jin_00

// The Boos of the crowd.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"テレサ", "N_WaitA1", 0.0f},
    {"テレサ", "N_WaitA1", 5.0f},
    {"テレサ", "N_WaitA1", 10.0f},
    {"テレサ", "N_WaitA1", 15.0f},
    {"テレサ", "N_WaitA1", 20.0f},
    {"テレサ", "N_WaitA1", 25.0f},
    {"テレサ", "N_WaitA1", 30.0f},
    {"テレサ", "N_WaitA1", 35.0f},
    {"テレサ", "N_WaitA1", 40.0f},
    {"テレサ", "N_WaitA1", 45.0f},
    {"テレサ", "N_WaitA1", 50.0f},
    {"テレサ", "N_WaitA1", 55.0f},
    {"テレサ", "N_WaitA1", 60.0f},
    {"テレサ", "N_WaitA1", 65.0f},
    {"テレサ", "N_WaitA1", 70.0f},
    {"テレサ", "N_WaitA1", 75.0f},
    {"テレサ", "N_WalkA1", 0.0f},
    {"テレサ", "N_WalkA1", 2.0f},
    {"テレサ", "N_WalkA1", 4.0f},
    {"テレサ", "N_WalkA1", 6.0f},
    {"テレサ", "N_WalkA1", 8.0f},
    {"テレサ", "N_DamageA1", 0.0f},
    {"テレサ", "N_DamageA1", 2.0f},
    {"テレサ", "N_DamageA1", 4.0f},
    {"テレサ", "N_DamageA1", 6.0f},
    {"テレサ", "N_AttackB1", 0.0f},
    {"テレサ", "N_AttackB1", 1.0f},
    {"テレサ", "N_AttackB1", 2.0f},
    {"テレサ", "N_AttackB1", 3.0f},
    {"テレサ", "N_AttackB1", 4.0f},
    {"テレサ", "N_AttackB1", 5.0f},
    {"テレサ", "N_AttackB1", 6.0f},
    {"テレサ", "N_AttackB1", 7.0f},
    {"テレサ", "N_AttackB1", 8.0f},
    {"テレサ", "N_AttackB1", 9.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, jin_00::initTeresa, jin_00::updateTeresa, nullptr);
    as::Context::current()->done();
}

static void SetEventFlag(bool flag) {
    jin_00::g_EventFlag = flag;
    as::Context::current()->done();
}

// Stops the Boos that are not flying off.
static void TikadukuStop() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != 10 && seq.m_Seq != 11) {
            seq.m_Seq = 4;
            seq.m_Time = 99999.0f;
        }
    }
    as::Context::current()->done();
}

static void DispOff() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = 0;
    }
    as::Context::current()->done();
}

static void Turiageru() {
    s32 num = wld::fld::nannpc::GetMassWork().num;
    jin_00::g_EndProcNum = 0;
    jin_00::Seq* seqs = jin_00::g_Seqs;
    for (s32 i = 0; i < num; i++) {
        jin_00::Seq& seq = seqs[i];
        if (seq.m_Seq != 9) {
            if (seq.m_Seq == 7) {
                seq.m_Seq = 80;
            } else {
                seq.m_Time = 99999.0f;
            }
        }
    }
    as::Context::current()->done();
}

static void End() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

static s32 GetSeq(s32 index) {
    as::Context::current()->done();
    return jin_00::g_Seqs[index].m_Seq;
}

static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_00::g_EndProcNum;
}

static s32 GetHaritukiNum() {
    as::Context::current()->done();
    return jin_00::g_HaritukiNum;
}

static s32 GetHuttobiNum() {
    as::Context::current()->done();
    return jin_00::g_HuttobiNum;
}

// Waits until all 200 have finished.
static void WaitEndSeq() {
    s32 num = jin_00::g_EndProcNum;
    as::Context* context = as::Context::current();
    if (num != 200) {
        context->wait();
    } else {
        context->done();
    }
}

static math::Vec3 GetRotCenter() {
    math::Vec3 center;
    center = jin_00::g_RotCenter;
    as::Context::current()->done();
    return center;
}

static void MarioSpd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    mario->m_StickMoveScale = (f32)std::min(jin_00::g_HaritukiNum, 20) / -20.0f + 1.0f;
    as::Context::current()->done();
}

static void Effect(const math::Vec3& pos) {
    as::Context::current()->done();
}

const s32 NUM_TERESA = 200;  // 0x7100d50580
const s32 HARITUKI_MAX = 20;  // 0x7100d50584
const s32 HUTTOBASU_MAX = 20;  // 0x7100d50588

// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(53.5f, 0.0f, 0.0f);

// The script API of namespace `jin_00`.
static as::RegisterGlobalProperty s_NUM_TERESA("jin_00", "as_s32 NUM_TERESA", &NUM_TERESA);
static as::RegisterGlobalProperty s_HARITUKI_MAX("jin_00", "as_s32 HARITUKI_MAX", &HARITUKI_MAX);
static as::RegisterGlobalProperty s_HUTTOBASU_MAX("jin_00", "as_s32 HUTTOBASU_MAX", &HUTTOBASU_MAX);
static as::RegisterGlobalFunction s_ExtEntry("jin_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetEventFlag("jin_00", asFUNCTION(SetEventFlag), "void SetEventFlag(bool flag)");
static as::RegisterGlobalFunction s_GetSeq("jin_00", asFUNCTION(GetSeq), "int GetSeq(int index)");
static as::RegisterGlobalFunction s_TikadukuStop("jin_00", asFUNCTION(TikadukuStop), "void TikadukuStop(void)");
static as::RegisterGlobalFunction s_Syugo("jin_00", asFUNCTION(Syugo), "void Syugo(void)");
static as::RegisterGlobalFunction s_DispOff("jin_00", asFUNCTION(DispOff), "void DispOff(void)");
static as::RegisterGlobalFunction s_Huttobu("jin_00", asFUNCTION(Huttobu), "void Huttobu(void)");
static as::RegisterGlobalFunction s_Turiageru("jin_00", asFUNCTION(Turiageru), "void Turiageru(void)");
static as::RegisterGlobalFunction s_End("jin_00", asFUNCTION(End), "void End(void)");
static as::RegisterGlobalFunction s_GetEndProcNum("jin_00", asFUNCTION(GetEndProcNum), "int GetEndProcNum(void)");
static as::RegisterGlobalFunction s_GetHaritukiNum("jin_00", asFUNCTION(GetHaritukiNum), "int GetHaritukiNum(void)");
static as::RegisterGlobalFunction s_GetHuttobiNum("jin_00", asFUNCTION(GetHuttobiNum), "int GetHuttobiNum(void)");
static as::RegisterGlobalFunction s_WaitEndSeq("jin_00", asFUNCTION(WaitEndSeq), "void WaitEndSeq(void)");
static as::RegisterGlobalFunction s_GetRotCenter("jin_00", asFUNCTION(GetRotCenter), "math::Vec3 GetRotCenter(void)");
static as::RegisterGlobalFunction s_MarioSpd("jin_00", asFUNCTION(MarioSpd), "void MarioSpd(void)");
static as::RegisterGlobalFunction s_Effect("jin_00", asFUNCTION(Effect), "void Effect(const math::Vec3& pos)");
