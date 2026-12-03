// The script namespace `rsh_06`.

#include <cstring>
#include <random>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace rsh_06_native {
}  // namespace rsh_06_native

using namespace rsh_06_native;

namespace rsh_06 {

// A part of Moamoa (0x90 bytes): one moamoa of the swarm, or a passenger once it is shown as
// its kind.
struct MoamoaPart {
    u16 m_Flags;  // MOAMOA_PART_FLAG_*
    u16 m_State;  // its step; MoamoaBlow sets 0x49
    f32 m_StateTimer;  // 0x04: the time of the step
    u8 pad_8[0x54 - 0x8];
    u16 m_ReturnState;  // 0x54: the step it goes back to (MoamoaFusion sets 0xe)
    u8 pad_56[0x60 - 0x56];
    math::Vec3 m_Offset;  // 0x60: its place beside its bone of the base
    f32 m_WallY;          // 0x70: its height on the wall (the parts from 350 to 700)
    bool m_AnimChanged;   // 0x74: m_Anim was changed
    u8 pad_75;
    s16 m_Anim;           // 0x76: the index in Moamoa::m_Anims
    s64 m_AnimStart;      // 0x78: the field clock when the animation started
    u16 m_Bone;           // 0x80: the bone pair of the base it follows (an index of Moamoa::m_Bones)
    s16 m_BoneSlot;       // 0x82: its place among the parts of that bone
    u8 pad_84[0x88 - 0x84];
    u8 m_Kind;            // 0x88: the index in s_Kinds once MOAMOA_PART_FLAG_KIND is set
    u8 pad_89[0x90 - 0x89];
};

// m_Flags of a MoamoaPart.
const u16 MOAMOA_PART_FLAG_WALL = 0x40;    // on the wall (the parts from 350 to 700)
const u16 MOAMOA_PART_FLAG_FUSE = 0x100;   // fusing into the boss (MoamoaFusion)
const u16 MOAMOA_PART_FLAG_FUSED = 0x200;  // has fused (MoamoaFusion waits for it)
const u16 MOAMOA_PART_FLAG_HOLD = 0x400;   // held in the boss; cleared when it is blown away (MoamoaBlow)
const u16 MOAMOA_PART_FLAG_KIND = 0x800;   // drawn as m_Kind (SetMoamoaKind)
const u16 MOAMOA_PART_FLAG_SPARE = 0x1000;  // the parts past 700

// m_State of a MoamoaPart.
const u16 MOAMOA_PART_STATE_FUSE = 0xe;
const u16 MOAMOA_PART_STATE_FUSED = 0x47;
const u16 MOAMOA_PART_STATE_BLOWN = 0x49;

// An animation of the crowd's entries (0x60 bytes): the run of entries with one character and
// animation.
struct MoamoaAnim {
    char m_Chr[64];   // 0x00
    char m_Anim[16];  // 0x40
    u16 m_Loop;       // 0x50: 0 for a "J" animation (it does not loop)
    u8 pad_52[0x54 - 0x52];
    f32 m_Frames;     // 0x54: the last entry's frame
    s32 m_First;      // 0x58: the first entry
    s32 m_Num;        // 0x5c: the number of entries
};

// The two bones of the base a run of parts is spread between.
struct MoamoaBone {
    s16 m_From;
    s16 m_To;
};

// Moamoa (the boss; 0xf90 bytes). Only what the natives use is mapped.
struct Moamoa {
    u16 m_Flags;  // MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartCount;
    MoamoaPart* m_Parts;  // 0x90 bytes each
    math::Vec3 m_BasePos;   // 0x10: (201, 7.81, 2)
    math::Vec3 m_StampPos;  // 0x20: where the stamp is
    s32 m_AnimNum;          // 0x30
    MoamoaAnim m_Anims[27];  // 0x34
    u8 pad_a54[0xc3c - 0xa54];
    f32 m_Scale;             // 0xc3c: 1 after the set-up
    u8 pad_c40[0xc80 - 0xc40];
    s16 m_BoneCounts[61];    // 0xc80: the parts of each bone pair
    u8 pad_cfa[0xd80 - 0xcfa];
    MoamoaBone m_Bones[61];  // 0xd80: the base's bones by the names at 0x7100f0e480
    u8 pad_e74[0xf84 - 0xe74];
    s32 m_FrameHits;         // 0xf84: the parts the shell hit this frame
    s32 m_LeaveTime;         // 0xf88: cleared by the set-up and the frame
    u8 pad_f8c[0xf90 - 0xf8c];
};

// 0x7102610990. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_06

namespace rsh_06 {

// The crowd's hooks (hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a68550
HIDDEN void updateCrowd();   // 0x7100a697a0

}  // namespace rsh_06

// The crowd (0x7100f022b0).
static const wld::fld::nannpc::Entry s_CrowdEntries[] = {
    {"モアモア", "N_WaitA1", 0.0f},
    {"モアモア", "N_WaitA1", 2.0f},
    {"モアモア", "N_WaitA1", 4.0f},
    {"モアモア", "N_WaitA1", 6.0f},
    {"モアモア", "N_WaitA1", 8.0f},
    {"モアモア", "N_WaitA1", 10.0f},
    {"モアモア", "N_WaitA1", 12.0f},
    {"モアモア", "N_WaitA1", 14.0f},
    {"モアモア", "N_WaitA1", 16.0f},
    {"モアモア", "N_WaitA1", 18.0f},
    {"モアモア", "N_WaitA1", 20.0f},
    {"モアモア", "N_WaitA1", 22.0f},
    {"モアモア", "N_WaitA1", 24.0f},
    {"モアモア", "N_WaitA1", 26.0f},
    {"モアモア", "N_WaitA1", 28.0f},
    {"モアモア", "N_WaitA1", 30.0f},
    {"モアモア", "N_WaitA1", 32.0f},
    {"モアモア", "N_WaitA1", 34.0f},
    {"モアモア", "N_WaitA1", 36.0f},
    {"モアモア", "N_WaitA1", 38.0f},
    {"モアモア", "N_DamageA1", 0.0f},
    {"モアモア", "N_DamageA1", 2.0f},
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
    {"グルメキノピオ", "N_PanicA1", 0.0f},
    {"グルメキノピオ", "N_PanicA1", 4.0f},
    {"グルメキノピオ", "N_PanicA1", 8.0f},
    {"コック", "N_SurpriseA1", 0.0f},
    {"コック", "N_SurpriseA1", 4.0f},
    {"コック", "N_SurpriseA1", 8.0f},
    {"ポワン探偵", "N_SurpriseA1", 0.0f},
    {"ポワン探偵", "N_SurpriseA1", 4.0f},
    {"ポワン探偵", "N_SurpriseA1", 8.0f},
    {"サラリーマン", "N_TalkB1", 0.0f},
    {"サラリーマン", "N_TalkB1", 4.0f},
    {"サラリーマン", "N_TalkB1", 8.0f},
    {"マダム", "N_PanicA1", 0.0f},
    {"マダム", "N_PanicA1", 4.0f},
    {"マダム", "N_PanicA1", 8.0f},
    {"ナリキンパパ", "N_RunB1", 0.0f},
    {"ナリキンパパ", "N_RunB1", 4.0f},
    {"ナリキンパパ", "N_RunB1", 8.0f},
    {"ナリキンママ", "N_RunB1", 0.0f},
    {"ナリキンママ", "N_RunB1", 4.0f},
    {"ナリキンママ", "N_RunB1", 8.0f},
    {"コナリキン", "N_RunC1", 0.0f},
    {"コナリキン", "N_RunC1", 4.0f},
    {"コナリキン", "N_RunC1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(800, s_CrowdEntries, rsh_06::prepareCrowd, rsh_06::updateCrowd, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    if (f) {
        moamoa->m_Flags |= flag;
    } else {
        moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

// Blows every part of Moamoa away.
// 0x7100a68390
static void MoamoaBlow() {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    rsh_06::MoamoaPart* parts = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++) {
        parts[i].m_State = rsh_06::MOAMOA_PART_STATE_BLOWN;
        parts[i].m_Flags &= ~rsh_06::MOAMOA_PART_FLAG_HOLD;
    }
    as::Context::current()->done();
}

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return rsh_06::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d506d8
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d506dc
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d506e0
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d506e4

// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(190.0f, -14.0f, 2.0f);

// Turns every crowd NPC of the boss back to the front.
// 0x7100a676a0
static void MoamoaRYReset() {
    for (s32 i = 0; i < rsh_06::g_Moamoa->m_PartCount; i++) {
        wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[i];
        npc->ry = 0.0f;
        npc->reqRy = 0.0f;
    }
    as::Context::current()->done();
}

// What a part looks like once MOAMOA_PART_FLAG_KIND is set: the character and its animation, by
// MoamoaPart::m_Kind (0x7100f028f8): the moamoa, then the passengers it swallowed.
struct MoamoaKind {
    const char* chr;
    const char* anime;
};
static const MoamoaKind s_Kinds[] = {
    {"モアモア", "N_WaitA1"},
    {"モアモア", "N_DamageA1"},
    {"モアモア", "N_WaitC1"},
    {"グルメキノピオ", "N_PanicA1"},
    {"コック", "N_SurpriseA1"},
    {"ポワン探偵", "N_SurpriseA1"},
    {"サラリーマン", "N_TalkB1"},
    {"マダム", "N_PanicA1"},
    {"ナリキンパパ", "N_RunB1"},
    {"ナリキンママ", "N_RunB1"},
    {"コナリキン", "N_RunC1"},
};

// The kind a part's own animations are named after.
static const u8 MOAMOA_KIND_WAIT_B = 11;

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

// A random number from `min` to `max`, from the engine's raw output.
static inline f32 RandReal(f32 min, f32 max) {
    std::uniform_real_distribution<f32> dist(min, max);
    return dist(math::g_RandomEngine);
}

// Gives `part` the animation `anim` of `chr`, restarting it if it changes.
static inline void SetPartAnim(rsh_06::MoamoaPart* part, const char* chr, const char* anim) {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    for (s32 i = 0; i < moamoa->m_AnimNum; i++) {
        if (std::strcmp(moamoa->m_Anims[i].m_Chr, chr) == 0 && std::strcmp(moamoa->m_Anims[i].m_Anim, anim) == 0) {
            if (part->m_Anim != i) {
                part->m_Anim = i;
                part->m_AnimChanged = true;
                part->m_AnimStart = pouch::g_PouchData->fieldTime;
            }
            return;
        }
    }
}

// The animation `anim` ("N_WaitA1", "N_WaitC1"), as its kind's once MOAMOA_PART_FLAG_KIND is set.
static inline void SetPartKindAnim(rsh_06::MoamoaPart* part, const char* anim) {
    const char* chr = "モアモア";
    if (part->m_Flags & rsh_06::MOAMOA_PART_FLAG_KIND) {
        const char* kindAnim = part->m_Kind > 2 ? s_Kinds[part->m_Kind].anime : anim;
        chr = s_Kinds[part->m_Kind].chr;
        anim = part->m_Kind == MOAMOA_KIND_WAIT_B ? "N_WaitB1" : kindAnim;
    }
    SetPartAnim(part, chr, anim);
}

// Turns every part's crowd NPC -45 degrees about y, holds the parts in the boss and sets them
// fused with their waiting animation.
static inline void FuseParts() {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    math::Mtx43 rot;
    rot.SetRotateAxis('y', -45.0f);
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++, npc++) {
        npc->flags |= 4;
        part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_HOLD;
        npc->mtx = npc->mtx * rot;
        part->m_State = rsh_06::MOAMOA_PART_STATE_FUSED;
        SetPartKindAnim(part, "N_WaitA1");
        moamoa = rsh_06::g_Moamoa;
    }
}

// Gathers the parts into the boss: on the first call each part starts fusing (the first 100 in
// order, the rest staggered after them); the native waits until every part has fused, then
// holds them turned in the boss.
// 0x7100a677b0
static void MoamoaFusion() {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    if (as::Context::current()->isFirstCall()) {
        rsh_06::MoamoaPart* part = moamoa->m_Parts;
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
        for (u32 i = 0; static_cast<s32>(i) < moamoa->m_PartCount; i++, part++, npc++) {
            npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
            part->m_ReturnState = rsh_06::MOAMOA_PART_STATE_FUSE;
            part->m_State = rsh_06::MOAMOA_PART_STATE_FUSE;
            u32 delay = i < 100 ? i % 100 : 100 + i % 60;
            part->m_StateTimer = static_cast<s32>(delay);
            part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_FUSE;
        }
    }
    for (s32 i = 0; i < moamoa->m_PartCount; i++) {
        if (!(moamoa->m_Parts[i].m_Flags & rsh_06::MOAMOA_PART_FLAG_FUSED)) {
            as::Context::current()->wait();
            return;
        }
    }
    FuseParts();
    as::Context::current()->done();
}

// The same at once: every part starts fusing with no delay.
// 0x7100a67be0
static void MoamoaFusionSkip() {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    if (as::Context::current()->isFirstCall()) {
        rsh_06::MoamoaPart* part = moamoa->m_Parts;
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
        for (s32 i = 0; i < moamoa->m_PartCount; i++, part++, npc++) {
            npc->pos.set_x(moamoa->m_BasePos.get_x());
            npc->pos.set_y(moamoa->m_BasePos.get_y());
            npc->pos.set_z(moamoa->m_BasePos.get_z());
            npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
            part->m_ReturnState = rsh_06::MOAMOA_PART_STATE_FUSE;
            part->m_State = rsh_06::MOAMOA_PART_STATE_FUSE;
            part->m_StateTimer = 1.0f;
            part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_FUSE;
        }
    }
    for (s32 i = 0; i < moamoa->m_PartCount; i++) {
        if (!(moamoa->m_Parts[i].m_Flags & rsh_06::MOAMOA_PART_FLAG_FUSED)) {
            as::Context::current()->wait();
            return;
        }
    }
    FuseParts();
    as::Context::current()->done();
}

// Shows the parts as their kinds (`onoff`): with `mode` 0 only the moamoa kind is switched on
// (the passengers keep their flag), otherwise every part; off turns every part back into a
// waiting moamoa.
// 0x7100a67ff0
static void SetMoamoaKind(bool onoff, u32 mode) {
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        if (!onoff) {
            part->m_Flags &= ~rsh_06::MOAMOA_PART_FLAG_KIND;
            SetPartAnim(part, "モアモア", "N_WaitA1");
        } else if (mode == 0) {
            if (part->m_Kind == 0) {
                part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_KIND;
            }
            SetPartKindAnim(part, "N_WaitA1");
        } else {
            part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_KIND;
            SetPartKindAnim(part, "N_WaitA1");
        }
    }
    as::Context::current()->done();
}

// Sets up the swarm: the animations of the entries, then each part: the first 350 on the floor
// at x 130 to 250, the next 350 on the wall (the first 210 of them in rows of 7), the rest
// spare; then the bones of the base they follow and the kind each part shows.
// 0x7100a68550
void rsh_06::prepareCrowd() {
    g_Moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    std::memset(g_Moamoa, 0, sizeof(Moamoa));
    Moamoa* moamoa = g_Moamoa;
    moamoa->m_StampPos = math::Vec3(0.0f, 0.0f, 0.0f);
    moamoa->m_BasePos = math::Vec3(201.0f, 7.81f, 2.0f);
    moamoa->m_PartCount = wld::fld::nannpc::GetMassWork().num;
    moamoa->m_Parts = static_cast<MoamoaPart*>(g_ScriptAllocator.Allocate(moamoa->m_PartCount * sizeof(MoamoaPart), 0x20));
    std::memset(moamoa->m_Parts, 0, moamoa->m_PartCount * sizeof(MoamoaPart));
    moamoa->m_Scale = 1.0f;

    // The animations: one per run of entries with the same character and animation.
    char chr[32];
    char anim[32];
    chr[0] = '\0';
    anim[0] = '\0';
    moamoa->m_AnimNum = -1;
    s32 first = 0;
    s32 n = 1;
    for (const wld::fld::nannpc::Entry* entry = s_CrowdEntries; entry->chr != nullptr; entry++, n++) {
        if (std::strcmp(entry->chr, chr) != 0) {
            std::strcpy(chr, entry->chr);
            anim[0] = '\0';
        }
        if (std::strcmp(entry->anime, anim) != 0) {
            first = n - 1;
            std::strcpy(anim, entry->anime);
            moamoa->m_AnimNum++;
        }
        MoamoaAnim* a = &moamoa->m_Anims[moamoa->m_AnimNum];
        std::strcpy(a->m_Chr, chr);
        std::strcpy(a->m_Anim, anim);
        a->m_First = first;
        a->m_Num = n;
        a->m_Frames = entry->frame;
        a->m_Loop = 1;
        a->m_Loop = anim[0] != 'J';
    }
    moamoa->m_AnimNum++;

    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    f32 jitter = 0.0f;
    for (u32 i = 0; static_cast<s32>(i) < g_Moamoa->m_PartCount; i++, part++, npc++) {
        part->m_Flags = 0;
        part->m_State = 0;
        part->m_StateTimer = 0.0f;
        part->m_WallY = 0.0f;
        part->m_AnimChanged = true;
        npc->setRotate = true;
        npc->flags |= 7;
        npc->mtx = math::Mtx43::Identity();
        f32 x = RandRange(130.0f, 250.0f);
        f32 z = RandRange(-2.5f, 7.5f);
        npc->pos = math::Vec3(x, 7.54f, z);
        if (i < 350) {
            SetPartKindAnim(part, "N_WaitA1");
        } else if (i < 700) {
            part->m_Flags |= MOAMOA_PART_FLAG_WALL;
            npc->flags |= 4;
            f32 wallX;
            if (i < 560) {
                u32 k = i - 94;
                u32 row = (k & 0xff) / 7;
                u32 col = (k - row * 7) & 0xff;
                if (col == 0) {
                    jitter = RandReal(-0.5f, 0.5f);
                }
                wallX = row * 2.0f;
                part->m_WallY = col * 2.0f - 5.0f + jitter;
            } else {
                part->m_WallY = RandRange(-4.0f, 6.5f);
                wallX = RandRange(0.0f, 120.0f);
            }
            npc->pos = math::Vec3(wallX + 130.0f, part->m_WallY, RandRange(9.5f, 10.5f));
            SetPartKindAnim(part, "N_WaitC1");
        } else {
            part->m_Flags |= MOAMOA_PART_FLAG_SPARE;
            SetPartKindAnim(part, "N_WaitA1");
        }
        part->m_Offset = math::Vec3(RandRange(-1.0f, 1.0f), RandRange(-1.0f, 1.0f), RandRange(-1.0f, 1.0f));
    }

    // TODO: +0x840 to +0xbd8: the "base" NPC's model: one bone cache entry (0x180 bytes,
    // 0x7100254354) per bone of its skeleton, then m_Bones[i] = the bones named by the pairs at
    // 0x7100f0e480 (gfx::lct::FindBoneIndex).

    // The parts are spread over the bone pairs in turn.
    part = g_Moamoa->m_Parts;
    for (u32 i = 0; static_cast<s32>(i) < g_Moamoa->m_PartCount; i++, part++) {
        part->m_Bone = i % 61;
        part->m_BoneSlot = g_Moamoa->m_BoneCounts[i % 61]++;
    }

    // The passengers ride at the first place of some bones.
    math::g_RandomEngine.seed(46934);
    part = g_Moamoa->m_Parts;
    for (s32 i = 0; i < g_Moamoa->m_PartCount; i++, part++) {
        if (part->m_BoneSlot == 0) {
            switch (part->m_Bone) {
            case 4:
                part->m_Kind = 3;
                break;
            case 5:
                part->m_Kind = 4;
                break;
            case 9:
                part->m_Kind = 5;
                break;
            case 10:
                part->m_Kind = 6;
                break;
            case 11:
                part->m_Kind = 7;
                break;
            case 15:
                part->m_Kind = 8;
                break;
            case 16:
                part->m_Kind = 9;
                break;
            case 17:
                part->m_Kind = 10;
                break;
            }
        }
        switch (part->m_Kind) {
        case 3:
        case 5:
        case 6:
            part->m_Offset = math::Vec3(0.0f, -1.5f, 1.0f);
            break;
        case 4:
        case 7:
        case 9:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 1.0f);
            break;
        case 8:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 1.5f);
            break;
        case 10:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 0.75f);
            break;
        default:
            if (static_cast<u16>(part->m_Bone - 3) < 3 || static_cast<u16>(part->m_Bone - 9) < 3) {
                f32 ox = RandReal(-0.25f, 0.25f);
                f32 oy = RandReal(-0.25f, 0.25f);
                part->m_Offset = math::Vec3(ox, oy, RandReal(0.0f, 0.5f));
            } else if (static_cast<u16>(part->m_Bone - 15) < 3) {
                f32 ox = RandReal(-0.25f, 0.25f);
                f32 oy = RandReal(-0.25f, 0.25f);
                part->m_Offset = math::Vec3(ox, oy, RandReal(0.0f, 0.5f));
            } else {
                f32 ox = RandReal(-1.0f, 1.0f);
                f32 oy = RandReal(-1.0f, 1.0f);
                part->m_Offset = math::Vec3(ox, oy, RandReal(-1.0f, 1.0f));
            }
            break;
        }
    }
    g_Moamoa->m_LeaveTime = 0;
}

// The swarm's frame (18680 bytes; not written yet, a TODO). It ends by clearing
// Moamoa::m_LeaveTime after the "SE_EVT_rsh_MOA_Leave" sound; it places each held part beside
// its bone pair of the base (GetBonePos plus m_Offset) and plays PlayFlyOffSe for the shell's
// hits.
// 0x7100a697a0
void rsh_06::updateCrowd() {
    // TODO: the whole frame (0x48f8 bytes of code).
}

// FAKE: stands for the inlined bone cache lookup of GetBonePos (TODO).
static math::Vec3 GetBaseBoneCachePos(wld::fld::npc::Npc* base, s32 bone);

// Where `part` sits between its two bones of the base NPC: from the second bone's position to
// the first's by its place among the parts of its bone pair.
// 0x7100a6e0a0
static void GetBonePos(const rsh_06::MoamoaPart* part, math::Vec3* pos) {
    wld::fld::npc::Npc* base = wld::fld::npc::GetHandle("base", wld::fld::npc::NpcHandle()).operator->();
    // TODO: the bones' world positions come from the base model's bone cache (+0x7b0 of its
    // current object: a list of 0x180-byte entries by bone index, made on demand by
    // 0x7100254354), its position at +0xd0 of the entry; null without a model.
    math::Vec3 from = GetBaseBoneCachePos(base, rsh_06::g_Moamoa->m_Bones[part->m_Bone].m_From);
    math::Vec3 to = GetBaseBoneCachePos(base, rsh_06::g_Moamoa->m_Bones[part->m_Bone].m_To);
    f32 t = static_cast<f32>(part->m_BoneSlot) / static_cast<f32>(rsh_06::g_Moamoa->m_BoneCounts[part->m_Bone]);
    f32 u = 1.0f - t;
    *pos = math::Vec3(to.get_x() * t + from.get_x() * u, to.get_y() * t + from.get_y() * u,
                      to.get_z() * t + from.get_z() * u);
}

// The fly-off sound at `pos`, louder the more parts were hit this frame.
// 0x7100a6e350
static void PlayFlyOffSe(const math::Vec3& pos) {
    s32 hits = rsh_06::g_Moamoa->m_FrameHits;
    const char* name;
    if (hits < 2) {
        name = "SE_MOA_Damage_FlyOff_1";
    } else if (hits == 2) {
        name = "SE_MOA_Damage_FlyOff_2";
    } else if (hits < 5) {
        name = "SE_MOA_Damage_FlyOff_3";
    } else if (hits < 8) {
        name = "SE_MOA_Damage_FlyOff_4";
    } else if (hits < 11) {
        name = "SE_MOA_Damage_FlyOff_5";
    } else {
        name = "SE_MOA_Damage_FlyOff_6";
    }
    snd::se::PlayPos("", name, snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()), snd::Fade(0.0f), 0.0f, 1.0f);
}

// The script API of namespace `rsh_06`.
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("rsh_06", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("rsh_06", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("rsh_06", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("rsh_06", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("rsh_06", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("rsh_06", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_MoamoaRYReset("rsh_06", asFUNCTION(MoamoaRYReset), "void MoamoaRYReset(void)");
static as::RegisterGlobalFunction s_MoamoaFusion("rsh_06", asFUNCTION(MoamoaFusion), "void MoamoaFusion(void)");
static as::RegisterGlobalFunction s_MoamoaFusionSkip("rsh_06", asFUNCTION(MoamoaFusionSkip), "void MoamoaFusionSkip(void)");
static as::RegisterGlobalFunction s_SetMoamoaKind("rsh_06", asFUNCTION(SetMoamoaKind), "void SetMoamoaKind(bool onoff, u32 mode)");
static as::RegisterGlobalFunction s_MoamoaBlow("rsh_06", asFUNCTION(MoamoaBlow), "void MoamoaBlow(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("rsh_06", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");
