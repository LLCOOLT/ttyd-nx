// The script namespace `rsh_00`.

#include <cstring>
#include <new>
#include <random>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/handle_ptr.h"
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

// The moamoas' hooks of the crowd (hidden: they are in this file in main).
HIDDEN void initMoamoa();    // 0x7100a5f7d0
HIDDEN void updateMoamoa();  // 0x7100a60220

// A moamoa of the crowd (0x40 bytes).
struct Moamoa {
    u16 m_Flags;      // MOAMOA_FLAG_*
    s16 m_Seq;        // its step, MOAMOA_SEQ_* (evt_moamoa_set_seq_all)
    f32 m_SeqTimer;   // the time of the step; cleared with the step by evt_moamoa_set_one
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Pos;  // 0x10 (evt_moamoa_set_one)
    f32 m_Phase;      // 0x20: the direction it pops out in, in radians
    bool m_AnimChanged;  // 0x24: m_Anim was changed; updateMoamoa picks the pose
    u8 pad_25;
    s16 m_Anim;       // 0x26: the index in MoamoaWork::m_Anims
    s64 m_AnimStart;  // 0x28: the field clock when the animation started
    snd::Handle m_Se;  // 0x30
};

// m_Flags of a Moamoa: it has appeared, turned to -45 degrees (evt_moamoa_set_one).
const u16 MOAMOA_FLAG_APPEARED = 1;

// m_Seq of a Moamoa.
const s16 MOAMOA_SEQ_WAIT = 0;    // hidden
const s16 MOAMOA_SEQ_DELAY = 1;   // picks a delay
const s16 MOAMOA_SEQ_PAUSE = 2;   // waits it out and picks a direction
const s16 MOAMOA_SEQ_APPEAR = 3;  // pops out of its place (40 frames)
const s16 MOAMOA_SEQ_STAY = 4;    // sits at its place

// An animation of the crowd's entries (0x30 bytes): the run of entries with one character and
// animation.
struct MoamoaAnim {
    char m_Chr[16];   // 0x00
    char m_Anim[16];  // 0x10
    u16 m_Loop;       // 0x20: 0 for a "J" animation (it does not loop)
    u8 pad_22[0x24 - 0x22];
    f32 m_Frames;     // 0x24: the last entry's frame
    s32 m_First;      // 0x28: the first entry
    s32 m_Num;        // 0x2c: the number of entries
};

// The moamoas (0x618 bytes; 0x7102610460; the crowd's hooks allocate them). Hidden: they are in
// this file in main.
struct MoamoaWork {
    u8 pad_0[0x4];
    s32 m_Count;
    Moamoa* m_Moamoas;
    s32 m_AnimNum;           // 0x10
    MoamoaAnim m_Anims[32];  // 0x14
};

extern __attribute__((visibility("hidden"))) MoamoaWork* g_MoamoaWork;

}  // namespace rsh_00

// The moamoas of the crowd (0x7100f01e58; in .data in main, so initMoamoa walks it to the null entry).
static wld::fld::nannpc::Entry s_Entries[] = {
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
// 0x7100a5f520
static void evt_moamoa_set_one(s32 no, math::Vec3& pos) {
    rsh_00::Moamoa* moamoas = rsh_00::g_MoamoaWork->m_Moamoas;
    rsh_00::Moamoa* moamoa = &moamoas[no];
    wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[no];
    moamoa->m_Seq = 3;
    moamoa->m_Pos = math::Vec3(pos);
    moamoa->m_SeqTimer = 0;
    moamoa->m_Phase = 0;
    snd::se::PlayPos("", "SE_EVT_rsh_MOA_Appear1",
                     snd::fnd::Vec3(moamoas->m_Pos.get_x(), moamoas->m_Pos.get_y(),
                                    moamoas->m_Pos.get_z()),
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

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

// Gives `moamoa` the animation `anim` of `chr`, restarting it if it changes.
static inline void SetMoamoaAnim(rsh_00::Moamoa* moamoa, const char* chr, const char* anim) {
    rsh_00::MoamoaWork* work = rsh_00::g_MoamoaWork;
    rsh_00::MoamoaAnim* a = work->m_Anims;
    for (s32 i = 0; i < work->m_AnimNum; i++, a++) {
        if (std::strcmp(a->m_Chr, chr) == 0 && std::strcmp(a->m_Anim, anim) == 0) {
            if (moamoa->m_Anim != i) {
                moamoa->m_Anim = i;
                moamoa->m_AnimChanged = true;
                moamoa->m_AnimStart = pouch::g_PouchData->fieldTime;
            }
            return;
        }
    }
}

// Hides crowd NPC `npc` under the map and sets moamoa `moamoa` waiting with its animation.
static inline void ResetMoamoa(wld::fld::nannpc::MassNpc* npc, rsh_00::Moamoa* moamoa) {
    npc->mtx = math::Mtx43::Identity();
    npc->flags |= 5;
    npc->setRotate = true;
    moamoa->m_Flags = 0;
    moamoa->m_Seq = rsh_00::MOAMOA_SEQ_WAIT;
    moamoa->m_AnimChanged = true;
    SetMoamoaAnim(moamoa, "モアモア", "N_WaitC1");
}

// Runs `f` with two name buffers: a character's and an animation's. Main keeps the buffers above
// the crowd's places in the frame (an inlined callee's locals come first), the character's sharing
// its slot with RandRange's distribution; inside `f` they are plain pointers, so the loop reloads
// the animation's first char as main does.
template <typename F>
static inline void WithAnimNames(F f) {
    char chr[32];
    char anim[32];
    f(chr, anim);
}

// Sets up the moamoas: groups of 80 in blocks at the map's places (the first 35 of each in a
// 7-wide grid), and on rsh_00 the rest on the slope past x 37.5, already turned.
// 0x7100a5f7d0
void rsh_00::initMoamoa() {
    math::Vec3 bases[4] = {};
    s32 groups;
    bool hasGroups = true;
    const char* map = pouch::g_PouchData->mapName.c_str();
    if (std::strncmp(map, "rsh_00", 6) == 0) {
        bases[0] = math::Vec3(-0.5f, 2.0f, -16.5f);
        bases[1] = math::Vec3(13.0f, 2.0f, -16.5f);
        groups = 2;
    } else if (std::strncmp(map, "rsh_01", 6) == 0) {
        bases[0] = math::Vec3(4.54f, 2.0f, -19.0f);
        bases[1] = math::Vec3(31.37f, 2.0f, -19.0f);
        groups = 2;
    } else if (std::strncmp(map, "rsh_02", 6) == 0) {
        bases[0] = math::Vec3(9.54f, 2.0f, -19.0f);
        bases[1] = math::Vec3(26.58f, 2.0f, -19.0f);
        bases[2] = math::Vec3(53.35f, 2.0f, -19.0f);
        groups = 3;
    } else if (std::strncmp(map, "rsh_03", 6) == 0) {
        bases[0] = math::Vec3(-86.5f, 2.0f, -17.0f);
        bases[1] = math::Vec3(-69.5f, 2.0f, -17.0f);
        bases[2] = math::Vec3(-30.67f, 2.0f, -17.0f);
        bases[3] = math::Vec3(-13.67f, 2.0f, -17.0f);
        groups = 4;
    } else if (std::strncmp(map, "rsh_04", 6) == 0) {
        bases[0] = math::Vec3(-60.71f, 2.0f, -19.0f);
        bases[1] = math::Vec3(-43.42f, 2.0f, -19.0f);
        bases[2] = math::Vec3(-16.65f, 2.0f, -19.0f);
        groups = 3;
    } else {
        hasGroups = false;
        groups = 0;
    }

    MoamoaWork* work0 = static_cast<MoamoaWork*>(g_ScriptAllocator.Allocate(sizeof(MoamoaWork), 0x20));
    g_MoamoaWork = work0;
    std::memset(work0, 0, sizeof(MoamoaWork));
    work0->m_Count = wld::fld::nannpc::GetMassWork().num;
    void* moamoas = g_ScriptAllocator.Allocate(work0->m_Count * sizeof(Moamoa), 0x20);
    MoamoaWork* work = g_MoamoaWork;
    work->m_Moamoas = static_cast<Moamoa*>(moamoas);
    for (s32 i = 0; i < work->m_Count; i++) {
        // FAKE: main's loop stores the handle's index before its serial; Handle() stores the
        // serial first (the FakeTag constructor and Invalidate give the same empty handle).
        snd::Handle* se = new (&work->m_Moamoas[i].m_Se) snd::Handle(snd::Handle::FakeTag());
        se->Invalidate();
    }

    // The animations: one per run of entries with the same character and animation.
    WithAnimNames([work](char* chr, char* anim) {
        chr[0] = '\0';
        anim[0] = '\0';
        work->m_AnimNum = -1;
        s32 first;
        s32 n = 0;
        const wld::fld::nannpc::Entry* entry = s_Entries;
        do {
            if (std::strcmp(entry->chr, chr) != 0) {
                std::strcpy(chr, entry->chr);
                anim[0] = '\0';
            }
            if (std::strcmp(entry->anime, anim) != 0) {
                first = n;
                std::strcpy(anim, entry->anime);
                work->m_AnimNum++;
            }
            std::strcpy(work->m_Anims[work->m_AnimNum].m_Chr, chr);
            std::strcpy(work->m_Anims[work->m_AnimNum].m_Anim, anim);
            work->m_Anims[work->m_AnimNum].m_First = first;
            work->m_Anims[work->m_AnimNum].m_Num = n + 1 - first;
            work->m_Anims[work->m_AnimNum].m_Frames = entry->frame;
            work->m_Anims[work->m_AnimNum].m_Loop = 1;
            work->m_Anims[work->m_AnimNum].m_Loop = anim[0] != 'J';
            entry++;
            n++;
        } while (entry->chr != nullptr);
        work->m_AnimNum++;
    });

    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    Moamoa* moamoa = work->m_Moamoas;
    if (hasGroups) {
        s32 g = 0;
        do {
            for (u32 k = 0; k < 80; k++, npc++, moamoa++) {
                ResetMoamoa(npc, moamoa);
                math::Vec3 base = bases[g];
                f32 x, y;
                if (k < 35) {
                    x = base.get_x() + (k % 7) * 1.75f;
                    y = base.get_y() + (k / 7) * 1.75f;
                } else {
                    x = base.get_x() + RandRange(0.0f, 12.25f);
                    y = base.get_y() + RandRange(0.0f, 8.0f);
                }
                f32 z = base.get_z() + RandRange(-2.0f, 0.0f);
                moamoa->m_Pos = math::Vec3(x, y, z);
                npc->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
        } while (++g < groups);
    }

    // rsh_00: the rest sit on the slope.
    if (std::strncmp(pouch::g_PouchData->mapName.c_str(), "rsh_00", 6) == 0) {
        for (s32 i = groups * 80; i < g_MoamoaWork->m_Count - groups * 80; i++, moamoa++, npc++) {
            ResetMoamoa(npc, moamoa);
            if (std::strncmp(pouch::g_PouchData->mapName.c_str(), "rsh_00", 6) == 0) {
                u32 j = i - groups * 80;
                f32 x, y;
                if (j < 91) {
                    x = (j % 13) * 1.75f * 0.75f + 38.5f;
                    y = (j / 13) * 1.75f + 1.5f;
                } else {
                    x = RandRange(37.5f, 55.0f);
                    y = RandRange(2.0f, 10.0f);
                }
                f32 r = RandRange(0.0f, 2.0f);
                f32 z = (((x - 37.5f) * 0.8f - 6.0f) - r) - 10.0f;
                npc->angle = -45.0f;
                moamoa->m_Flags |= MOAMOA_FLAG_APPEARED;
                moamoa->m_Pos = math::Vec3(x, y, z);
            }
            npc->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
    }
}

// Moves the moamoas through their steps (a delay, a pause, a pop out of their place over 40
// frames), then picks each changed animation's pose.
// 0x7100a60220
void rsh_00::updateMoamoa() {
    MoamoaWork* work = g_MoamoaWork;
    if (work->m_Count <= 0) {
        return;
    }
    // The counter is declared first: its loop phi then comes first, and LSR keeps `i` itself as the
    // induction variable (main's `sub w8, w24, #9` in the delay step) rather than `i - 9`.
    s32 i = 0;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    Moamoa* moamoa = work->m_Moamoas;
    for (; i < g_MoamoaWork->m_Count; i++, moamoa++, npc++) {
        switch (moamoa->m_Seq) {
        case MOAMOA_SEQ_DELAY: {
            s32 delay;
            if (static_cast<u32>(i - 9) < 41) {
                std::uniform_int_distribution<s32> dist(0, 19);
                delay = dist(math::g_RandomEngine);
            } else {
                std::uniform_int_distribution<s32> dist(0, 29);
                delay = dist(math::g_RandomEngine) + 20;
            }
            moamoa->m_SeqTimer = delay;
            moamoa->m_Seq++;
            break;
        }
        case MOAMOA_SEQ_PAUSE:
            if (moamoa->m_SeqTimer <= 0.0f) {
                moamoa->m_Seq++;
                moamoa->m_Phase = RandRange(0.0f, 6.283184f);
            }
            moamoa->m_SeqTimer -= pouch::g_PouchData->fieldTimeStep;
            break;
        case MOAMOA_SEQ_APPEAR: {
            if (moamoa->m_SeqTimer < 40.0f) {
                moamoa->m_SeqTimer += pouch::g_PouchData->fieldTimeStep;
                if (moamoa->m_Se.isValid()) {
                    snd::se::SetPos(moamoa->m_Se, snd::fnd::Vec3(moamoa->m_Pos.get_x(), moamoa->m_Pos.get_y(), moamoa->m_Pos.get_z()));
                }
                // Main reads the flags before the IntplValue call (`ldurh w23` kept across it): the
                // call is written in each branch and hoisted above the test. The position is written
                // one component at a time (a lane insert per component), and the sine and cosine come
                // from math::SinRad/CosRad, inlined only at the link (their reductions keep
                // `radian * Float1Divided2Pi`, as main's `fmul s4, s1, s9`).
                if (moamoa->m_Flags & MOAMOA_FLAG_APPEARED) {
                    f32 dist = IntplValue(5.0f, 0.0f, 2, static_cast<s32>(moamoa->m_SeqTimer), 40, false);
                    npc->pos.set_x(moamoa->m_Pos.get_x());
                    npc->pos.set_y(moamoa->m_Pos.get_y() - dist * math::CosRad(moamoa->m_Phase));
                    npc->pos.set_z(moamoa->m_Pos.get_z());
                } else {
                    f32 dist = IntplValue(5.0f, 0.0f, 2, static_cast<s32>(moamoa->m_SeqTimer), 40, false);
                    npc->pos.set_x(moamoa->m_Pos.get_x() + dist * math::SinRad(moamoa->m_Phase));
                    npc->pos.set_y(moamoa->m_Pos.get_y() - dist * math::CosRad(moamoa->m_Phase));
                    npc->pos.set_z(moamoa->m_Pos.get_z());
                }
            } else {
                moamoa->m_Seq++;
            }
            break;
        }
        case MOAMOA_SEQ_STAY:
            npc->pos = moamoa->m_Pos;
            break;
        }
    }

    // Fresh variables, the moamoa first: main steps the moamoa before the NPC in this loop's latch.
    Moamoa* animMoamoa = g_MoamoaWork->m_Moamoas;
    wld::fld::nannpc::MassNpc* animNpc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < g_MoamoaWork->m_Count; i++, animMoamoa++, animNpc++) {
        Moamoa* moamoa = animMoamoa;
        wld::fld::nannpc::MassNpc* npc = animNpc;
        if (!moamoa->m_AnimChanged) {
            continue;
        }
        moamoa->m_AnimChanged = false;
        MoamoaAnim* anim = &g_MoamoaWork->m_Anims[moamoa->m_Anim];
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - moamoa->m_AnimStart)};
        s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (static_cast<u32>(msec) * 60.0f / 1000.0f / anim->m_Frames >= 1.0f && anim->m_Loop != 0) {
            moamoa->m_AnimStart = pouch::g_PouchData->fieldTime;
        }
        if (moamoa->m_Anim == 0) {
            // Main passes m_Num - 1 as the upper bound (`sub w8, w8, #1`), not m_First + m_Num - 1.
            std::uniform_int_distribution<s32> dist(anim->m_First, anim->m_Num - 1);
            npc->texId = dist(math::g_RandomEngine);
        }
    }
}

// The script API of namespace `rsh_00`.
static as::RegisterGlobalFunction s_ExtEntry("rsh_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_evt_moamoa_set_one("rsh_00", asFUNCTION(evt_moamoa_set_one), "void evt_moamoa_set_one(int no, math::Vec3& pos)");
static as::RegisterGlobalFunction s_evt_moamoa_set_seq_all("rsh_00", asFUNCTION(evt_moamoa_set_seq_all), "void evt_moamoa_set_seq_all(int seq)");
