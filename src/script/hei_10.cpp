// The script namespace `hei_10`.

#include <cmath>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/angle.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace hei_10 {

// The chorobons' hooks of the crowd.
void prepareChorobons();  // 0x7100a504b0
void updateChorobons();   // 0x7100a50900

// One chorobon of the crowd (0x40 bytes). Only what the natives use is mapped.
struct Chorobon {
    u16 m_Unk0;   // 0x0
    s16 m_State;  // 1: run away (evt_chorobon_escape); 99: gone (evt_chorobon_wait); 100: jumping
    u16 m_Timer;  // 0x4
    u8 pad_6[0x10 - 0x6];
    math::Vec3 m_Target;  // 0x10: where a jump goes
    f32 m_SpeedY;         // 0x20
    s16 m_JumpTimer;      // 0x24
    u8 pad_26[2];
    f32 m_Speed;          // 0x28
    f32 m_Gravity;        // 0x2c
    u16 m_Escaping;       // 0x30: set with the state by evt_chorobon_escape
    u8 pad_32[0x40 - 0x32];
};
static_assert(sizeof(Chorobon) == 0x40, "Chorobon layout");

// The chorobons (0x710260d000; the hooks allocate it).
struct ChorobonWork {
    u8 pad_0[0x4];
    s32 m_Count;
    Chorobon* m_Chorobons;
};

// Defined here, as in main; not static, so the compiler leaves it alone before the link.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) ChorobonWork* g_ChorobonWork = nullptr;  // 0x710260d000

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
// 0x7100a504b0
void hei_10::prepareChorobons() {
    ChorobonWork* work = static_cast<ChorobonWork*>(g_ScriptAllocator.Allocate(sizeof(ChorobonWork), 0x20));
    g_ChorobonWork = work;
    std::memset(work, 0, sizeof(ChorobonWork));
    work->m_Count = wld::fld::nannpc::GetMassWork().num;
    void* buf = g_ScriptAllocator.Allocate(work->m_Count * sizeof(Chorobon), 0x20);
    ChorobonWork* work2 = g_ChorobonWork;
    work2->m_Chorobons = static_cast<Chorobon*>(buf);
    std::memset(work2->m_Chorobons, 0, work2->m_Count * sizeof(Chorobon));
    if (work2->m_Count <= 0) {
        return;
    }
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    Chorobon* chorobon = work2->m_Chorobons;
    s32 i = 0;
    do {
        npc->flags |= 7;
        npc->mtx = math::Mtx43::Identity();
        npc->pos.set_x(math::Randf(-230.0f, 230.0f) * 0.1f);
        npc->pos.set_y(s_BasePos.get_y() - 1.5f);
        npc->pos.set_z(math::Randf(-100.0f, 100.0f) * 0.1f);
        chorobon->m_Unk0 = 0;
        chorobon->m_State = 0;
        chorobon->m_Timer = 0;
        i++;
        npc++;
        chorobon++;
    } while (i < g_ChorobonWork->m_Count);
}

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    s32 r = std::uniform_int_distribution<s32>(0, 0x7ffe)(math::g_RandomEngine);
    return (static_cast<f32>(r) / 32767.0f) * (max - min) + min;
}

// Starts the jump of `chorobon` (shown by `npc`) to (x, y, z) at `speed` with `gravity`; it goes on
// to state `next` once landed.
static inline void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc,
                             hei_10::Chorobon* chorobon, u16 next) {
    chorobon->m_Target = math::Vec3(x, y, z);
    chorobon->m_Speed = speed;
    chorobon->m_Gravity = gravity;
    f32 dx = x - npc->pos.get_x();
    f32 dy = y - npc->pos.get_y();
    f32 dz = z - npc->pos.get_z();
    f32 distance = std::sqrt(dx * dx + dz * dz);
    chorobon->m_JumpTimer = static_cast<s16>(distance / chorobon->m_Speed);
    chorobon->m_SpeedY = chorobon->m_Gravity * chorobon->m_JumpTimer * 0.5f + dy / chorobon->m_JumpTimer;
    chorobon->m_Escaping = next;
    chorobon->m_State = 100;
}

// The chorobons hop about (state 0, kept on the field) until the script lets them run away from
// Mario (state 1); 80 from him they are gone (99). State 100 is the jump of either.
// 0x7100a50900
void hei_10::updateChorobons() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (g_ChorobonWork->m_Count <= 0) {
        return;
    }
    wld::fld::nannpc::MassWork& mass = wld::fld::nannpc::GetMassWork();
    Chorobon* chorobon = g_ChorobonWork->m_Chorobons;
    wld::fld::nannpc::MassNpc* npc = mass.table.get();
    s32 i = 0;
    do {
        switch (chorobon->m_State) {
        case 0: {
            f32 angle = RandRange(0.0f, 360.0f);
            f32 dist = RandRange(4.0f, 7.0f) * 0.1f;
            math::Vec3 from = npc->pos;
            f32 x = from.get_x() + dist * math::SinRad(angle * math::PI / 180.0f);
            f32 y = from.get_y();
            f32 z = from.get_z() - dist * math::CosRad(angle * math::PI / 180.0f);
            f32 speed = RandRange(0.3f, 0.5f) * 0.1f;
            f32 gravity = RandRange(0.5f, 0.8f) * 0.1f;
            StartJump(x, y, z, speed, gravity, npc, chorobon, chorobon->m_State);
            break;
        }
        case 100: {
            npc->pos.set_y(npc->pos.get_y() + chorobon->m_SpeedY);
            chorobon->m_SpeedY -= chorobon->m_Gravity;
            f32 angle = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), chorobon->m_Target.get_x(),
                                      chorobon->m_Target.get_z());
            npc->pos.set_x(npc->pos.get_x() + chorobon->m_Speed * math::SinRad(angle * math::PI / 180.0f));
            npc->pos.set_z(npc->pos.get_z() - chorobon->m_Speed * math::CosRad(angle * math::PI / 180.0f));
            if (--chorobon->m_JumpTimer < 0) {
                npc->pos = chorobon->m_Target;
                chorobon->m_State = chorobon->m_Escaping;
            }
            break;
        }
        case 1: {
            math::Vec3 marioPos = mario->m_Position;
            f32 dx = npc->pos.get_x() - marioPos.get_x();
            f32 dz = npc->pos.get_z() - marioPos.get_z();
            if (std::sqrt(dx * dx + dz * dz) < 80.0f) {
                f32 dir = wld::AngleABf(mario->m_Position.get_x(), mario->m_Position.get_z(),
                                        npc->pos.get_x(), npc->pos.get_z());
                f32 angle = dir + RandRange(-45.0f, 45.0f);
                f32 dist = RandRange(15.0f, 20.0f) * 0.1f;
                math::Vec3 from = npc->pos;
                f32 x = from.get_x() + dist * math::SinRad(angle * math::PI / 180.0f);
                f32 y = from.get_y();
                f32 z = from.get_z() - dist * math::CosRad(angle * math::PI / 180.0f);
                f32 speed = RandRange(1.0f, 1.2f) * 2.0f * 0.1f;
                f32 gravity = RandRange(0.8f, 0.8f) * 0.1f;
                StartJump(x, y, z, speed, gravity, npc, chorobon, chorobon->m_State);
                std::uniform_int_distribution<s32>(0, 0xfffe)(math::g_RandomEngine);
            } else {
                chorobon->m_State = 99;
            }
            break;
        }
        }
        if (chorobon->m_State == 0) {
            if (npc->pos.get_x() > 23.0f) {
                npc->pos.set_x(23.0f);
            } else if (npc->pos.get_x() < -23.0f) {
                npc->pos.set_x(-23.0f);
            }
            if (npc->pos.get_z() > 10.0f) {
                npc->pos.set_z(10.0f);
            } else if (npc->pos.get_z() < -10.0f) {
                npc->pos.set_z(-10.0f);
            }
        }
        u32 vCount = static_cast<u32>(pouch::g_PouchData->vCount);
        if ((vCount & 1) != 0) {
            npc->texId = static_cast<s32>((vCount + static_cast<u32>(i)) % 20);
        }
        i++;
        chorobon++;
        npc++;
    } while (i < g_ChorobonWork->m_Count);
}

// The script API of namespace `hei_10`.
static as::RegisterGlobalFunction s_evt_ext_entry("hei_10", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num)");
static as::RegisterGlobalFunction s_evt_chorobon_escape("hei_10", asFUNCTION(evt_chorobon_escape), "void evt_chorobon_escape()");
static as::RegisterGlobalFunction s_evt_chorobon_wait("hei_10", asFUNCTION(evt_chorobon_wait), "void evt_chorobon_wait()");
