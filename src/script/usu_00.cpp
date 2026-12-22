// The script namespace `usu_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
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

// The crowd's hooks.
void prepareCrowd();  // 0x7100a57e40
void updateCrowd();   // 0x7100a584b0

// One soldier of Bowser's army in the crowd (0x40 bytes).
struct Soldier {
    // 0: gather (KpaSenZakoSyugo, KpaSenTogeSyugo), after m_Count frames; 1: running;
    // SOLDIER_ARRIVED; SOLDIER_IDLE before the call.
    s8 m_Mode;
    u8 pad_1;
    s16 m_Count;     // 0x2
    f32 m_Rate;      // 0x4: the run from m_From (0) to m_To (1)
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_From;  // 0x10
    math::Vec3 m_To;    // 0x20
    // The entries of the stand motion after the run and of the run motion.
    u8 m_StandFirst;  // 0x30
    u8 m_StandLast;   // 0x31
    u8 m_RunFirst;    // 0x32
    u8 m_RunLast;     // 0x33
    u8 pad_34[0x40 - 0x34];
};
static_assert(sizeof(Soldier) == 0x40, "Soldier layout");

const s8 SOLDIER_ARRIVED = 99;
const s8 SOLDIER_IDLE = -1;

// The number of minions and of spinies; the spinies follow the minions.
const s32 ZAKO_NUM = 100;
const s32 TOGE_NUM = 100;

// The soldiers (0x710260fd30; the hooks allocate them).
static Soldier* g_Soldiers;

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

// The soldiers line up off stage: ten rows of minions on the right and of spinies on the left,
// each row starting three frames after the one before.
// 0x7100a57e40
void usu_00::prepareCrowd() {
    wld::fld::nannpc::MassNpc* npcs = wld::fld::nannpc::GetMassWork().table.get();
    math::Vec3 basePos = s_BasePos;
    g_Soldiers = static_cast<Soldier*>(g_ScriptAllocator.Allocate(0x3200, 0x20));
    math::Vec3 base = basePos + math::Vec3(8.5f, 0.0f, 7.5f);
    f32 baseX = base.get_x();
    f32 baseZ = base.get_z();
    // FAKE: see docs/FAKES.md (prepareCrowd): `n` counts along with `i`.
    s32 i = 0;
    for (s64 n = 0; n < wld::fld::nannpc::GetMassWork().num; n++, i++, npcs++) {
        wld::fld::nannpc::MassNpc& npc = *npcs;
        npc.flags |= 3;
        npc.mtx = math::Mtx43::Identity();
        if (i < ZAKO_NUM) {
            s32 row = static_cast<u8>(i) / 10;
            f32 col = static_cast<s32>(static_cast<u8>(i) % 10) - 5;
            npc.dir = 90.0f;
            Soldier& soldier = g_Soldiers[i];
            soldier.m_To = math::Vec3(baseX + (i / 10.0f) * 3.0f - 0.9f, 0.0f, baseZ + col * 5.0f);
            soldier.m_From = math::Vec3(baseX + 24.0f, 0.0f, baseZ + col * 2.0f);
            npc.pos = soldier.m_From;
            soldier.m_Count = row * 3 + 1;
            soldier.m_StandLast = 5;
            soldier.m_RunFirst = 6;
            soldier.m_RunLast = 8;
            soldier.m_StandFirst = 0;
            soldier.m_Rate = 0.0f - math::Randf(0.2f);
            soldier.m_Mode = SOLDIER_IDLE;
        } else {
            s32 k = i - ZAKO_NUM;
            f32 col = k % 10;
            npc.dir = 270.0f;
            {
                Soldier& soldier = g_Soldiers[i];
                soldier.m_To = math::Vec3(baseX + (k / -10.0f) * 30.0f * 0.1f - 15.0f, 0.0f,
                                          baseZ + (k % 10 - 5) * 50.0f * 0.1f);
                soldier.m_From.set_x(baseX - 41.5f);
                soldier.m_From.set_y(0.0f);
            }
            f32 z = IntplValue(-1.0f, 8.0f, 0, col, 9, false);
            {
                Soldier& soldier = g_Soldiers[i];
                soldier.m_From.set_z(baseZ + z);
                npc.pos = soldier.m_From;
                soldier.m_Count = (k / 10) * 3 + 1;
            }
            // One of the three kinds of spiny: its entries of the stand and run motions.
            u32 kind = math::Randi(0, 2);
            if (kind < 3) {
                u8 standFirst, standLast, runFirst, runLast;
                switch (kind) {
                case 0:
                    standFirst = 0x09;
                    standLast = 0x0e;
                    runFirst = 0x0f;
                    runLast = 0x11;
                    break;
                case 1:
                    standFirst = 0x12;
                    standLast = 0x17;
                    runFirst = 0x18;
                    runLast = 0x1a;
                    break;
                case 2:
                    standFirst = 0x1b;
                    standLast = 0x22;
                    runFirst = 0x23;
                    runLast = 0x25;
                    break;
                }
                Soldier& soldier = g_Soldiers[i];
                soldier.m_StandFirst = standFirst;
                soldier.m_StandLast = standLast;
                soldier.m_RunFirst = runFirst;
                soldier.m_RunLast = runLast;
            }
            Soldier& soldier = g_Soldiers[i];
            soldier.m_Rate = 0.0f - math::Randf(0.35f);
            soldier.m_Mode = SOLDIER_IDLE;
        }
        // The soldiers left out of the line-up.
        switch (i) {
        case 6:
        case 60:
        case 70:
        case 80:
        case 81:
        case 90:
        case 91:
        case 106:
        case 116:
        case 130:
        case 140:
        case 150:
        case 151:
        case 156:
        case 160:
        case 161:
        case 166:
        case 170:
        case 171:
        case 172:
        case 180:
        case 181:
        case 182:
        case 190:
        case 191:
        case 192:
            npc.flags &= ~1;
            break;
        }
    }
}

// Each soldier waits out its count, then runs to its place and stands.
// 0x7100a584b0
void usu_00::updateCrowd() {
    if (wld::fld::nannpc::GetMassWork().num <= 0) {
        return;
    }
    Soldier* soldiers = g_Soldiers;
    wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < wld::fld::nannpc::GetMassWork().num; i++, table++) {
        wld::fld::nannpc::MassNpc& npc = *table;
        Soldier& soldier = soldiers[i];
        switch (soldier.m_Mode) {
        case 0:
            if (--soldier.m_Count == 0) {
                // The motion's entries; each soldier is at its own point of the motion (the square of its index).
                const u8& runFirst = soldier.m_RunFirst;
                const u8& runLast = soldier.m_RunLast;
                if (i < ZAKO_NUM) {
                    s32 first = runFirst;
                    s32 num = runLast + 1 - first;
                    npc.texId = first + static_cast<u32>(pouch::g_PouchData->vCount + i * i) % (num * 6) / 6;
                } else {
                    s32 k = i - ZAKO_NUM;
                    s32 first = runFirst;
                    s32 num = runLast + 1 - first;
                    npc.texId = first + static_cast<u32>(pouch::g_PouchData->vCount + k * k) % (num * 6) / 6;
                }
                soldier.m_Mode++;
            }
            break;
        case 1: {
            f32 fromX = soldier.m_From.get_x();
            f32 rate = soldier.m_Rate;
            f32 x = (1.0f - rate) * fromX + rate * soldier.m_To.get_x();
            f32 z = (1.0f - rate) * soldier.m_From.get_z() + rate * soldier.m_To.get_z();
            npc.pos.set_x(x);
            npc.pos.set_z(z);
            soldier.m_Count++;
            soldier.m_Rate = soldier.m_Rate + 0.03f;
            if (soldier.m_Rate >= 1.0f) {
                npc.pos.set_x(soldier.m_To.get_x());
                npc.pos.set_z(soldier.m_To.get_z());
                const u8& standFirst = soldier.m_StandFirst;
                const u8& standLast = soldier.m_StandLast;
                if (i < ZAKO_NUM) {
                    s32 first = standFirst;
                    s32 num = standLast + 1 - first;
                    npc.texId = first + static_cast<u32>(pouch::g_PouchData->vCount + i * i) % (num * 7) / 7;
                } else {
                    s32 k = i - ZAKO_NUM;
                    s32 first = standFirst;
                    s32 num = standLast + 1 - first;
                    npc.texId = first + static_cast<u32>(pouch::g_PouchData->vCount + k * k) % (num * 7) / 7;
                }
                if (i == 140 || i == 130) {
                    npc.flags |= 1;
                }
                soldier.m_Mode = SOLDIER_ARRIVED;
            }
            break;
        }
        }
    }
}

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
