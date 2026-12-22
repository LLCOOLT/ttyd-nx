// The script namespace `rsh_05`.

#include "wld/angle.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/res/res_script.h"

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
    s16 m_State;  // its step (MOAMOA_PART_STATE_*)
    f32 m_StateTimer;  // 0x04: the time of the step
    u16 m_Group;  // 0x08: the place it gathers at (an index of Moamoa::m_Places; 5 for none)
    u8 pad_a[0x10 - 0xa];
    // Its jump (MoamoaJumpSet): from m_JumpStart to m_JumpGoal over m_JumpTime, rising at
    // m_JumpVy and falling by m_JumpGravity, moving m_JumpSpeed a frame, then step
    // m_JumpNextState. The gust's fly-off (MOAMOA_PART_STATE_FLY) keeps its speed in m_JumpGoal
    // and adds m_JumpVy, m_JumpSpeed and m_JumpGravity to it each frame; the circling
    // (MOAMOA_PART_STATE_CIRCLE) keeps its height in m_JumpSpeed and its radius in m_JumpGravity.
    math::Vec3 m_JumpStart;  // 0x10
    math::Vec3 m_JumpGoal;   // 0x20
    f32 m_JumpVy;            // 0x30
    f32 m_JumpTimer;         // 0x34
    f32 m_JumpTime;          // 0x38
    f32 m_JumpSpeed;         // 0x3c
    f32 m_JumpGravity;       // 0x40
    u16 m_JumpNextState;     // 0x44
    u8 pad_46[0x48 - 0x46];
    f32 m_LastX;  // 0x48: where its NPC was at the end of the last frame
    f32 m_LastZ;  // 0x4c
    u8 pad_50[0x60 - 0x50];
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
const u16 MOAMOA_PART_FLAG_HOP = 0x1;    // hops about its place (step 0)
const u16 MOAMOA_PART_FLAG_JUMP = 0x2;   // jumping (MoamoaJumpSet)
const u16 MOAMOA_PART_FLAG_STOMPED = 0x4;  // Mario jumped on it
const u16 MOAMOA_PART_FLAG_HIT = 0xc;    // knocked away (the hammer, the spin, the shell, the bomb)
const u16 MOAMOA_PART_FLAG_LEAVE = 0x10;  // leaves once both targets are off
const u16 MOAMOA_PART_FLAG_NO_PUSH = 0x14;  // it does not push Mario, nor is it hit
const u16 MOAMOA_PART_FLAG_END = 0x20;   // the part has finished its end (MoamoaEndWait)
const u16 MOAMOA_PART_FLAG_BLOWN = 0x84;  // blown away by the gust
const u16 MOAMOA_PART_FLAG_NO_CLAMP = 0x98;  // not kept within the room
const u16 MOAMOA_PART_FLAG_NO_HIT = 0x154;  // the shell passes through it
const u16 MOAMOA_PART_FLAG_NO_NEAR = 0x155;  // does not hop near Mario
const u16 MOAMOA_PART_FLAG_FUSED = 0x200;  // has finished circling
const u16 MOAMOA_PART_FLAG_NO_DRAW = 0x444;  // takes no part in the frame's random draw
const u16 MOAMOA_PART_FLAG_KIND = 0x800;    // drawn as m_Kind

// m_State of a MoamoaPart.
const u16 MOAMOA_PART_STATE_IDLE = 0;      // hops about
const u16 MOAMOA_PART_STATE_NEAR = 1;      // hops beside Mario
const u16 MOAMOA_PART_STATE_AWAY = 2;      // hops away from Mario
const u16 MOAMOA_PART_STATE_JUMP = 3;     // jumping
const u16 MOAMOA_PART_STATE_LAND = 4;      // landed: goes on to m_JumpNextState
const u16 MOAMOA_PART_STATE_SPIN = 0x19;   // spins, then waits and leaves to the left
const u16 MOAMOA_PART_STATE_WAIT = 0x1a;
const u16 MOAMOA_PART_STATE_GO = 0x1b;     // hops to (-51.5, 0)
const u16 MOAMOA_PART_STATE_GO_OUT = 0x1c;  // hops out past x -59
const u16 MOAMOA_PART_STATE_STOMPED = 0x24;  // three hops away after Mario jumped on it
const u16 MOAMOA_PART_STATE_SHRINK = 0x27;   // shrinks away
const u16 MOAMOA_PART_STATE_HIT = 0x2f;   // knocked away
const u16 MOAMOA_PART_STATE_FLY = 0x30;      // carried off by the gust
const u16 MOAMOA_PART_STATE_RETURN = 0x31;   // back at its place, or gone
const u16 MOAMOA_PART_STATE_HIDDEN = 0x32;   // waits a while
const u16 MOAMOA_PART_STATE_CIRCLE = 0x33;   // circles its place
const u16 MOAMOA_PART_STATE_GONE = 0x3e;  // gone (its passenger was already rescued)
const u16 MOAMOA_PART_STATE_BLOWN = 0x3f;   // blown away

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
    s16 m_HitCount;           // 0x80: the parts hit so far
    s16 m_TargetCounts[2];    // 0x82: the hits at each target; 100 once a target is off (MoamoaTargetOff)
    u8 pad_86[0x8c - 0x86];
    s16 m_StayTime;           // 0x8c: the time Mario has stood still, up to 1000 (updateCrowd)
    u8 pad_8e[0x90 - 0x8e];
    as::ContextHandle m_EscapeContext;  // 0x90: "void rsh_05::evt_moamoa_escape()"
    u8 pad_a8[0xac - 0xa8];
    s32 m_AnimNum;            // 0xac
    MoamoaAnim m_Anims[32];   // 0xb0
    f32 m_MarioDir;   // 0x6b0: the direction from Mario to the part the frame is at
    f32 m_MarioDist;  // 0x6b4: and its distance on the ground
    s32 m_JumpCount;  // 0x6b8: the parts Mario has jumped on since he last landed
    u8 pad_6bc[0x6c0 - 0x6bc];
    as::ContextHandle m_JumpContext;  // 0x6c0: "moamoa_jump"
    // The partner's gust (Flurrie's wind, its "wind_hit" shape) this frame.
    f32 m_WindDir;    // 0x6d8: 90 or 270; -1 for none
    f32 m_WindPower;  // 0x6dc: -0.1 for none
    math::Vec3 m_WindPos;  // 0x6e0: where it blows
    u8 pad_6f0[0x9f1 - 0x6f0];
    bool m_HammerHit;         // 0x9f1
    bool m_PartnerHit;        // 0x9f2: the spin or the partner's bomb hit a part this frame
    u8 pad_9f3;
    s32 m_FrameHits;          // 0x9f4: the parts knocked away this frame
    snd::Handle m_Se;         // 0x9f8: the sound of the swarm leaving
    s32 m_Nearest;            // 0xa08: the part nearest to (5, 0) once both targets are off
    s32 m_UnkA0c;             // 0xa0c: cleared by prepareCrowd
};

// m_Flags of Moamoa: target 0 or 1 is off (MoamoaTargetOff).
const u16 MOAMOAWORK_FLAG_Target0Off = 0x1000;
const u16 MOAMOAWORK_FLAG_Target1Off = 0x2000;

// 0x71026106e8. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;
__attribute__((visibility("hidden"))) Moamoa* g_Moamoa = nullptr;

}  // namespace rsh_05

namespace rsh_05 {

// The crowd's hooks (hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a61280
HIDDEN void updateCrowd();   // 0x7100a619f0

}  // namespace rsh_05

// The crowd (0x7100f02050).
static wld::fld::nannpc::Entry s_CrowdEntries[] = {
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

// The distance on the XZ plane between `a` and `b`.
static inline f32 DistXZ(const math::Vec3& a, const math::Vec3& b) {
    math::Vec3 d = a - b;
    return std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());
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
    auto* moamoa = rsh_05::g_Moamoa;
    if (moamoa->m_PartCount > 0) {
        wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table.get();
        wld::fld::nannpc::MassNpc* npc = table;
        for (s32 i = 0; i < moamoa->m_PartCount; i++, npc++) {
            npc->ry = 0.0f;
            npc->reqRy = 0.0f;
        }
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

static void MoamoaJumpSet(wld::fld::nannpc::MassNpc* npc, rsh_05::MoamoaPart* part, f32 x, f32 y, f32 z, f32 speed,
                          f32 gravity, s32 next, s32 ground);
static void PlayFlyOffSe(const math::Vec3& pos);

// Gives `part` the animation `anim` of `chr`, restarting it if it changes.
static inline void SetPartAnim(rsh_05::MoamoaPart* part, const char* chr, const char* anim) {
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    rsh_05::MoamoaAnim* entry = moamoa->m_Anims;
    for (s32 i = 0; i < moamoa->m_AnimNum; i++, entry++) {
        if (std::strcmp(entry->m_Chr, chr) == 0 && std::strcmp(entry->m_Anim, anim) == 0) {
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
__attribute__((always_inline)) static inline void SetPartKindAnim(rsh_05::MoamoaPart* part, const char* anim) {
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
    f32 ax = a.get_x();
    f32 az = a.get_z();
    f32 dx = x - ax;
    f32 dz = z - az;
    return std::sqrt(dx * dx + dz * dz);
}

// Knocks away every part the following partner's shell touches (within 3), counting the hits
// at each target; with any hit (at most 5 a frame), the fly-off sound at the shell.
// 0x7100a60f20
static void MoamoaKouraHitCheck() {
    const math::Vec3& shellPos = wld::fld::party::g_Manager->m_Following->m_Position;
    math::Vec3 shell = shellPos;
    rsh_05::Moamoa* moamoa = rsh_05::g_Moamoa;
    moamoa->m_FrameHits = 0;
    if (moamoa->m_PartCount <= 0) {
        return;
    }
    rsh_05::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < moamoa->m_PartCount; i++, npc++, part++) {
        if (moamoa->m_FrameHits >= 5) {
            break;
        }
        if ((moamoa->m_Flags & (MOAMOAWORK_FLAG_Active | MOAMOAWORK_FLAG_NoHitCheck)) == MOAMOAWORK_FLAG_Active &&
            !(part->m_Flags & rsh_05::MOAMOA_PART_FLAG_NO_HIT)) {
            math::Vec3 d = shell - math::Vec3(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z());
            f32 distance = d.Length();
            if (std::isnan(distance)) {
                distance = 0.0f;
            }
            if (distance < 3.0f) {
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
    }
    if (moamoa->m_FrameHits > 0) {
        PlayFlyOffSe(math::Vec3(shellPos));
    }
}

// The first floor from (x, y, z) in the direction (dx, dy, dz): its position, if there is one.
static inline bool HitCheckVec(f32 x, f32 y, f32 z, f32 dx, f32 dy, f32 dz, f32* hitX, f32* hitY,
                               f32* hitZ) {
    math::Vec3 start(x, y, z);
    math::Vec3 dir(dx, dy, dz);
    f32 length = math::Vec3Static::Distance(math::Vec3::Zero(), dir);
    if (length * length == 0.0f) {
        return false;
    }
    CollisionSegment segment;
    CollisionResult result;
    segment.m_Start._v = nn::util::neon::VectorZeroW(start._v);
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((start + dir * 1000000.0f)._v));
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    *hitX = result.m_Hit.m_Pos.get_x();
    *hitY = result.m_Hit.m_Pos.get_y();
    *hitZ = result.m_Hit.m_Pos.get_z();
    return true;
}

// The segment from `start` to `distance` along `dir`.
static inline CollisionSegment MakeSegment(const math::Vec3& start, const math::Vec3& dir, f32 distance) {
    CollisionSegment segment;
    segment.m_Start._v = nn::util::neon::VectorZeroW(start._v);
    math::Vec3 offset;
    offset = dir * distance;
    segment.m_End = start + offset;
    // FAKE: the copy of m_End onto itself keeps main's second clear of W on the end point.
    segment.m_End = math::Vec3(segment.m_End);
    return segment;
}

// The same up to `*distance` away, which then gets the distance to the hit.
static inline bool HitCheckVec(f32 x, f32 y, f32 z, f32 dx, f32 dy, f32 dz, f32* hitX, f32* hitY,
                               f32* hitZ, f32* distance) {
    math::Vec3 start(x, y, z);
    math::Vec3 dir(dx, dy, dz);
    f32 length = math::Vec3Static::Distance(math::Vec3::Zero(), dir);
    if (length * length == 0.0f) {
        return false;
    }
    CollisionSegment segment = MakeSegment(start, dir, *distance);
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    *distance = result.m_Distance;
    *hitX = result.m_Hit.m_Pos.get_x();
    *hitY = result.m_Hit.m_Pos.get_y();
    *hitZ = result.m_Hit.m_Pos.get_z();
    return true;
}

// The same, with the position as a vector.
static inline bool HitCheckVec(f32 x, f32 y, f32 z, f32 dx, f32 dy, f32 dz, math::Vec3* hit, f32* distance) {
    math::Vec3 start(x, y, z);
    math::Vec3 dir(dx, dy, dz);
    f32 length = math::Vec3Static::Distance(math::Vec3::Zero(), dir);
    if (length * length == 0.0f) {
        return false;
    }
    CollisionSegment segment = MakeSegment(start, dir, *distance);
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    *distance = result.m_Distance;
    *hit = result.m_Hit.m_Pos;
    return true;
}

// Sets up the swarm: the conductor's and the waitress's places and three fixed ones, the
// animations of the entries, and each part at its place (60, 60, 30, 60 and 30 parts, the rest
// scattered), dropped onto the floor; the parts of a passenger already rescued are gone.
// 0x7100a61280
void rsh_05::prepareCrowd() {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    g_Moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    std::memset(g_Moamoa, 0, sizeof(Moamoa));
    // FAKE: main stores the index first (docs/FAKES.md).
    g_Moamoa->m_Se.Invalidate();
    math::Vec3 conductor =
        wld::fld::npc::GetHandle("車掌", wld::fld::npc::NpcHandle()).operator->()->m_Position;
    g_Moamoa->m_Places[0] = conductor;
    math::Vec3 waitress =
        wld::fld::npc::GetHandle("ウェイトレス", wld::fld::npc::NpcHandle()).operator->()->m_Position;
    Moamoa* moamoa = g_Moamoa;
    moamoa->m_Places[1] = waitress;
    moamoa->m_Places[2] = math::Vec3(-53.0f, 6.5f, 0.5f);
    moamoa->m_Places[3] = math::Vec3(-45.4f, 0.0f, -3.85f);
    moamoa->m_Places[4] = math::Vec3(-27.5f, 0.0f, 9.14f);
    moamoa->m_PlaceZero = math::Vec3(0.0f, 0.0f, 0.0f);
    moamoa->m_TargetCounts[0] = 0;
    moamoa->m_TargetCounts[1] = 0;
    moamoa->m_PartCount = wld::fld::nannpc::GetMassWork().num;
    g_Moamoa->m_Parts = static_cast<MoamoaPart*>(g_ScriptAllocator.Allocate(moamoa->m_PartCount * sizeof(MoamoaPart), 0x20));
    moamoa = g_Moamoa;
    std::memset(moamoa->m_Parts, 0, moamoa->m_PartCount * sizeof(MoamoaPart));

    // The animations: one per run of entries with the same character and animation.
    {
        char chr[32];
        chr[0] = '\0';
        char anim[32];
        anim[0] = '\0';
        moamoa->m_AnimNum = -1;
        s32 first;
        s32 i = 0;
        const wld::fld::nannpc::Entry* entry = s_CrowdEntries;
        do {
            if (std::strcmp(entry->chr, chr) != 0) {
                std::strcpy(chr, entry->chr);
                anim[0] = '\0';
            }
            if (std::strcmp(entry->anime, anim) != 0) {
                first = i;
                std::strcpy(anim, entry->anime);
                moamoa->m_AnimNum++;
            }
            std::strcpy(moamoa->m_Anims[moamoa->m_AnimNum].m_Chr, chr);
            std::strcpy(moamoa->m_Anims[moamoa->m_AnimNum].m_Anim, anim);
            moamoa->m_Anims[moamoa->m_AnimNum].m_First = first;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Num = i + 1 - first;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Frames = entry->frame;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Loop = 1;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Loop = anim[0] != 'J';
            entry++;
            i++;
        } while (entry->chr != nullptr);
    }
    moamoa->m_AnimNum++;

    if (moamoa->m_PartCount > 0) {
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
        MoamoaPart* part = moamoa->m_Parts;
        u32 i = 0;
        do {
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
            } else {
                SetPartKindAnim(part, "N_WaitC1");
                npc->flags |= 3;
                npc->mtx = math::Mtx43::Identity();
                f32 z;
                if (part->m_Group < 5) {
                    const math::Vec3* places = g_Moamoa->m_Places;
                    npc->pos.set_x(places[part->m_Group].get_x());
                    npc->pos.set_y(0.0f);
                    z = places[part->m_Group].get_z();
                } else {
                    npc->pos.set_x(RandRange(-53.0f, 0.0f));
                    npc->pos.set_y(0.0f);
                    z = RandRange(-3.0f, 15.0f);
                }
                npc->pos.set_z(z);
                // Drop it onto the floor below.
                f32 floorX, floorY, floorZ;
                if (HitCheckVec(npc->pos.get_x(), npc->pos.get_y() + 10.0f, npc->pos.get_z(), 0.0f, -1.0f, 0.0f,
                                &floorX, &floorY, &floorZ)) {
                    npc->pos.set_y(floorY);
                }
            }
            i++;
            npc++;
            part++;
        } while (static_cast<s32>(i) < g_Moamoa->m_PartCount);
    }
    g_Moamoa->m_Nearest = 0;
    g_Moamoa->m_UnkA0c = 0;
}

// Sends `part` (crowd NPC `npc`) jumping to (x, y, z) at `speed` a frame (scaled to the
// distance) under `gravity`, then to step `next`; with `ground`, the goal is first dropped onto
// the floor (from 7.5 or 10.5 above, by z) and kept a unit from the walls on -x, +x and -z, and a
// goal 3 to 6 below lowers the speed and raises the gravity a little.
// 0x7100a66600
static void MoamoaJumpSet(wld::fld::nannpc::MassNpc* npc, rsh_05::MoamoaPart* part, f32 x, f32 y, f32 z, f32 speed,
                          f32 gravity, s32 next, s32 ground) {
    f32 dist = DistXZ(npc->pos, x, z);
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (ground) {
        f32 above = z < 7.0f ? 10.5f : 7.5f;
        f32 hitX, hitY, hitZ;
        f32 reach = 1000000.0f;
        if (HitCheckVec(x, y + above, z, 0.0f, -1.0f, 0.0f, &hitX, &hitY, &hitZ, &reach)) {
            f32 drop = std::fabs(y - hitY);
            if (!(drop > 6.0f) && drop > 3.0f) {
                speed -= 0.01f;
                gravity += 0.01f;
            }
            y = hitY;
            // Keep a unit from the walls. Each test reaches as far as the last hit was away.
            if (HitCheckVec(x, y + 1.0f, z, -1.0f, 0.0f, 0.0f, &hitX, &hitY, &hitZ, &reach) && reach < 1.0f) {
                x = hitX + 1.0f;
            }
            if (HitCheckVec(x, y + 1.0f, z, 1.0f, 0.0f, 0.0f, &hitX, &hitY, &hitZ, &reach) && reach < 1.0f) {
                x = hitX - 1.0f;
            }
            math::Vec3 hit;
            if (HitCheckVec(x, y + 1.0f, z, 0.0f, 0.0f, -1.0f, &hit, &reach) && reach < 1.0f) {
                z = hit.get_z() + 1.0f;
            }
        }
    }
    f32 newDist = DistXZ(npc->pos, x, z);
    math::Vec3 start = npc->pos;
    part->m_JumpStart = start;
    part->m_JumpGoal = math::Vec3(x, y, z);
    f32 dir;
    f32 time;
    if (newDist >= 0.0001 && dist >= 0.0001f) {
        part->m_JumpSpeed = speed * (newDist / dist);
        part->m_JumpGravity = gravity;
        f32 rise = y - npc->pos.get_y();
        f32 length = DistXZ(npc->pos, x, z);
        dir = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), part->m_JumpGoal.get_x(), part->m_JumpGoal.get_z());
        time = length / part->m_JumpSpeed;
        part->m_JumpVy = time * part->m_JumpGravity * 0.5f + rise / time;
    } else {
        part->m_JumpSpeed = 0.0f;
        part->m_JumpGravity = gravity;
        f32 rise = y - npc->pos.get_y();
        dir = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), part->m_JumpGoal.get_x(), part->m_JumpGoal.get_z());
        time = dist / speed;
        part->m_JumpVy = gravity * time * 0.5f + rise / time;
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
// FAKE: noinline (docs/FAKES.md): main calls it out of line from updateCrowd and
// MoamoaKouraHitCheck; ThinLTO inlines it into updateCrowd otherwise.
// 0x7100a67030
__attribute__((noinline)) static void PlayFlyOffSe(const math::Vec3& pos) {
    s32 hits = rsh_05::g_Moamoa->m_FrameHits;
    if (hits < 2) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_1", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (hits == 2) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_2", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (hits < 5) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_3", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (hits < 8) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_4", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (hits < 11) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_5", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_6", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    }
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

// `deg` in radians.
static inline f32 DegToRad(f32 deg) { return deg * 6.2831855f / 360.0f; }

// Whether the context of `handle` is running.
static inline bool IsRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == 1;
}

// Whether the shape is switched on, with its owner.
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || (shape->m_Owner->m_Enabled && shape->m_Owner->m_Active)) && shape->m_Enabled &&
           shape->m_Active;
}

// The table the field's octant arctangent scales by (0x7100d18094).
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

static inline s32 OctantRoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

// The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field
// uses where it reads Mario's move.
static inline f32 MoveAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        angle *= g_AtanOctantTable[OctantRoundToInt(angle + angle)];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    angle *= g_AtanOctantTable[OctantRoundToInt(angle + angle)];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

// Counts a hit on `part` at its target.
static inline void CountTargetHit(rsh_05::Moamoa* moamoa, const rsh_05::MoamoaPart* part) {
    if (part->m_Group == 0) {
        moamoa->m_TargetCounts[0]++;
    }
    if (part->m_Group == 1) {
        moamoa->m_TargetCounts[1]++;
    }
}

// Knocks `part` away.
static inline void KnockAway(rsh_05::MoamoaPart* part) {
    part->m_Flags |= rsh_05::MOAMOA_PART_FLAG_HIT;
    part->m_State = rsh_05::MOAMOA_PART_STATE_HIT;
}

// The map's script.
static inline as::ScriptHandle GetMapScript() {
    return wld::fld::g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<wld::res::ResScript>()->getScript();
}

// Runs the map script's event `decl` (one of the targets' escapes).
static inline void RunEscape(const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext("rsh_05", GetMapScript(), decl, 0, 0x8000, 2);
    as::g_Manager->executeContext(context);
}

// The swarm's frame: the time Mario has stood still, the partner's gust, the escapes of the
// targets once hit enough, the swarm leaving once both are off; then each part: Mario's and the
// partner's hits, Mario pushed out of it, its step, kept within the room; the animations, the
// fly-off sounds and the pad's shake.
// 0x7100a619f0
void rsh_05::updateCrowd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    mario->m_MovePowerForPaperModeGame = false;
    mario->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
    // The time Mario has stood still, up to 1000.
    if (mario->isState(wld::fld::player::STATE_STAY)) {
        s32 step = static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        s16 time = g_Moamoa->m_StayTime + step;
        g_Moamoa->m_StayTime = time < 1000 ? time : 1000;
    } else {
        g_Moamoa->m_StayTime = 0;
    }
    // FAKE: branch weight (docs/FAKES.md): main hoists the 5 nn::util SinEst/CosEst GOT loads before cbz party.
    if (__builtin_expect(party != nullptr, 1)) {
        if (party->m_PartyMemberType == 6) {
            // Either of the partner's two contexts is running.
            bool running = IsRunning(party->m_Command);
            running |= IsRunning(party->m_CancelAction);
            Moamoa* moamoa = g_Moamoa;
            if ((wld::fld::player::g_Manager->find("mario")->m_Flags->action & 0xa00) != 0 || running) {
                moamoa->m_Flags |= 0x10;
            } else {
                moamoa->m_Flags &= ~0x10;
            }
        }
        Moamoa* moamoa = g_Moamoa;
        moamoa->m_HammerHit = false;
        moamoa->m_PartnerHit = false;
        moamoa->m_WindDir = -1.0f;
        moamoa->m_WindPower = -0.1f;
        // FAKE: branch weight (docs/FAKES.md): main expects party->m_PartyMemberType == 5 in the wind prologue.
        if (__builtin_expect(party->m_PartyMemberType == 5, 1)) {
            if (IsShapeOn(reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("wind_hit"))) {
                math::Vec3 pos = party->m_Position;
                collision::hit::ShapeObj* wind =
                    reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("wind_hit");
                wind->MarkChanged();
                pos = pos + wind->GetShape<collision::shape::OBB>().GetCenter();
                f32 dir = party->m_Direction.isLeft() ? 270.0f : 90.0f;
                moamoa = g_Moamoa;
                wld::fld::party::Manager* partyManager = wld::fld::party::g_Manager;
                moamoa->m_WindDir = dir;
                f32 power = partyManager->m_CloudWindTime / partyManager->m_CloudWindTimeMax * 0.8f + 0.2f;
                if (power > partyManager->m_CloudWindPowerMax) {
                    power = partyManager->m_CloudWindPowerMax;
                }
                power *= 12.0f;
                moamoa->m_WindPower = power;
                f32 rad = DegToRad(dir);
                moamoa->m_WindPos.set_x(pos.get_x() + power * nn::util::SinEst(rad));
                moamoa->m_WindPos.set_y(0.0f);
                moamoa->m_WindPos.set_z(pos.get_z() - power * nn::util::CosEst(rad));
                math::MoveDir(moamoa->m_WindPos, -9.0f, dir);
            }
        }
    }

    // A target hit more than 50 times gives up its place to the other and escapes.
    if (mario->canAct()) {
        Moamoa* moamoa = g_Moamoa;
        if (moamoa->m_TargetCounts[0] > 50) {
            moamoa->m_Places[0] = moamoa->m_Places[1];
            if ((moamoa->m_Flags & MOAMOAWORK_FLAG_Target0Off) == 0) {
                moamoa->m_Flags |= MOAMOAWORK_FLAG_Target0Off;
                RunEscape("void rsh_05::evt_moamoa_escape0()");
                moamoa = g_Moamoa;
            }
        }
        if (moamoa->m_TargetCounts[1] > 50) {
            moamoa->m_Places[1] = moamoa->m_Places[0];
            if ((moamoa->m_Flags & MOAMOAWORK_FLAG_Target1Off) == 0) {
                moamoa->m_Flags |= MOAMOAWORK_FLAG_Target1Off;
                RunEscape("void rsh_05::evt_moamoa_escape1()");
            }
        }
    }

    // Both off: the swarm leaves to the left, the sound of it at the part nearest to (5, 0).
    if ((~g_Moamoa->m_Flags & (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) == 0) {
        Moamoa* moamoa = g_Moamoa;
        if (moamoa->m_PartCount > 0) {
            MoamoaPart* part = moamoa->m_Parts;
            wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
            f32 best = 200.0f;
            for (s32 i = 0; i < moamoa->m_PartCount; i++, part++, npc++) {
                if (part->m_Flags & MOAMOA_PART_FLAG_STOMPED) {
                    continue;
                }
                if (part->m_Flags & MOAMOA_PART_FLAG_LEAVE) {
                    break;
                }
                f32 distance = DistXZ(npc->pos, 5.0f, 0.0f);
                moamoa = g_Moamoa;
                if (distance < best) {
                    moamoa->m_Nearest = i;
                    best = distance;
                }
                part->m_State = MOAMOA_PART_STATE_SPIN;
                part->m_StateTimer = 0.0f;
                part->m_Flags |= MOAMOA_PART_FLAG_LEAVE;
            }
        }
        if (moamoa->m_EscapeContext.get() == nullptr) {
            as::ContextHandle context =
                as::g_Manager->createNamedContext("rsh_05", GetMapScript(), "void rsh_05::evt_moamoa_escape()", 0, 0x8000, 2);
            moamoa = g_Moamoa;
            moamoa->m_EscapeContext = context;
            as::g_Manager->executeContext(context);
            moamoa = g_Moamoa;
        }
        s32 nearest = moamoa->m_Nearest;
        math::Vec3 pos = wld::fld::nannpc::GetMassWork().table[nearest].pos;
        if (!moamoa->m_Se.isValid()) {
            if (pos.get_x() > -55.0f) {
                g_Moamoa->m_Se = snd::se::PlayPos("", "SE_EVT_rsh_MOA_Leave",
                                                  snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()), snd::Fade(0.0f),
                                                  0.0f, 1.0f);
            }
        } else if (!(pos.get_x() > -55.0f)) {
            snd::se::Stop(g_Moamoa->m_Se, snd::Fade(0.0f));
        } else {
            snd::se::SetPos(g_Moamoa->m_Se, snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()));
        }
    }

    Moamoa* moamoa = g_Moamoa;
    math::Vec3 marioPos = mario->m_Position;
    s32 count = moamoa->m_PartCount;
    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    moamoa->m_FrameHits = 0;
    // Whether a part pushes Mario this frame.
    bool touching = false;
    if (count > 0) {
        s32 stop = 0;
        for (u32 i = 0;;) {
            moamoa = g_Moamoa;
            math::Vec3 toPart = npc->pos - marioPos;
            moamoa->m_MarioDir = wld::AngleABf(0.0f, 0.0f, toPart.get_x(), toPart.get_z());
            math::Vec3 d = npc->pos - marioPos;
            moamoa->m_MarioDist = std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());

            // Mario's and the partner's hits; after some hits the rest of the parts wait a frame.
            // The groups 2 to 4 take only every other part; none is hit while Mario stands in
            // the gap (-37.5 < x < -19.5, -6 < z < 3.5).
            if ((moamoa->m_Flags & 1) != 0 && ((moamoa->m_Flags & 4) != 0 || stop != 0) == false) {
                if ((part->m_Flags & MOAMOA_PART_FLAG_NO_PUSH) == 0) {
                    u16 group = part->m_Group;
                    if (group == 0 || group == 1 || group == 5 || (static_cast<u16>(group - 2) < 3 && (i & 1) != 0)) {
                        wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
                        math::Vec3 playerPos = player->m_Position;
                        f32 px = playerPos.get_x();
                        f32 py = playerPos.get_y();
                        f32 pz = playerPos.get_z();
                        f32 width = player->m_HitWidth;
                        f32 height = player->m_HitHeight;
                        wld::fld::party::Party* partner = wld::fld::g_Manager->m_PartyManager->m_Following;
                        if (!(px > -37.5f && px < -19.5f && pz > -6.0f && pz < 3.5f) && partner != nullptr) {
                        // The partner's bomb.
                        if (partner->m_PartyMemberType == 3) {
                            collision::object::ObjRoot* partnerRoot =
                                reinterpret_cast<collision::object::ObjRoot*>(partner->m_HitShape);
                            if (IsShapeOn(partnerRoot->FindShape("blast_hit"))) {
                                f32 distance = (partner->m_Position - npc->pos).Length();
                                if (std::isnan(distance)) {
                                    distance = 0.0f;
                                }
                                if (distance < 5.0f) {
                                    moamoa = g_Moamoa;
                                    moamoa->m_PartnerHit = true;
                                    KnockAway(part);
                                    moamoa->m_HitCount++;
                                    moamoa->m_FrameHits++;
                                    CountTargetHit(moamoa, part);
                                    SetPartKindAnim(part, "N_DamageA1");
                                    stop = 0;
                                    goto hit;
                                }
                            }
                        }
                        f32 y = npc->pos.get_y();
                        // FAKE: branch weight (docs/FAKES.md): main falls through into hit checks (b.gt -> stop=0).
                        if (__builtin_expect_with_probability(!(py > y + 2.0f) && !(y > py + height), 1, 0.80)) {
                            // Mario jumps on it.
                            if (DistXZ(playerPos, npc->pos) < (width + 2.0f) * 0.5f) {
                                math::Vec3 at = npc->pos;
                                if (py > y + 1.0f && (player->m_StatusFlags & 1) == 0 &&
                                    player->m_SystemCtrl->riseSpeed <= 0.0f &&
                                    !player->isState(wld::fld::player::STATE_HIP_ATTACK) && g_Moamoa->m_JumpCount < 2 &&
                                    // FAKE: branch weight (docs/FAKES.md): main lays out the stomp-success block cold at +0x459c.
                                    __builtin_expect(!IsRunning(g_Moamoa->m_JumpContext), 0)) {
                                        moamoa = g_Moamoa;
                                        if (player->m_Pera->m_Type != wld::chr::PERA_ROLL && !player->isYoshiRide()) {
                                            moamoa->m_StampPos = at;
                                            as::ScriptHandle script =
                                                wld::fld::g_Manager->m_GmapManager->getGmap()->getScript();
                                            moamoa->m_JumpContext = as::g_Manager->createNamedContext(
                                                "moamoa_jump", script, "void rsh::moamoa_hit_jump()", 0, 0x8000, 2);
                                            moamoa = g_Moamoa;
                                        }
                                        moamoa->m_JumpCount++;
                                        part->m_Flags |= MOAMOA_PART_FLAG_STOMPED;
                                        part->m_State = MOAMOA_PART_STATE_STOMPED;
                                        moamoa->m_HitCount++;
                                        CountTargetHit(moamoa, part);
                                        SetPartKindAnim(part, "N_DamageA1");
                                        stop = 1;
                                        goto hit;
                                }
                            }
                            moamoa = g_Moamoa;
                            if (!IsRunning(moamoa->m_JumpContext) && (player->m_StatusFlags & 6) == 0) {
                                moamoa->m_JumpCount = 0;
                            }
                            // The hammer's head.
                            if (IsShapeOn(reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)
                                              ->FindShape("hammer_impact")) &&
                                (player->m_Flags->action & 2) != 0) {
                                if (DistXZ(player->m_SystemCtrl->hammerHeadPos, npc->pos) < 3.5f) {
                                    KnockAway(part);
                                    moamoa = g_Moamoa;
                                    moamoa->m_HitCount++;
                                    moamoa->m_FrameHits++;
                                    CountTargetHit(moamoa, part);
                                    SetPartKindAnim(part, "N_DamageA1");
                                    stop = moamoa->m_FrameHits > 9;
                                    goto hit;
                                }
                            }
                            // The spinning hammer.
                            if (IsShapeOn(reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)
                                              ->FindShape("hammer_kaiten"))) {
                                if (DistXZ(playerPos, npc->pos) < 6.5f) {
                                    moamoa = g_Moamoa;
                                    moamoa->m_PartnerHit = true;
                                    KnockAway(part);
                                    moamoa->m_HitCount++;
                                    moamoa->m_FrameHits++;
                                    CountTargetHit(moamoa, part);
                                    SetPartKindAnim(part, "N_DamageA1");
                                    stop = 0;
                                    goto hit;
                                }
                            }
                            // The partner's shell.
                            if (partner->m_PartyMemberType == 2) {
                                collision::object::ObjRoot* partnerRoot =
                                    reinterpret_cast<collision::object::ObjRoot*>(partner->m_HitShape);
                                if (IsShapeOn(partnerRoot->FindShape("koura_hit"))) {
                                    f32 distance = (partner->m_Position - npc->pos).Length();
                                    if (std::isnan(distance)) {
                                        distance = 0.0f;
                                    }
                                    if (distance < 3.0f) {
                                        math::Vec3 pos = npc->pos;
                                        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_1",
                                                         snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                                                         snd::Fade(0.0f), 0.0f, 1.0f);
                                        KnockAway(part);
                                        moamoa = g_Moamoa;
                                        moamoa->m_HitCount++;
                                        moamoa->m_FrameHits++;
                                        CountTargetHit(moamoa, part);
                                        SetPartKindAnim(part, "N_DamageA1");
                                        stop = 1;
                                        goto hit;
                                    }
                                }
                            }
                            // The partner's gust.
                            if (g_Moamoa->m_WindDir >= 0.0f) {
                                f32 distance =
                                    (g_Moamoa->m_WindPos - math::Vec3(npc->pos.get_x(), 0.0f, npc->pos.get_z())).Length();
                                if (std::isnan(distance)) {
                                    distance = 0.0f;
                                }
                                // FAKE: branch weight (docs/FAKES.md): main keeps wind PlayPos before hit: (+0x14a4) and hit: (+0x1658) before wind SetPartKindAnim.
                                if (__builtin_expect_with_probability(distance < 8.0f, 0, 0.70)) {
                                    math::Vec3 pos = npc->pos;
                                    snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_CLDA",
                                                     snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                                                     snd::Fade(0.0f), 0.0f, 1.0f);
                                    moamoa = g_Moamoa;
                                    f32 dir = (moamoa->m_WindDir + moamoa->m_MarioDir) * 0.5f;
                                    part->m_JumpGoal = math::Vec3(0.0f, 0.0f, 0.0f);
                                    part->m_Flags |= MOAMOA_PART_FLAG_BLOWN;
                                    part->m_State = MOAMOA_PART_STATE_FLY;
                                    f32 speed = RandRange(0.01f, 0.02f);
                                    f32 rad = DegToRad(dir);
                                    part->m_JumpVy = speed * nn::util::SinEst(rad);
                                    part->m_JumpSpeed = RandRange(0.003f, 0.006f);
                                    moamoa = g_Moamoa;
                                    part->m_JumpTimer = 0.0f;
                                    part->m_JumpTime = 120.0f;
                                    part->m_JumpGravity = speed * -nn::util::CosEst(rad);
                                    moamoa->m_HitCount++;
                                    CountTargetHit(moamoa, part);
                                    SetPartKindAnim(part, "N_DamageA1");
                                    stop = 1;
                                    goto hit;
                                }
                            }
                        }
                    }
                    }
                }
                stop = 0;
            }
        hit:
            // Mario is pushed out of the part, unless something else moves him.
            if ((g_Moamoa->m_Flags & 1) != 0 && (part->m_Flags & MOAMOA_PART_FLAG_NO_PUSH) == 0) {
                wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
                math::Vec3 power = player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == wld::chr::PERA_SLIT
                                       ? math::Vec3(0.0f, 0.0f, 0.0f)
                                       : player->m_MovePower;
                f32 px = player->m_Position.get_x();
                f32 py = player->m_Position.get_y();
                f32 pz = player->m_Position.get_z();
                f32 width = player->m_HitWidth;
                f32 height = player->m_HitHeight;
                if (!(math::Vec3Static::Distance(math::Vec3Static::Zero(), power) > 0.0f) &&
                    !IsRunning(g_Moamoa->m_JumpContext)) {
                    f32 y = npc->pos.get_y();
                    if (!(y > py + height) && (g_Moamoa->m_Flags & 0x10) == 0) {
                        math::Vec3 from(px, y, pz);
                        f32 radius = (width + 2.0f) * 0.5f;
                        if (math::Vec3Static::Distance(from, math::Vec3(npc->pos.get_x(), y, npc->pos.get_z())) < radius) {
                            npc->pos.set_x(part->m_LastX);
                            npc->pos.set_z(part->m_LastZ);
                            f32 lastX = npc->pos.get_x();
                            f32 lastZ = npc->pos.get_z();
                            f32 distance = math::Vec3Static::Distance(from, math::Vec3(lastX, y, lastZ));
                            if (distance < radius) {
                                f32 dir = wld::AngleABf(0.0f, 0.0f, lastX - px, lastZ - pz);
                                f32 moveDir = MoveAngle(player->m_MoveVec.get_x(), player->m_MoveVec.get_z());
                                f32 near = moveDir;
                                if (std::fabs(moveDir - dir) >= 180.0f) {
                                    if (moveDir < dir) {
                                        near = moveDir + 360.0f;
                                    } else {
                                        near = moveDir - 360.0f;
                                    }
                                }
                                f32 mx;
                                f32 mz;
                                if (std::fabs(near - dir) >= 40.0f) {
                                    f32 rad = DegToRad(dir);
                                    mx = (lastX - radius * nn::util::SinEst(rad)) - px;
                                    mz = (lastZ + radius * nn::util::CosEst(rad)) - pz;
                                } else {
                                    f32 rad = DegToRad(moveDir);
                                    mx = (radius - distance) * nn::util::SinEst(rad) * -1.0f;
                                    mz = (radius - distance) * nn::util::CosEst(rad);
                                }
                                math::Vec3 push = math::Vec3Static::Normalize(math::Vec3(mx, 0.0f, mz));
                                f32 step = pouch::g_PouchData->fieldTimeStep;
                                if (math::Vec3Static::Distance(math::Vec3Static::Zero(), push) > step * 0.2f) {
                                    push = math::Vec3Static::Normalize(push) * 0.2f * step;
                                }
                                // FAKE: branch weight (docs/FAKES.md): main emits fcmp/fccmp/b.vs instead of bic select.
                                math::Vec3 move = __builtin_expect(std::isnan(push.get_x()) || std::isnan(push.get_z()), 0)
                                                      ? math::Vec3(0.0f, 0.0f, 0.0f)
                                                      : (push.set_y(0.0f), push);
                                player->m_MovePowerForPaperModeGame = false;
                                player->m_MovePower = move;
                            }
                        }
                    }
                }
            }
            // The parts hop beside Mario within 5, else about their place.
            if ((g_Moamoa->m_Flags & 1) != 0 && (part->m_Flags & MOAMOA_PART_FLAG_NO_NEAR) == 0) {
                if (g_Moamoa->m_MarioDist < 5.0f) {
                    if ((part->m_Flags & MOAMOA_PART_FLAG_JUMP) == 0) {
                        part->m_State = MOAMOA_PART_STATE_NEAR;
                    } else {
                        part->m_JumpNextState = MOAMOA_PART_STATE_NEAR;
                    }
                } else {
                    if ((part->m_Flags & MOAMOA_PART_FLAG_JUMP) == 0) {
                        part->m_State = MOAMOA_PART_STATE_IDLE;
                    } else {
                        part->m_JumpNextState = MOAMOA_PART_STATE_IDLE;
                    }
                }
            }
            // One part a frame draws a number it does not use.
            if ((g_Moamoa->m_Flags & 1) != 0 && (part->m_Flags & MOAMOA_PART_FLAG_NO_DRAW) == 0 &&
                i == static_cast<u32>(pouch::g_PouchData->vCount) % static_cast<u32>(g_Moamoa->m_PartCount)) {
                std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine);
            }

            switch (part->m_State) {
            case MOAMOA_PART_STATE_IDLE:
                if (part->m_Group > 4) {
                    f32 rad = DegToRad(RandRange(0.0f, 360.0f));
                    f32 y = npc->pos.get_y();
                    f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 0.5f;
                    f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -0.5f;
                    f32 speed = RandRange(0.03f, 0.05f);
                    f32 gravity = RandRange(0.05f, 0.08f);
                    MoamoaJumpSet(npc, part, x, y, z, speed, gravity, part->m_State, true);
                    part->m_Flags &= ~MOAMOA_PART_FLAG_HOP;
                } else {
                    // A hop toward a random point within 5 of its place.
                    f32 rad = RandRange(0.0f, 6.2831855f);
                    f32 r = RandRange(0.0f, 5.0f);
                    const math::Vec3& place = g_Moamoa->m_Places[part->m_Group];
                    f32 tx = place.get_x() + r * nn::util::SinEst(rad);
                    f32 tz = place.get_z() - r * nn::util::CosEst(rad);
                    math::Vec3 from = npc->pos;
                    f32 dir = wld::AngleABf(0.0f, 0.0f, tx - from.get_x(), tz - npc->pos.get_z());
                    f32 hop = DegToRad(dir);
                    f32 x = from.get_x() + nn::util::SinEst(hop) * 1.5f;
                    f32 z = npc->pos.get_z() + nn::util::CosEst(hop) * -1.5f;
                    f32 speed = RandRange(0.15f, 0.3f);
                    f32 gravity = RandRange(0.08f, 0.2f);
                    if (part->m_Group == 4) {
                        z = std::fmax(z, 8.4f);
                    }
                    if (part->m_Group == 3) {
                        x = std::fmin(std::fmax(x, -48.4f), -42.8f);
                    }
                    touching |= g_Moamoa->m_MarioDist < std::fabs(nn::util::CosEst(nn::util::DegreeToRadian(dir))) * 2.5f;
                    MoamoaJumpSet(npc, part, x, from.get_y(), z, speed, gravity, part->m_State, true);
                    part->m_Flags |= MOAMOA_PART_FLAG_HOP;
                }
                break;
            case MOAMOA_PART_STATE_NEAR: {
                f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f));
                f32 y = npc->pos.get_y();
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f;
                touching |= g_Moamoa->m_MarioDist < 4.0f;
                s32 next = g_Moamoa->m_MarioDist < 10.0f ? part->m_State : MOAMOA_PART_STATE_IDLE;
                MoamoaJumpSet(npc, part, x, y, z, 0.1f, 0.04f, next, true);
                break;
            }
            case MOAMOA_PART_STATE_AWAY: {
                f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f) + 180.0f);
                f32 y = npc->pos.get_y();
                f32 z = npc->pos.get_z();
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                s32 next = g_Moamoa->m_MarioDist < 10.0f ? part->m_State : MOAMOA_PART_STATE_IDLE;
                MoamoaJumpSet(npc, part, x, y, z, 0.2f, 0.08f, next, true);
                break;
            }
            case MOAMOA_PART_STATE_JUMP: {
                f32 timer = part->m_JumpTimer;
                f32 t = timer / part->m_JumpTime;
                npc->pos = math::Vec3((1.0f - t) * part->m_JumpStart.get_x() + t * part->m_JumpGoal.get_x(),
                                      part->m_JumpStart.get_y() + timer * part->m_JumpVy +
                                          timer * timer * part->m_JumpGravity * -0.5f,
                                      (1.0f - t) * part->m_JumpStart.get_z() + t * part->m_JumpGoal.get_z());
                part->m_JumpTimer += pouch::g_PouchData->fieldTimeStep * 0.8f;
                if (part->m_JumpTime < part->m_JumpTimer) {
                    npc->pos = part->m_JumpGoal;
                    part->m_Flags &= ~MOAMOA_PART_FLAG_JUMP;
                    npc->flags &= ~0x10u;
                    part->m_StateTimer = 0.0f;
                    part->m_State++;
                }
                break;
            }
            case MOAMOA_PART_STATE_LAND:
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer > 4.0f) {
                    part->m_State = part->m_JumpNextState;
                }
                break;
            case MOAMOA_PART_STATE_SPIN:
                if (part->m_StateTimer < 30.0f) {
                    math::Mtx43 rot;
                    rot.SetRotateAxis('y', 12.0f);
                    npc->flags &= ~2u;
                    npc->mtx = rot * npc->mtx;
                    part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                    break;
                }
                npc->flags |= 2;
                part->m_StateTimer =
                    static_cast<s16>(std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine) % 30);
                part->m_State++;
                break;
            case MOAMOA_PART_STATE_WAIT:
                part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 0.0f) {
                    part->m_StateTimer = 0.0f;
                    part->m_State++;
                }
                break;
            case MOAMOA_PART_STATE_HIDDEN:
            case MOAMOA_PART_STATE_BLOWN + 1:
                part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 0.0f) {
                    part->m_State++;
                }
                break;
            case MOAMOA_PART_STATE_GO: {
                f32 gx = -51.5f - npc->pos.get_x();
                f32 gz = 0.0f - npc->pos.get_z();
                f32 distance = std::sqrt(gx * gx + gz * gz);
                f32 dir = wld::AngleABf(0.0f, 0.0f, -51.5f - npc->pos.get_x(), 0.0f - npc->pos.get_z());
                f32 turn = RandRange(-45.0f, 45.0f);
                if (distance > 0.6f && npc->pos.get_y() < 6.0f) {
                    f32 rad = DegToRad(dir + turn);
                    f32 y = npc->pos.get_y();
                    f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                    f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -3.0f;
                    MoamoaJumpSet(npc, part, x, y, z, 0.6f, 0.2f, part->m_State, true);
                } else {
                    part->m_State++;
                }
                break;
            }
            case MOAMOA_PART_STATE_GO_OUT: {
                if (!(npc->pos.get_x() > -59.0f)) {
                    part->m_State = MOAMOA_PART_STATE_GONE;
                    break;
                }
                f32 dir = wld::AngleABf(0.0f, 0.0f, -59.0f - npc->pos.get_x(), 0.0f - npc->pos.get_z());
                f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                f32 y = npc->pos.get_y();
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -3.0f;
                MoamoaJumpSet(npc, part, x, y, z, 0.6f, 0.2f, part->m_State, true);
                break;
            }
            case MOAMOA_PART_STATE_STOMPED:
            case MOAMOA_PART_STATE_STOMPED + 1:
            case MOAMOA_PART_STATE_STOMPED + 2: {
                f32 fromX = marioPos.get_x();
                f32 fromZ = marioPos.get_z();
                if ((part->m_Flags & MOAMOA_PART_FLAG_HOP) != 0) {
                    fromX = g_Moamoa->m_Places[part->m_Group].get_x();
                    fromZ = g_Moamoa->m_Places[part->m_Group].get_z();
                }
                f32 dir = wld::AngleABf(0.0f, 0.0f, npc->pos.get_x() - fromX, npc->pos.get_z() - fromZ);
                f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                f32 y = npc->pos.get_y();
                s32 next = part->m_State + 1;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f;
                MoamoaJumpSet(npc, part, x, y, z, 0.1f, 0.1f, next, true);
                break;
            }
            case MOAMOA_PART_STATE_SHRINK:
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 30.0f) {
                    npc->scale.set_y(npc->scale.get_y() * 0.9f * 0.9f);
                    break;
                }
                npc->scale = math::Vec3(0.0f, 0.0f, 0.0f);
                part->m_State = MOAMOA_PART_STATE_RETURN;
                break;
            case MOAMOA_PART_STATE_HIT: {
                f32 rad = DegToRad(RandRange(135.0f, 225.0f));
                f32 dist = RandRange(30.0f, 50.0f);
                f32 x = npc->pos.get_x() + dist * nn::util::SinEst(rad);
                f32 z = npc->pos.get_z() - dist * nn::util::CosEst(rad);
                f32 speed = RandRange(0.5f, 0.6f);
                f32 gravity = RandRange(0.02f, 0.03f);
                MoamoaJumpSet(npc, part, x, -10.0f, z, speed, gravity, MOAMOA_PART_STATE_RETURN, false);
                break;
            }
            case MOAMOA_PART_STATE_FLY: {
                part->m_JumpTimer += pouch::g_PouchData->fieldTimeStep;
                if (part->m_JumpTimer < part->m_JumpTime) {
                    part->m_JumpGoal.set_x(part->m_JumpGoal.get_x() +
                                           part->m_JumpVy * pouch::g_PouchData->fieldTimeStep);
                    part->m_JumpGoal.set_y(part->m_JumpGoal.get_y() +
                                           part->m_JumpSpeed * pouch::g_PouchData->fieldTimeStep);
                    part->m_JumpGoal.set_z(part->m_JumpGoal.get_z() +
                                           part->m_JumpGravity * pouch::g_PouchData->fieldTimeStep);
                    npc->pos.set_x(npc->pos.get_x() + part->m_JumpGoal.get_x());
                    npc->pos.set_y(npc->pos.get_y() + part->m_JumpGoal.get_y());
                    npc->pos.set_z(npc->pos.get_z() + part->m_JumpGoal.get_z());
                    break;
                }
                part->m_State = MOAMOA_PART_STATE_RETURN;
                break;
            }
            case MOAMOA_PART_STATE_RETURN:
                // Back at its place, unless both targets are off or it belongs to a target.
                if ((~g_Moamoa->m_Flags & (MOAMOAWORK_FLAG_Target0Off | MOAMOAWORK_FLAG_Target1Off)) != 0 &&
                    !(part->m_Group == 0 || part->m_Group == 1 || part->m_Group == 5)) {
                    npc->mtx = math::Mtx43::Identity();
                    npc->pos = g_Moamoa->m_Places[part->m_Group];
                    npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
                    part->m_Flags = 0;
                    part->m_State = MOAMOA_PART_STATE_IDLE;
                    part->m_StateTimer = 0.0f;
                    break;
                }
                part->m_State = MOAMOA_PART_STATE_GONE;
                break;
            case MOAMOA_PART_STATE_CIRCLE:
            case MOAMOA_PART_STATE_CIRCLE + 1: {
                f32 fade = 1.0f;
                if (part->m_State == MOAMOA_PART_STATE_CIRCLE) {
                    part->m_JumpSpeed = RandRange(0.0f, 20.0f);
                    f32 r = RandRange(0.0f, 1.0f);
                    part->m_StateTimer = 0.0f;
                    part->m_State++;
                    part->m_JumpGravity = part->m_JumpSpeed * 30.0f / 200.0f * r + 0.0f;
                } else if (part->m_StateTimer >= 200.0f) {
                    fade = (800.0f - part->m_StateTimer) / 600.0f;
                    if (fade < 0.0f) {
                        fade = 0.0f;
                        part->m_Flags |= MOAMOA_PART_FLAG_FUSED;
                    }
                }
                math::Vec3& base = g_Moamoa->m_Places[part->m_Group];
                f32 rad = static_cast<f32>(pouch::g_PouchData->vCount + i) * 0.25f;
                f32 radius = part->m_JumpGravity;
                npc->pos = math::Vec3(
                    npc->pos.get_x() + (base.get_x() + fade * radius * nn::util::SinEst(rad) - npc->pos.get_x()) / 15.0f,
                    npc->pos.get_y() + (base.get_y() + fade * part->m_JumpSpeed - npc->pos.get_y()) / 15.0f,
                    npc->pos.get_z() + (base.get_z() + fade * nn::util::CosEst(rad) * -radius - npc->pos.get_z()) / 15.0f);
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                break;
            }
            case MOAMOA_PART_STATE_GONE:
                part->m_Flags |= MOAMOA_PART_FLAG_END;
                npc->flags = (npc->flags & ~1u) | 4;
                break;
            case MOAMOA_PART_STATE_BLOWN: {
                f32 rad = DegToRad(RandRange(225.0f, 315.0f));
                f32 speed = RandRange(0.2f, 0.3f);
                part->m_StateTimer =
                    i < 2 ? 0 : static_cast<s16>(std::uniform_int_distribution<s32>(0, (i >> 1) - 1)(math::g_RandomEngine));
                part->m_JumpGoal.set_x(speed * nn::util::SinEst(rad));
                part->m_State++;
                part->m_JumpGoal.set_z(speed * -nn::util::CosEst(rad));
                part->m_JumpGoal.set_y(RandRange(0.1f, 0.2f));
                break;
            }
            case MOAMOA_PART_STATE_BLOWN + 2: {
                math::Vec3& speed = part->m_JumpGoal;
                speed = math::Vec3(1.1f * speed.get_x(), 1.02f * speed.get_y(), 1.1f * speed.get_z());
                npc->pos.set_x(npc->pos.get_x() + speed.get_x());
                npc->pos.set_y(npc->pos.get_y() + speed.get_y());
                npc->pos.set_z(npc->pos.get_z() + speed.get_z());
                math::Mtx43 rot;
                rot.SetRotateAxis('y', 12.0f);
                npc->flags &= ~2u;
                npc->mtx = rot * npc->mtx;
                if (npc->pos.get_x() < -1000.0f) {
                    part->m_State = MOAMOA_PART_STATE_GONE;
                }
                break;
            }
            default:
                break;
            }

            // Kept within the room.
            if ((part->m_Flags & MOAMOA_PART_FLAG_NO_CLAMP) == 0) {
                if (npc->pos.get_x() > 5.0f) {
                    npc->pos.set_x(5.0f);
                } else if (npc->pos.get_x() < -53.0f) {
                    npc->pos.set_x(-53.0f);
                }
                if (npc->pos.get_z() > 15.0f) {
                    npc->pos.set_z(15.0f);
                } else if (npc->pos.get_z() < -3.0f) {
                    npc->pos.set_z(-3.0f);
                }
            }
            part->m_LastX = npc->pos.get_x();
            part->m_LastZ = npc->pos.get_z();
            i++;
            part++;
            npc++;
            if (static_cast<s32>(i) >= g_Moamoa->m_PartCount) {
                break;
            }
        }

        // The animations that changed: their first pose, or a random one of the waiting ones.
        moamoa = g_Moamoa;
        if (moamoa->m_PartCount > 0) {
            MoamoaPart* part = moamoa->m_Parts;
            wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
            for (s32 i = 0; i < moamoa->m_PartCount; i++, part++, npc++) {
                if (!part->m_AnimChanged) {
                    continue;
                }
                part->m_AnimChanged = false;
                MoamoaAnim& anim = moamoa->m_Anims[part->m_Anim];
                nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - part->m_AnimStart)};
                s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
                f32 t = static_cast<f32>(static_cast<u32>(msec)) * 60.0f / 1000.0f / anim.m_Frames;
                if (t >= 1.0f) {
                    t = 1.0f;
                    if (anim.m_Loop != 0) {
                        t = 0.0f;
                        part->m_AnimStart = pouch::g_PouchData->fieldTime;
                    }
                }
                s32 first = anim.m_First;
                s32 last = anim.m_Num - 1;
                if (part->m_Anim == 0) {
                    npc->texId = std::uniform_int_distribution<s32>(first, last)(math::g_RandomEngine);
                } else {
                    npc->texId = first + static_cast<s32>(t * static_cast<f32>(last));
                }
                moamoa = g_Moamoa;
            }
        }
    }

    if (g_Moamoa->m_FrameHits > 0) {
        collision::object::ObjRoot* marioRoot = reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape);
        if (IsShapeOn(marioRoot->FindShape("hammer_impact"))) {
            const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
            PlayFlyOffSe(math::Vec3(head));
        }
        if (g_Moamoa->m_PartnerHit) {
            PlayFlyOffSe(wld::fld::party::g_Manager->m_Following->m_Position);
        }
    }
    // The pad shakes while the crowd pushes Mario.
    if (touching && (g_Moamoa->m_Flags & 0x10) == 0) {
        snd::se::PlayPos("", "VIB_NPC_tou_Touch", snd::fnd::Vec3(marioPos.get_x(), marioPos.get_y(), marioPos.get_z()), snd::Fade(0.0f), 0.0f, 1.0f);
    }
}
