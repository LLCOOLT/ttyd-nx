// The script namespace `rsh_05`.

#include <cmath>
#include <cstring>
#include <new>
#include <random>

#include "as/context.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace rsh_05_native {
}  // namespace rsh_05_native

using namespace rsh_05_native;

namespace rsh_05 {

// A part of Moamoa (0x80 bytes): one moamoa of the swarm.
struct MoamoaPart {
    u16 m_Flags;  // MOAMOA_PART_FLAG_*
    u16 m_State;  // its step (MoamoaKouraHitCheck sets 0x2f when the shell hits it)
    s16 m_StateTimer;  // 0x04
    u8 pad_6[0x8 - 0x6];
    u16 m_Group;  // 0x08: the place it gathers at (an index of Moamoa::m_Places; 5 for none)
    u8 pad_a[0x10 - 0xa];
    // Its jump (MoamoaJumpSet): from m_JumpStart to m_JumpGoal over m_JumpTime, rising at
    // m_JumpVy and falling by m_JumpGravity, moving m_JumpSpeed a frame, then step
    // m_JumpNextState.
    math::Vec3 m_JumpStart;  // 0x10
    math::Vec3 m_JumpGoal;   // 0x20
    f32 m_JumpVy;            // 0x30
    f32 m_JumpTimer;         // 0x34
    f32 m_JumpTime;          // 0x38
    f32 m_JumpSpeed;         // 0x3c
    f32 m_JumpGravity;       // 0x40
    u16 m_JumpNextState;     // 0x44
    u8 pad_46[0x60 - 0x46];
    bool m_AnimChanged;  // 0x60: m_Anim was changed
    u8 pad_61;
    s16 m_Anim;          // 0x62: the index in Moamoa::m_Anims
    u8 pad_64[0x68 - 0x64];
    s64 m_AnimStart;     // 0x68: the field clock when the animation started
    u8 pad_70[0x74 - 0x70];
    u8 m_Kind;           // 0x74: the index in s_Kinds once MOAMOA_PART_FLAG_KIND is set
    u8 pad_75[0x80 - 0x75];
};

// m_Flags of a MoamoaPart.
const u16 MOAMOA_PART_FLAG_JUMP = 0x2;   // jumping (MoamoaJumpSet)
const u16 MOAMOA_PART_FLAG_HIT = 0xc;    // hit by the shell (MoamoaKouraHitCheck)
const u16 MOAMOA_PART_FLAG_END = 0x20;   // the part has finished its end (MoamoaEndWait)
const u16 MOAMOA_PART_FLAG_NO_HIT = 0x154;  // the shell passes through it
const u16 MOAMOA_PART_FLAG_KIND = 0x800;    // drawn as m_Kind

// m_State of a MoamoaPart.
const u16 MOAMOA_PART_STATE_JUMP = 3;     // jumping
const u16 MOAMOA_PART_STATE_HIT = 0x2f;   // knocked away by the shell
const u16 MOAMOA_PART_STATE_GONE = 0x3e;  // its passenger was already rescued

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

// Moamoa (the boss; 0xa10 bytes). Only what the natives use is mapped.
struct Moamoa {
    u16 m_Flags;  // MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartCount;
    MoamoaPart* m_Parts;  // 0x80 bytes each
    // The places the parts gather at: 0 and 1 are the conductor's and the waitress's, the two
    // places the player can hit (MoamoaTargetOff), then three fixed ones.
    math::Vec3 m_Places[5];  // 0x10
    math::Vec3 m_PlaceZero;  // 0x60: cleared by prepareCrowd
    math::Vec3 m_StampPos;  // 0x70: where the stamp is
    s16 m_HitCount;           // 0x80: MoamoaKouraHitCheck
    s16 m_TargetCounts[2];    // 0x82: the hits at each target; 100 once a target is off (MoamoaTargetOff)
    u8 pad_86[0x8c - 0x86];
    s16 m_StayTime;           // 0x8c: the time Mario has stood still, up to 1000 (updateCrowd)
    u8 pad_8e[0xac - 0x8e];
    s32 m_AnimNum;            // 0xac
    MoamoaAnim m_Anims[32];   // 0xb0
    u8 pad_6b0[0x9f4 - 0x6b0];
    s32 m_FrameHits;          // 0x9f4: the parts the shell hit this frame
    snd::Handle m_Se;         // 0x9f8
    MoamoaPart* m_Nearest;    // 0xa08: the part nearest to (5, 0) once both targets are off
};

// m_Flags of Moamoa: target 0 or 1 is off (MoamoaTargetOff).
const u16 MOAMOAWORK_FLAG_Target0Off = 0x1000;
const u16 MOAMOAWORK_FLAG_Target1Off = 0x2000;

// 0x71026106e8. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

}  // namespace rsh_05

namespace rsh_05 {

// The crowd's hooks (hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a61280
HIDDEN void updateCrowd();   // 0x7100a619f0

}  // namespace rsh_05

// The crowd (0x7100f02050).
static const wld::fld::nannpc::Entry s_CrowdEntries[] = {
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
    {"モアモア", "N_DamageA1", 0.0f},
    {"モアモア", "N_DamageA1", 4.0f},
    {"モアモア", "N_DamageA1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(300, s_CrowdEntries, rsh_05::prepareCrowd, rsh_05::updateCrowd, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    if (f) {
        moamoa->m_Flags |= flag;
    } else {
        moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

// Turns target `no` off: it takes the place of the other one.
static void MoamoaTargetOff(s32 no) {
    if (no <= 1) {
        rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
        moamoa->m_Places[no] = moamoa->m_Places[1 - no];
        moamoa->m_TargetCounts[no] = 100;
        if (no == 0) {
            moamoa->m_Flags |= rsh_05::MOAMOAWORK_FLAG_Target0Off;
        } else {
            moamoa->m_Flags |= rsh_05::MOAMOAWORK_FLAG_Target1Off;
        }
    }
    as::Context::current()->done();
}

static void MoamoaExit() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

// Waits until every part of Moamoa has finished its end.
static void MoamoaEndWait() {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    rsh_05::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        if (!(part->m_Flags & rsh_05::MOAMOA_PART_FLAG_END)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return rsh_05::g_Moamoa->m_StampPos;
}

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50618
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d5061c
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50620
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d50624

// Turns every crowd NPC of the boss back to the front.
// 0x7100a60ce0
static void MoamoaRYReset() {
    for (s32 i = 0; i < rsh_05::g_Moamoa->m_PartCount; i++) {
        wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table[i];
        npc->ry = 0.0f;
        npc->reqRy = 0.0f;
    }
    as::Context::current()->done();
}

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

// What a part looks like once MOAMOA_PART_FLAG_KIND is set: the character and its waiting
// animation, by MoamoaPart::m_Kind (0x7100f02290).
struct MoamoaKind {
    const char* chr;
    const char* anime;
};
static const MoamoaKind s_Kinds[] = {
    {"モアモア", "N_WaitC1"},
    {"モアモア", "N_DamageA1"},
};

// The kind a part's own animations are named after.
static const u8 MOAMOA_KIND_WAIT_B = 10;

static void MoamoaJumpSet(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc,
                          rsh_05::MoamoaPart* part, u16 next, bool ground);
static void PlayFlyOffSe(const math::Vec3& pos);

// Gives `part` the animation `anim` of `chr`, restarting it if it changes.
static inline void SetPartAnim(rsh_05::MoamoaPart* part, const char* chr, const char* anim) {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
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

// The character and animation `part` shows as `anim` ("N_WaitC1", "N_DamageA1"): its kind's
// once MOAMOA_PART_FLAG_KIND is set.
static inline void SetPartKindAnim(rsh_05::MoamoaPart* part, const char* anim) {
    const char* chr = "モアモア";
    if (part->m_Flags & rsh_05::MOAMOA_PART_FLAG_KIND) {
        const char* kindAnim = part->m_Kind > 1 ? s_Kinds[part->m_Kind].anime : anim;
        chr = s_Kinds[part->m_Kind].chr;
        anim = part->m_Kind == MOAMOA_KIND_WAIT_B ? "N_WaitB1" : kindAnim;
    }
    SetPartAnim(part, chr, anim);
}

// The distance on the XZ plane from `a` to (x, z).
static inline f32 DistXZ(const math::Vec3& a, f32 x, f32 z) {
    f32 dx = x - a.get_x();
    f32 dz = z - a.get_z();
    return std::sqrt(dx * dx + dz * dz);
}

// Knocks away every part the following partner's shell touches (within 3), counting the hits
// at each target; with any hit (at most 5 a frame), the fly-off sound at the shell.
// 0x7100a60f20
static void MoamoaKouraHitCheck() {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    math::Vec3 shell = party->m_Position;
    moamoa->m_FrameHits = 0;
    if (moamoa->m_PartCount <= 0) {
        return;
    }
    rsh_05::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (s32 i = 0;; part++, npc++) {
        if ((moamoa->m_Flags & (MOAMOAWORK_FLAG_Active | MOAMOAWORK_FLAG_NoHitCheck)) == MOAMOAWORK_FLAG_Active &&
            !(part->m_Flags & rsh_05::MOAMOA_PART_FLAG_NO_HIT)) {
            math::Vec3 d = shell - npc->pos;
            if (d.Length() < 3.0f) {
                part->m_Flags |= rsh_05::MOAMOA_PART_FLAG_HIT;
                part->m_State = rsh_05::MOAMOA_PART_STATE_HIT;
                moamoa->m_HitCount++;
                moamoa->m_FrameHits++;
                if (part->m_Group == 0) {
                    moamoa->m_TargetCounts[0]++;
                }
                if (part->m_Group == 1) {
                    moamoa->m_TargetCounts[1]++;
                }
                SetPartKindAnim(part, "N_DamageA1");
            }
        }
        if (++i >= moamoa->m_PartCount) {
            if (moamoa->m_FrameHits < 1) {
                return;
            }
            break;
        }
        if (moamoa->m_FrameHits >= 5) {
            break;
        }
    }
    PlayFlyOffSe(party->m_Position);
}

// Sets up the swarm: the conductor's and the waitress's places and three fixed ones, the
// animations of the entries, and each part at its place (60, 60, 30, 60 and 30 parts, the rest
// scattered), dropped onto the floor; the parts of a passenger already rescued are gone.
// 0x7100a61280
void rsh_05::prepareCrowd() {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    g_Moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    std::memset(g_Moamoa, 0, sizeof(Moamoa));
    new (&g_Moamoa->m_Se) snd::Handle();
    g_Moamoa->m_Places[0] =
        wld::fld::npc::GetHandle("車掌", wld::fld::npc::NpcHandle()).operator->()->m_Position;
    Moamoa* moamoa = g_Moamoa;
    math::Vec3 waitress =
        wld::fld::npc::GetHandle("ウェイトレス", wld::fld::npc::NpcHandle()).operator->()->m_Position;
    moamoa->m_PlaceZero = math::Vec3(0.0f, 0.0f, 0.0f);
    moamoa->m_TargetCounts[0] = 0;
    moamoa->m_TargetCounts[1] = 0;
    moamoa->m_Places[1] = waitress;
    moamoa->m_Places[2] = math::Vec3(-53.0f, 6.5f, 0.5f);
    moamoa->m_Places[3] = math::Vec3(-45.4f, 0.0f, -3.85f);
    moamoa->m_Places[4] = math::Vec3(-27.5f, 0.0f, 9.14f);
    moamoa->m_PartCount = wld::fld::nannpc::GetMassWork().num;
    moamoa->m_Parts = static_cast<MoamoaPart*>(g_ScriptAllocator.Allocate(moamoa->m_PartCount * sizeof(MoamoaPart), 0x20));
    std::memset(moamoa->m_Parts, 0, moamoa->m_PartCount * sizeof(MoamoaPart));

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
        a->m_Num = n - first;
        a->m_Frames = entry->frame;
        a->m_Loop = 1;
        a->m_Loop = anim[0] != 'J';
    }
    moamoa->m_AnimNum++;

    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (u32 i = 0; static_cast<s32>(i) < g_Moamoa->m_PartCount; i++, part++, npc++) {
        part->m_Flags = 0;
        part->m_State = 0;
        part->m_StateTimer = 0;
        part->m_AnimChanged = true;
        u16 group;
        if (i < 60) {
            group = 0;
        } else if (i < 120) {
            group = 1;
        } else if (i < 150) {
            group = 2;
        } else if (i < 210) {
            group = 3;
        } else if (i < 240) {
            group = 4;
        } else {
            group = 5;
        }
        part->m_Group = group;
        if ((pouch::g_Switch->getGswf("GSWF_RSH_05_SYASYOU_RESCUE") && part->m_Group == 0) ||
            (pouch::g_Switch->getGswf("GSWF_RSH_05_WAITRESS_RESCUE") && part->m_Group == 1)) {
            part->m_State = MOAMOA_PART_STATE_GONE;
            continue;
        }
        SetPartKindAnim(part, "N_WaitC1");
        npc->flags |= 3;
        npc->mtx = math::Mtx43::Identity();
        f32 x, y, z;
        if (part->m_Group < 5) {
            x = g_Moamoa->m_Places[part->m_Group].get_x();
            y = g_Moamoa->m_Places[part->m_Group].get_y();
            z = g_Moamoa->m_Places[part->m_Group].get_z();
        } else {
            x = RandRange(-53.0f, 0.0f);
            y = npc->pos.get_y();
            z = RandRange(-3.0f, 15.0f);
        }
        npc->pos = math::Vec3(x, y, z);
        // Drop it onto the floor below.
        CollisionResult result;
        CollisionSegment segment(math::Vec3(x, y + 10.0f, z), math::Vec3(x, y + 10.0f - 1000000.0f, z));
        if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
            npc->pos.set_y(result.m_Pos.get_y());
        }
    }
    g_Moamoa->m_Nearest = nullptr;
}

// Sends `part` (crowd NPC `npc`) jumping to (x, y, z) at `speed` a frame (scaled to the
// distance) under `gravity`, then to step `next`; with `ground`, the goal is first dropped onto
// the floor (from 7.5 or 10.5 above, by z) and kept a unit from the walls on -x, +x and -z, and a
// goal 3 to 6 below lowers the speed and raises the gravity a little.
// 0x7100a66600
static void MoamoaJumpSet(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc,
                          rsh_05::MoamoaPart* part, u16 next, bool ground) {
    f32 dist = DistXZ(npc->pos, x, z);
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (ground) {
        f32 above = z >= 7.0f ? 7.5f : 10.5f;
        CollisionResult result;
        math::Vec3 down = math::Vec3(0.0f, -1.0f, 0.0f);
        if (down.LengthSquared() != 0.0f) {
            math::Vec3 start(x, y + above, z);
            if (g_CollisionScene->checkSegment(&result, CollisionSegment(start, start + down * 1000000.0f), nullptr,
                                               COLLISION_MASK_FLOOR)) {
                f32 floorY = result.m_Pos.get_y();
                f32 drop = std::fabs(y - floorY);
                if (!(6.0f < drop || drop <= 3.0f)) {
                    speed -= 0.01f;
                    gravity += 0.01f;
                }
                // Keep a unit from the walls.
                f32 reach = result.m_Distance;
                f32 wallY = floorY + 1.0f;
                CollisionResult wall;
                math::Vec3 side(x, wallY, z);
                bool hit = g_CollisionScene->checkSegment(&wall, CollisionSegment(side, side + math::Vec3(-reach, 0.0f, 0.0f)),
                                                          nullptr, COLLISION_MASK_FLOOR);
                f32 near = hit ? wall.m_Distance : reach;
                f32 hitX = hit ? wall.m_Pos.get_x() : result.m_Pos.get_x();
                f32 nx = (hit && near < 1.0f) ? hitX + 1.0f : x;
                side = math::Vec3(nx, wallY, z);
                CollisionResult wall2;
                bool hit2 = g_CollisionScene->checkSegment(&wall2, CollisionSegment(side, side + math::Vec3(near, 0.0f, 0.0f)),
                                                           nullptr, COLLISION_MASK_FLOOR);
                f32 near2 = hit2 ? wall2.m_Distance : near;
                f32 hitX2 = hit2 ? wall2.m_Pos.get_x() : hitX;
                x = (hit2 && near2 < 1.0f) ? hitX2 - 1.0f : nx;
                side = math::Vec3(x, wallY, z);
                CollisionResult wall3;
                if (g_CollisionScene->checkSegment(&wall3, CollisionSegment(side, side + math::Vec3(0.0f, 0.0f, -near2)),
                                                   nullptr, COLLISION_MASK_FLOOR) &&
                    wall3.m_Distance < 1.0f) {
                    z = wall3.m_Pos.get_z() + 1.0f;
                }
                y = floorY;
            }
        }
    }
    f32 newDist = DistXZ(npc->pos, x, z);
    part->m_JumpStart = npc->pos;
    part->m_JumpGoal = math::Vec3(x, y, z);
    f32 dir;
    f32 time;
    if (newDist >= 0.0001f && !(dist < 0.0001f)) {
        part->m_JumpSpeed = speed * (newDist / dist);
        part->m_JumpGravity = gravity;
        f32 fromY = npc->pos.get_y();
        dir = math::AngleABf(npc->pos, part->m_JumpGoal);
        time = DistXZ(npc->pos, x, z) / part->m_JumpSpeed;
        part->m_JumpVy = (y - fromY) / time + time * part->m_JumpGravity * 0.5f;
    } else {
        part->m_JumpSpeed = 0.0f;
        part->m_JumpGravity = gravity;
        dir = math::AngleABf(npc->pos, part->m_JumpGoal);
        time = dist / speed;
        part->m_JumpVy = gravity * time * 0.5f + (y - npc->pos.get_y()) / time;
    }
    part->m_State = rsh_05::MOAMOA_PART_STATE_JUMP;
    part->m_JumpTimer = 0.0f;
    part->m_JumpTime = time;
    part->m_JumpNextState = next;
    npc->dir = dir + 180.0f;
    part->m_Flags |= rsh_05::MOAMOA_PART_FLAG_JUMP;
    npc->flags = (npc->flags & ~4) | 0x10;
}

// The fly-off sound at `pos`, louder the more parts were hit this frame.
// 0x7100a67030
static void PlayFlyOffSe(const math::Vec3& pos) {
    s32 hits = rsh_05::g_Moamoa->m_FrameHits;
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

// The script API of namespace `rsh_05`.
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("rsh_05", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("rsh_05", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("rsh_05", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("rsh_05", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("rsh_05", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("rsh_05", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_MoamoaTargetOff("rsh_05", asFUNCTION(MoamoaTargetOff), "void MoamoaTargetOff(int no)");
static as::RegisterGlobalFunction s_MoamoaExit("rsh_05", asFUNCTION(MoamoaExit), "void MoamoaExit(void)");
static as::RegisterGlobalFunction s_MoamoaRYReset("rsh_05", asFUNCTION(MoamoaRYReset), "void MoamoaRYReset(void)");
static as::RegisterGlobalFunction s_MoamoaEndWait("rsh_05", asFUNCTION(MoamoaEndWait), "void MoamoaEndWait(void)");
static as::RegisterGlobalFunction s_MoamoaKouraHitCheck("rsh_05", asFUNCTION(MoamoaKouraHitCheck), "void MoamoaKouraHitCheck(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("rsh_05", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");

// The swarm's frame (19472 bytes; written up to +0x1d4 of 0x4c10, the rest is a TODO).
//
// What the rest does, by offset (for whoever continues):
//   +0x1d4  Moamoa +0x9f1 (u16) = 0; +0x6d8 = {-1.0f, -0.1f} (wind angle, wind power).
//   +0x1ec  party member type 5 (the wind partner) with an active, enabled "wind_hit" part:
//           pos = party pos (+0x30) + part offset (+0x70); angle = facing left ? 270 : 90;
//           power = min(party::g_Manager->m_CloudWindTime / m_CloudWindTimeMax * 0.8 + 0.2,
//           m_CloudWindPowerMax) * 12; Moamoa +0x6e0 (Vec3) = {pos.x + power * SinEst(rad), 0,
//           pos.z - power * CosEst(rad)}; math::MoveDir(that, -9.0f).
//   +0x454  mario->canAct(): once m_TargetCounts[0] > 50, m_Places[0] = m_Places[1] and, unless
//           MOAMOAWORK_FLAG_Target0Off is set, set it and run "void rsh_05::evt_moamoa_escape0()"
//           of the map's script (createNamedContext("rsh_05", script, name, 0, 0x8000, 2), then
//           executeContext and executeInherited); the same for target 1 with evt_moamoa_escape1,
//           and "void rsh_05::evt_moamoa_escape()" once both are off.
//   +0x708  both targets off: walk m_Parts beside the MassNpc table: a part with flag 4 gets
//           flag 0x10, m_State = 25, m_StateTimer = 0; otherwise the part nearest to (5, 0)
//           under 200 is m_Nearest. Then the parts' state machine: 27 random draws, the
//           "hammer_impact", "hammer_kaiten", "koura_hit", "blast_hit" and "wind_hit" shapes of
//           the player and partner (collision::object::ObjRoot::FindShape), the jumps
//           (MoamoaJumpSet, "moamoa_jump"), the fly-off sounds (PlayFlyOffSe,
//           "SE_MOA_Damage_FlyOff_CLDA", "SE_EVT_rsh_MOA_Leave"), "void rsh::moamoa_hit_jump()"
//           and the "VIB_NPC_tou_Touch" vibration; then each changed animation's pose.
// 0x7100a619f0
void rsh_05::updateCrowd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    mario->m_MovePowerForPaperModeGame = false;
    mario->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
    // The time Mario has stood still, up to 1000.
    if (mario->isState(wld::fld::player::STATE_STAY)) {
        s16 time = g_Moamoa->m_StayTime + static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        g_Moamoa->m_StayTime = time < 1000 ? time : 1000;
    } else {
        g_Moamoa->m_StayTime = 0;
    }
    if (party != nullptr) {
        if (party->m_PartyMemberType == 6) {
            // Either of the partner's two contexts is running.
            bool running = false;
            if (as::Context* context = party->m_Command.get()) {
                running = context->m_State == 1;
            }
            if (as::Context* context = party->m_CancelAction.get()) {
                running |= context->m_State == 1;
            }
            bool busy = (wld::fld::player::g_Manager->find("mario")->m_Flags->action & 0xa00) != 0;
            g_Moamoa->m_Flags = (g_Moamoa->m_Flags & ~0x10) | ((busy | running) ? 0x10 : 0);
        }
        *reinterpret_cast<u16*>(g_Moamoa->pad_6b0 + 0x341) = 0;
        *reinterpret_cast<f32*>(g_Moamoa->pad_6b0 + 0x28) = -1.0f;
        *reinterpret_cast<f32*>(g_Moamoa->pad_6b0 + 0x2c) = -0.1f;
        if (party->m_PartyMemberType == 5) {
            auto* partyObj = reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape);
            const collision::hit::ShapeObj* wind = partyObj->FindShape("wind_hit");
            if (wind != nullptr && wind->m_Enabled && wind->m_Active) {
                wld::fld::party::Manager* partyMgr = wld::fld::g_Manager->m_PartyManager;
                math::Vec3 pos = party->m_Position + wind->m_HitPos;
                f32 angle = party->m_Direction.isLeft() ? 270.0f : 90.0f;
                f32 power = std::fmin(partyMgr->m_CloudWindTime / partyMgr->m_CloudWindTimeMax * 0.8f + 0.2f,
                                      partyMgr->m_CloudWindPowerMax) *
                            12.0f;
                f32 rad = angle * 0.017453292f;
                math::Vec3 target(pos.get_x() + power * std::sin(rad), 0.0f, pos.get_z() - power * std::cos(rad));
                *reinterpret_cast<math::Vec3*>(g_Moamoa->pad_6b0 + 0x30) = target;
                *reinterpret_cast<f32*>(g_Moamoa->pad_6b0 + 0x28) = angle;
                *reinterpret_cast<f32*>(g_Moamoa->pad_6b0 + 0x2c) = power;
            }
        }
    }

    if (mario->canAct()) {
        as::ScriptHandle script = as::g_Manager->findScript("rsh_05");
        if (g_Moamoa->m_TargetCounts[0] > 50) {
            g_Moamoa->m_Places[0] = g_Moamoa->m_Places[1];
            if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Target0Off) == 0) {
                g_Moamoa->m_Flags |= MOAMOAWORK_FLAG_Target0Off;
                if (script.get() != nullptr) {
                    as::ContextHandle ctx =
                        as::g_Manager->createNamedContext("rsh_05", script, "void rsh_05::evt_moamoa_escape0()", 0, 0x8000, 2);
                    as::g_Manager->executeContext(ctx);
                }
            }
        }
        if (g_Moamoa->m_TargetCounts[1] > 50) {
            if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Target1Off) == 0) {
                g_Moamoa->m_Flags |= MOAMOAWORK_FLAG_Target1Off;
                if (script.get() != nullptr) {
                    as::ContextHandle ctx =
                        as::g_Manager->createNamedContext("rsh_05", script, "void rsh_05::evt_moamoa_escape1()", 0, 0x8000, 2);
                    as::g_Manager->executeContext(ctx);
                }
            }
        }
        if ((g_Moamoa->m_Flags & (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) ==
            (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) {
            if (script.get() != nullptr) {
                as::ContextHandle ctx =
                    as::g_Manager->createNamedContext("rsh_05", script, "void rsh_05::evt_moamoa_escape()", 0, 0x8000, 2);
                as::g_Manager->executeContext(ctx);
            }
        }
    }

    wld::fld::nannpc::MassNpc* npcs = wld::fld::nannpc::GetMassWork().table;
    if ((g_Moamoa->m_Flags & (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) ==
        (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) {
        f32 bestDist = 200.0f;
        g_Moamoa->m_Nearest = nullptr;
        for (s32 i = 0; i < g_Moamoa->m_PartCount; i++) {
            MoamoaPart& part = g_Moamoa->m_Parts[i];
            if (part.m_Flags & 4) {
                part.m_Flags |= 0x10;
                part.m_State = 25;
                part.m_StateTimer = 0;
            } else {
                f32 d = DistXZ(npcs[i].pos, 5.0f, 0.0f);
                if (d < bestDist) {
                    bestDist = d;
                    g_Moamoa->m_Nearest = &part;
                }
            }
        }
    }

    f32 step = pouch::g_PouchData->fieldTimeStep;
    auto* marioRoot = reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape);
    const collision::hit::ShapeObj* impact = marioRoot->FindShape("hammer_impact");
    const collision::hit::ShapeObj* kaiten = marioRoot->FindShape("hammer_kaiten");
    bool impactOn = impact != nullptr && impact->m_Enabled && impact->m_Active && (mario->m_Flags->action & 2);
    bool kaitenOn = kaiten != nullptr && kaiten->m_Enabled && kaiten->m_Active;

    for (s32 i = 0; i < g_Moamoa->m_PartCount; i++) {
        MoamoaPart& part = g_Moamoa->m_Parts[i];
        wld::fld::nannpc::MassNpc& npc = npcs[i];
        if (part.m_Flags & MOAMOA_PART_FLAG_JUMP) {
            part.m_JumpTimer += step;
            f32 t = part.m_JumpTime > 0.0f ? part.m_JumpTimer / part.m_JumpTime : 1.0f;
            if (t >= 1.0f) {
                npc.pos = part.m_JumpGoal;
                part.m_Flags &= ~MOAMOA_PART_FLAG_JUMP;
                part.m_State = part.m_JumpNextState;
            } else {
                npc.pos.set_x(part.m_JumpStart.get_x() + (part.m_JumpGoal.get_x() - part.m_JumpStart.get_x()) * t);
                npc.pos.set_z(part.m_JumpStart.get_z() + (part.m_JumpGoal.get_z() - part.m_JumpStart.get_z()) * t);
                npc.pos.set_y(part.m_JumpStart.get_y() + part.m_JumpVy * part.m_JumpTimer -
                              0.5f * part.m_JumpGravity * part.m_JumpTimer * part.m_JumpTimer);
            }
        } else if ((part.m_Flags & MOAMOA_PART_FLAG_NO_HIT) == 0 && part.m_State != MOAMOA_PART_STATE_GONE) {
            bool hit = false;
            if (impactOn && DistXZ(npc.pos, mario->m_SystemCtrl->hammerHeadPos.get_x(),
                                   mario->m_SystemCtrl->hammerHeadPos.get_z()) < 4.5f) {
                hit = true;
            } else if (kaitenOn && DistXZ(npc.pos, mario->m_Position.get_x(), mario->m_Position.get_z()) < 4.5f) {
                hit = true;
            }
            if (hit) {
                part.m_State = MOAMOA_PART_STATE_HIT;
                part.m_StateTimer = 0;
                g_Moamoa->m_FrameHits++;
                PlayFlyOffSe(npc.pos);
            }
        }
        if (part.m_State == MOAMOA_PART_STATE_HIT) {
            part.m_StateTimer++;
            if (part.m_StateTimer > 30) {
                npc.flags &= ~1;
                part.m_Flags |= MOAMOA_PART_FLAG_END;
            } else {
                npc.pos.set_y(npc.pos.get_y() + 0.25f * step);
            }
        }
        if (part.m_Anim >= 0 && part.m_Anim < g_Moamoa->m_AnimNum) {
            const MoamoaAnim& anim = g_Moamoa->m_Anims[part.m_Anim];
            if (anim.m_Num > 0) {
                s32 elapsed = static_cast<s32>((pouch::g_PouchData->fieldTime - part.m_AnimStart) / 2);
                s32 frame = anim.m_Loop ? (elapsed % anim.m_Num) : std::min(elapsed, anim.m_Num - 1);
                npc.texId = anim.m_First + frame;
            }
            part.m_AnimChanged = false;
        }
    }
}
