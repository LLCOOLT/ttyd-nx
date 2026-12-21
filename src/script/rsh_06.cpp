// The script namespace `rsh_06`.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <string_view>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/base/model.h"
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
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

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
    s16 m_State;  // its step; MoamoaBlow sets 0x49
    f32 m_StateTimer;  // 0x04: the time of the step
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_HitPos;  // 0x10: where it was when it was hit
    // Its jump (StartJump): from m_JumpStart to m_JumpGoal over m_JumpTime, rising at m_JumpVy
    // and falling by m_JumpGravity, moving m_JumpSpeed a frame, then step m_ReturnState. The
    // gust's fly-off (MOAMOA_PART_STATE_FLY) keeps its speed in m_JumpGoal and adds m_JumpVy,
    // m_JumpSpeed and m_JumpGravity to it each frame; the circling (MOAMOA_PART_STATE_CIRCLE)
    // keeps its height in m_JumpSpeed and its radius in m_JumpGravity.
    math::Vec3 m_JumpStart;  // 0x20
    math::Vec3 m_JumpGoal;   // 0x30; the speed of a blown part (MoamoaBlow)
    f32 m_JumpVy;            // 0x40
    f32 m_JumpTimer;         // 0x44
    f32 m_JumpTime;          // 0x48
    f32 m_JumpSpeed;         // 0x4c
    f32 m_JumpGravity;       // 0x50
    u16 m_ReturnState;  // 0x54: the step it goes on to (MoamoaFusion sets 0xe)
    u8 pad_56[0x58 - 0x56];
    f32 m_LastX;  // 0x58: where its NPC was at the end of the last frame
    f32 m_LastZ;  // 0x5c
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
const u16 MOAMOA_PART_FLAG_BASE = 0x1;    // runs from the base rather than from Mario
const u16 MOAMOA_PART_FLAG_JUMP = 0x2;    // jumping (StartJump)
const u16 MOAMOA_PART_FLAG_STOMPED = 0x4;  // Mario jumped on it
const u16 MOAMOA_PART_FLAG_HIT = 0xc;     // knocked away (the hammer, the spin, the shell, the bomb)
const u16 MOAMOA_PART_FLAG_GONE = 0x20;   // hidden for good
const u16 MOAMOA_PART_FLAG_BLOWN = 0x84;  // blown away by the gust
const u16 MOAMOA_PART_FLAG_NO_PUSH = 0x154;  // it does not push Mario
const u16 MOAMOA_PART_FLAG_NO_HIT = 0x1154;  // nothing hits it
const u16 MOAMOA_PART_FLAG_NO_MOVE = 0x588;  // the camera does not move it along
const u16 MOAMOA_PART_FLAG_WALL = 0x40;    // on the wall (the parts from 350 to 700)
const u16 MOAMOA_PART_FLAG_FUSE = 0x100;   // fusing into the boss (MoamoaFusion)
const u16 MOAMOA_PART_FLAG_FUSED = 0x200;  // has fused (MoamoaFusion waits for it)
const u16 MOAMOA_PART_FLAG_HOLD = 0x400;   // held in the boss; cleared when it is blown away (MoamoaBlow)
const u16 MOAMOA_PART_FLAG_KIND = 0x800;   // drawn as m_Kind (SetMoamoaKind)
const u16 MOAMOA_PART_FLAG_SPARE = 0x1000;  // the parts past 700

// m_State of a MoamoaPart.
const u16 MOAMOA_PART_STATE_IDLE = 0;      // hops about
const u16 MOAMOA_PART_STATE_NEAR = 1;      // hops beside Mario
const u16 MOAMOA_PART_STATE_AWAY = 2;      // hops away from Mario
const u16 MOAMOA_PART_STATE_JUMP = 3;      // jumping (StartJump)
const u16 MOAMOA_PART_STATE_LAND = 4;      // landed: goes on to m_ReturnState
const u16 MOAMOA_PART_STATE_FUSE = 0xe;
const u16 MOAMOA_PART_STATE_GATHER = 0xf;  // hops to the base, then to its bone
const u16 MOAMOA_PART_STATE_STOMPED = 0x24;  // three hops away after Mario jumped on it
const u16 MOAMOA_PART_STATE_SHRINK = 0x27;   // shrinks away
const u16 MOAMOA_PART_STATE_HIT = 0x2f;      // knocked away
const u16 MOAMOA_PART_STATE_FLY = 0x30;      // carried off by the gust
const u16 MOAMOA_PART_STATE_HIDDEN = 0x31;   // hidden for a while
const u16 MOAMOA_PART_STATE_RETURN = 0x32;   // comes back once out of the camera's sight
const u16 MOAMOA_PART_STATE_CIRCLE = 0x3d;   // circles the base
const u16 MOAMOA_PART_STATE_FUSED = 0x47;
const u16 MOAMOA_PART_STATE_REMOVED = 0x48;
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
    u8 pad_a54[0xc34 - 0xa54];
    f32 m_MarioDir;   // 0xc34: the direction from Mario to the part the frame is at
    f32 m_MarioDist;  // 0xc38: and its distance on the ground
    // 0xc3c: 1 after the set-up; the scale of Mario's stick move while the crowd pushes him
    // (the frame).
    f32 m_Scale;
    s32 m_JumpCount;  // 0xc40: the parts Mario has jumped on since he was last low
    u8 pad_c44[0xc48 - 0xc44];
    as::ContextHandle m_JumpContext;  // 0xc48: "moamoa_jump"
    // The partner's gust (Flurrie's wind, its "wind_hit" shape) this frame.
    f32 m_WindDir;    // 0xc60: 90 or 270; -1 for none
    f32 m_WindPower;  // 0xc64: -0.1 for none
    u8 pad_c68[0xc70 - 0xc68];
    math::Vec3 m_WindPos;  // 0xc70: where it blows
    s16 m_BoneCounts[61];    // 0xc80: the parts of each bone pair
    u8 pad_cfa[0xd80 - 0xcfa];
    MoamoaBone m_Bones[61];  // 0xd80: the base's bones by the names at 0x7100f0e480
    u8 pad_e74[0xf80 - 0xe74];
    bool m_HammerHit;        // 0xf80: the hammer hit a part this frame
    bool m_PartnerHit;       // 0xf81: the spin or the partner's bomb hit a part this frame
    u8 pad_f82[0xf84 - 0xf82];
    s32 m_FrameHits;         // 0xf84: the parts knocked away this frame
    s32 m_TouchFrames;       // 0xf88: the frames the crowd has pushed Mario since the last vibration
    u8 pad_f8c[0xf90 - 0xf8c];
};

// 0x7102610990. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;
__attribute__((visibility("hidden"))) Moamoa* g_Moamoa = nullptr;

}  // namespace rsh_06

namespace rsh_06 {

// The crowd's hooks (hidden: they are in this file in main).
HIDDEN void prepareCrowd();  // 0x7100a68550
HIDDEN void updateCrowd();   // 0x7100a697a0

}  // namespace rsh_06

// The loop of Mario pushing into the crowd (0x7102610700).
// FAKE: built by the non-constexpr constructor, so the unit's initialiser stores it first, as main
// does (docs/FAKES.md).
static snd::Handle s_PushSe(static_cast<const snd::HandlePtr*>(nullptr));

// The crowd (0x7100f022b0).
static wld::fld::nannpc::Entry s_CrowdEntries[] = {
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
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        part->m_Flags &= ~rsh_06::MOAMOA_PART_FLAG_HOLD;
        part->m_State = rsh_06::MOAMOA_PART_STATE_BLOWN;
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

// A position the natives place things from (the map's base point): the knocked parts land at its
// height, and the blown ones are removed 100 short of it.
static math::Vec3 s_BasePos(190.0f, -14.0f, 2.0f);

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
// The base's bone pairs the parts are spread between (0x7100ecbdd8; main reaches it through the
// GOT, so it is not file-local).
extern const char* const g_MoamoaBoneNames[61][2];
const char* const g_MoamoaBoneNames[61][2] = {
    {"Hip_Jnt", "Arm_C1_Jnt"},
    {"Arm_C1_Jnt", "Arm_C2_Jnt"},
    {"Arm_C2_Jnt", "Arm_C3_Jnt"},
    {"Arm_C3_Jnt", "Arm_C4_Jnt"},
    {"Arm_C4_Jnt", "Arm_C5_Jnt"},
    {"Arm_C5_Jnt", "Arm_C6_Jnt"},
    {"Hip_Jnt", "Arm_B1_Jnt"},
    {"Arm_B1_Jnt", "Arm_B2_Jnt"},
    {"Arm_B2_Jnt", "Arm_B3_Jnt"},
    {"Arm_B3_Jnt", "Arm_B4_Jnt"},
    {"Arm_B4_Jnt", "Arm_B5_Jnt"},
    {"Arm_B5_Jnt", "Arm_B6_Jnt"},
    {"Hip_Jnt", "Arm_A1_Jnt"},
    {"Arm_A1_Jnt", "Arm_A2_Jnt"},
    {"Arm_A2_Jnt", "Arm_A3_Jnt"},
    {"Arm_A3_Jnt", "Arm_A4_Jnt"},
    {"Arm_A4_Jnt", "Arm_A5_Jnt"},
    {"Arm_A5_Jnt", "Arm_A6_Jnt"},
    {"Hip_Jnt", "Arm_D1_Jnt"},
    {"Arm_D1_Jnt", "Arm_D2_Jnt"},
    {"Arm_D2_Jnt", "Arm_D3_Jnt"},
    {"Arm_D3_Jnt", "Arm_D4_Jnt"},
    {"Arm_D4_Jnt", "Arm_D5_Jnt"},
    {"Arm_D5_Jnt", "Arm_D6_Jnt"},
    {"Arm_D6_Jnt", "Arm_D7_Jnt"},
    {"Arm_D7_Jnt", "Arm_D8_Jnt"},
    {"Arm_D8_Jnt", "UpArm_D1_Jnt"},
    {"UpArm_D1_Jnt", "UpArm_D2_Jnt"},
    {"UpArm_D2_Jnt", "UpArm_D3_Jnt"},
    {"UpArm_D3_Jnt", "UpArm_D4_Jnt"},
    {"UpArm_D4_Jnt", "UpArm_D5_Jnt"},
    {"Arm_D8_Jnt", "UnderArm_D1_Jnt"},
    {"UnderArm_D1_Jnt", "UnderArm_D2_Jnt"},
    {"UnderArm_D2_Jnt", "UnderArm_D3_Jnt"},
    {"UnderArm_D3_Jnt", "UnderArm_D4_Jnt"},
    {"UnderArm_D4_Jnt", "UnderArm_D5_Jnt"},
    {"Hip_Jnt", "LegL_B1_Jnt"},
    {"LegL_B1_Jnt", "LegL_B2_Jnt"},
    {"LegL_B2_Jnt", "LegL_B3_Jnt"},
    {"LegL_B3_Jnt", "LegL_B4_Jnt"},
    {"LegL_B4_Jnt", "LegL_B5_Jnt"},
    {"LegL_B5_Jnt", "LegL_B6_Jnt"},
    {"Hip_Jnt", "LegL_A1_Jnt"},
    {"LegL_A1_Jnt", "LegL_A2_Jnt"},
    {"LegL_A2_Jnt", "LegL_A3_Jnt"},
    {"LegL_A3_Jnt", "LegL_A4_Jnt"},
    {"LegL_A4_Jnt", "LegL_A5_Jnt"},
    {"LegL_A5_Jnt", "LegL_A6_Jnt"},
    {"Hip_Jnt", "LegR_B1_Jnt"},
    {"LegR_B1_Jnt", "LegR_B2_Jnt"},
    {"LegR_B2_Jnt", "LegR_B3_Jnt"},
    {"LegR_B3_Jnt", "LegR_B4_Jnt"},
    {"LegR_B4_Jnt", "LegR_B5_Jnt"},
    {"LegR_B5_Jnt", "LegR_B6_Jnt"},
    {"Hip_Jnt", "LegR_A1_Jnt"},
    {"LegR_A1_Jnt", "LegR_A2_Jnt"},
    {"LegR_A2_Jnt", "LegR_A3_Jnt"},
    {"LegR_A3_Jnt", "LegR_A4_Jnt"},
    {"LegR_A4_Jnt", "LegR_A5_Jnt"},
    {"LegR_A5_Jnt", "LegR_A6_Jnt"},
    {"Hip_Jnt", "Center_Jnt"},
};

// The "base" NPC the crowd gathers on.
static inline wld::fld::npc::Npc* GetBaseNpc() {
    return wld::fld::npc::GetHandle("base", wld::fld::npc::NpcHandle()).get();
}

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
    rsh_06::MoamoaAnim* entry = moamoa->m_Anims;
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

// The animation `anim` ("N_WaitA1", "N_WaitC1"), as its kind's once MOAMOA_PART_FLAG_KIND is set.
__attribute__((always_inline)) static inline void SetPartKindAnim(rsh_06::MoamoaPart* part, const char* anim) {
    const char* chr = "モアモア";
    if (part->m_Flags & rsh_06::MOAMOA_PART_FLAG_KIND) {
        chr = s_Kinds[part->m_Kind].chr;
        const char* kindAnim = part->m_Kind > 2 ? s_Kinds[part->m_Kind].anime : anim;
        anim = part->m_Kind == MOAMOA_KIND_WAIT_B ? "N_WaitB1" : kindAnim;
    }
    SetPartAnim(part, chr, anim);
}

// Wrapper for updateCrowd's hit-arm SetPartKindAnim calls (keeps SetPartAnim untouched in other natives).
__attribute__((always_inline)) static inline void SetPartKindAnimHit(rsh_06::MoamoaPart* part, const char* anim) {
    const char* chr = "モアモア";
    // FAKE: __builtin_expect_with_probability (docs/FAKES.md): main keeps the MOAMOA_PART_FLAG_KIND
    // s_Kinds lookup cold after hit: (0x3bd0-0x3fd8) instead of inline before hit:.
    if (__builtin_expect_with_probability((part->m_Flags & rsh_06::MOAMOA_PART_FLAG_KIND) != 0, 0, 0.95)) {
        chr = s_Kinds[part->m_Kind].chr;
        const char* kindAnim = part->m_Kind > 2 ? s_Kinds[part->m_Kind].anime : anim;
        anim = part->m_Kind == MOAMOA_KIND_WAIT_B ? "N_WaitB1" : kindAnim;
    }
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    rsh_06::MoamoaAnim* entry = moamoa->m_Anims;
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

// Turns every part's crowd NPC -45 degrees about y, holds the parts in the boss and sets them
// fused with their waiting animation.
// FAKE: always_inline (docs/FAKES.md): main inlines it into both natives before their done() call is
// marked a tail call (the rotation matrix escapes), so done()'s handler release is a plain call.
// It takes the caller's moamoa: main reuses the parts pointer of the caller's wait loop.
__attribute__((always_inline)) static inline void FuseParts(rsh_06::Moamoa* moamoa) {
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < moamoa->m_PartCount; i++, npc++, part++) {
        npc->flags |= 4;
        part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_HOLD;
        math::Mtx43 rot;
        rot.SetRotateAxis('y', -45.0f);
        npc->mtx = rot * npc->mtx;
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
    bool first = as::Context::running()->isFirstCall();
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    if (first) {
        rsh_06::MoamoaPart* part = moamoa->m_Parts;
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
        for (u32 i = 0; static_cast<s32>(i) < moamoa->m_PartCount; i++, part++, npc++) {
            npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
            part->m_ReturnState = rsh_06::MOAMOA_PART_STATE_FUSE;
            part->m_State = rsh_06::MOAMOA_PART_STATE_FUSE;
            u32 delay = i < 100 ? i % 100 : 100 + i % 60;
            part->m_StateTimer = static_cast<s32>(delay);
            part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_FUSE;
        }
    }
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        if (!(part->m_Flags & rsh_06::MOAMOA_PART_FLAG_FUSED)) {
            as::Context::running()->wait();
            return;
        }
    }
    FuseParts(moamoa);
    as::Context::current()->done();
}

// The same at once: every part starts fusing with no delay.
// 0x7100a67be0
static void MoamoaFusionSkip() {
    bool first = as::Context::running()->isFirstCall();
    rsh_06::Moamoa* moamoa = rsh_06::g_Moamoa;
    // The count is tested with the first call (main reads it once for both paths).
    if (first && moamoa->m_PartCount > 0) {
        rsh_06::MoamoaPart* part = moamoa->m_Parts;
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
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
    rsh_06::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartCount; i++, part++) {
        if (!(part->m_Flags & rsh_06::MOAMOA_PART_FLAG_FUSED)) {
            as::Context::running()->wait();
            return;
        }
    }
    FuseParts(moamoa);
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
    Moamoa* moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    g_Moamoa = moamoa;
    std::memset(moamoa, 0, sizeof(Moamoa));
    moamoa->m_BasePos = math::Vec3(201.0f, 7.81f, 2.0f);
    moamoa->m_StampPos = math::Vec3(0.0f, 0.0f, 0.0f);
    moamoa->m_PartCount = wld::fld::nannpc::GetMassWork().num;
    g_Moamoa->m_Parts = static_cast<MoamoaPart*>(g_ScriptAllocator.Allocate(moamoa->m_PartCount * sizeof(MoamoaPart), 0x20));
    moamoa = g_Moamoa;
    std::memset(moamoa->m_Parts, 0, moamoa->m_PartCount * sizeof(MoamoaPart));
    moamoa->m_Scale = 1.0f;

    // The animations: one per run of entries with the same character and animation.
    {
        char chr[32];
        char anim[32];
        chr[0] = '\0';
        anim[0] = '\0';
        moamoa->m_AnimNum = -1;
        s32 first;
        s32 n = 1;
        const wld::fld::nannpc::Entry* entry = s_CrowdEntries;
        do {
            if (std::strcmp(entry->chr, chr) != 0) {
                std::strcpy(chr, entry->chr);
                anim[0] = '\0';
            }
            if (std::strcmp(entry->anime, anim) != 0) {
                first = n - 1;
                std::strcpy(anim, entry->anime);
                moamoa->m_AnimNum++;
            }
            std::strcpy(moamoa->m_Anims[moamoa->m_AnimNum].m_Chr, chr);
            std::strcpy(moamoa->m_Anims[moamoa->m_AnimNum].m_Anim, anim);
            moamoa->m_Anims[moamoa->m_AnimNum].m_First = first;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Num = n;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Frames = entry->frame;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Loop = 1;
            moamoa->m_Anims[moamoa->m_AnimNum].m_Loop = anim[0] != 'J';
            entry++;
            n++;
        } while (entry->chr != nullptr);
    }
    moamoa->m_AnimNum++;

    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    f32 jitter = 0.0f;
    for (u32 i = 0; static_cast<s32>(i) < g_Moamoa->m_PartCount; i++, part++, npc++) {
        part->m_Flags = 0;
        part->m_State = 0;
        part->m_StateTimer = 0.0f;
        part->m_WallY = 0.0f;
        part->m_AnimChanged = true;
        npc->flags |= 7;
        npc->setRotate = true;
        npc->mtx = math::Mtx43::Identity();
        npc->pos.set_x(RandRange(130.0f, 250.0f));
        npc->pos.set_y(7.54f);
        npc->pos.set_z(RandRange(-2.5f, 7.5f));
        if (i < 350) {
            npc->pos.set_y(0.0f);
            SetPartKindAnim(part, "N_WaitA1");
        } else if (i < 700) {
            part->m_Flags |= MOAMOA_PART_FLAG_WALL;
            npc->flags |= 4;
            f32 wallX;
            if (i < 560) {
                u8 k = i - 94;
                u8 row = k / 7;
                u8 col = k % 7;
                if (col == 0) {
                    jitter = RandReal(-0.5f, 0.5f);
                }
                wallX = row * 2.0f;
                part->m_WallY = col * 2.0f - 5.0f + jitter;
            } else {
                part->m_WallY = RandRange(-4.0f, 6.5f);
                wallX = RandRange(0.0f, 120.0f);
            }
            npc->pos.set_x(wallX + 130.0f);
            npc->pos.set_y(part->m_WallY);
            npc->pos.set_z(RandRange(9.5f, 10.5f));
            SetPartKindAnim(part, "N_WaitC1");
        } else {
            npc->pos.set_y(0.0f);
            part->m_Flags |= MOAMOA_PART_FLAG_SPARE;
            SetPartKindAnim(part, "N_WaitA1");
        }
        part->m_Offset = math::Vec3(RandRange(-1.0f, 1.0f), RandRange(-1.0f, 1.0f), RandRange(-1.0f, 1.0f));
    }

    // Every bone of the "base" NPC's model gets an enabled locator; the bone pairs are looked up
    // by name.
    wld::fld::npc::Npc* base = GetBaseNpc();
    u32 boneCount = static_cast<nn::g3d::ModelObj*>(base->m_ModelLoads.m_Model->getCurrentObj()->getG3dModel())
                        ->GetSkeleton()
                        ->GetBoneCount();
    for (u32 i = 0; i < boneCount; i++) {
        base->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->add(i)->m_IsEnabled = true;
    }
    for (s32 i = 0; i < 61; i++) {
        nn::g3d::ModelObj* g3d =
            static_cast<nn::g3d::ModelObj*>(base->m_ModelLoads.m_Model->getCurrentObj()->getG3dModel());
        g_Moamoa->m_Bones[i].m_From = gfx::lct::FindBoneIndex(g3d->GetSkeleton(), g_MoamoaBoneNames[i][0]);
        g_Moamoa->m_Bones[i].m_To = gfx::lct::FindBoneIndex(g3d->GetSkeleton(), g_MoamoaBoneNames[i][1]);
    }

    // The parts are spread over the bone pairs in turn.
    part = g_Moamoa->m_Parts;
    for (u32 i = 0; i < static_cast<u32>(g_Moamoa->m_PartCount); i++, part++) {
        part->m_Bone = i % 61;
        part->m_BoneSlot = g_Moamoa->m_BoneCounts[i % 61]++;
    }

    // The passengers ride at the first place of some bones.
    math::g_RandomEngine.seed(45910);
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
        case 4:
        case 7:
        case 9:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 1.0f);
            break;
        case 3:
        case 5:
        case 6:
            part->m_Offset = math::Vec3(0.0f, -1.5f, 1.0f);
            break;
        case 8:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 1.5f);
            break;
        case 10:
            part->m_Offset = math::Vec3(0.0f, 0.0f, 0.75f);
            break;
        default:
            if (part->m_Bone >= 3 && part->m_Bone <= 5) {
                f32 ox = RandReal(-0.25f, 0.25f);
                f32 oy = RandReal(-0.25f, 0.25f);
                part->m_Offset = math::Vec3(ox, oy, RandReal(0.0f, 0.5f));
            } else if (part->m_Bone >= 9 && part->m_Bone <= 11) {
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
    g_Moamoa->m_TouchFrames = 0;
}

static void GetBonePos(const rsh_06::MoamoaPart* part, math::Vec3* pos);
static void PlayFlyOffSe(const math::Vec3& pos);

// The time Mario has walked into the crowd since the push loop (s_PushSe) started (0x7102610998).
static f32 s_PushTime;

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

// Starts the jump of `part` (shown by `npc`) to (x, y, z) at `speed` with `gravity`; it goes on to
// step `next` once landed.
static inline void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc,
                             rsh_06::MoamoaPart* part, u16 next, bool ground = false) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (ground) {
        // Onto the floor below.
        math::Vec3 up = math::Vec3::Zero() + math::Vec3(0.0f, 1.0f, 0.0f);
        f32 length = up.Length();
        if (std::isnan(length)) {
            length = 0.0f;
        }
        if (length * length != 0.0f) {
            CollisionResult result;
            math::Vec3 start(x, y + 10.0f, z);
            CollisionSegment segment(start, math::Vec3(x + 0.0f, y + 10.0f - 1000000.0f, z + 0.0f));
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                f32 dy = y - result.m_Hit.m_Pos.get_y();
                gravity = std::fabs(dy) <= 30.0f ? 0.1f : 0.2f;
                speed = std::fabs(dy) <= 30.0f ? 0.1f : 0.0f;
                y = result.m_Hit.m_Pos.get_y();
            }
        }
    }
    part->m_JumpStart = math::Vec3(npc->pos);
    part->m_JumpGoal = math::Vec3(x, y, z);
    part->m_JumpSpeed = speed;
    part->m_JumpGravity = gravity;
    f32 dx = x - npc->pos.get_x();
    f32 dz = z - npc->pos.get_z();
    f32 distance = std::sqrt(dx * dx + dz * dz);
    f32 dir = math::CalcDir(part->m_JumpGoal.get_x() - npc->pos.get_x(), part->m_JumpGoal.get_z() - npc->pos.get_z());
    part->m_State = rsh_06::MOAMOA_PART_STATE_JUMP;
    part->m_JumpTimer = 0.0f;
    part->m_ReturnState = next;
    part->m_JumpTime = distance / part->m_JumpSpeed;
    part->m_JumpVy = (y - npc->pos.get_y()) / part->m_JumpTime + part->m_JumpTime * part->m_JumpGravity * 0.5f;
    npc->dir = dir + 180.0f;
    part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_JUMP;
    npc->flags = (npc->flags & ~4u) | 0x10;
}

// Knocks `part` away from where `npc` is.
static inline void KnockAway(rsh_06::MoamoaPart* part, const wld::fld::nannpc::MassNpc* npc) {
    part->m_HitPos = math::Vec3(npc->pos);
    part->m_Flags |= rsh_06::MOAMOA_PART_FLAG_HIT;
    part->m_State = rsh_06::MOAMOA_PART_STATE_HIT;
}

// Hides `part` for a while 45 beyond where it was hit.
static inline void HidePart(rsh_06::MoamoaPart* part, wld::fld::nannpc::MassNpc* npc) {
    npc->flags &= ~1u;
    npc->pos = math::Vec3(part->m_HitPos.get_x() + 45.0f, 7.54f, part->m_HitPos.get_z());
    part->m_StateTimer = 180.0f;
    part->m_State = rsh_06::MOAMOA_PART_STATE_HIDDEN;
}

// Whether `value` is zero within float precision.
static inline bool IsZero(f32 value) {
    f32 move = std::fabs(value);
    return move <= 1.1920929e-07f || move <= move * 1.1920929e-07f;
}

// The swarm's frame: Mario's and the partner's hits on the parts, each part's step, the parts
// the camera has left behind moved along, the animations, and the crowd pushing Mario.
// 0x7100a697a0
void rsh_06::updateCrowd() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    if (party != nullptr) {
        if (party->m_PartyMemberType == 6) {
            // Either of the partner's two contexts is running.
            bool running = IsRunning(party->m_Command);
            if (as::Context* context = party->m_CancelAction.get()) {
                running |= context->m_State == 1;
            }
            u32 action = wld::fld::player::g_Manager->find("mario")->m_Flags->action;
            Moamoa* moamoa = g_Moamoa;
            if ((action & 0xa00) != 0) {
                moamoa->m_Flags |= 0x10;
            } else if (running) {
                moamoa->m_Flags |= 0x10;
            } else {
                moamoa->m_Flags &= ~0x10;
            }
        }
        Moamoa* moamoa = g_Moamoa;
        moamoa->m_PartnerHit = false;
        moamoa->m_WindDir = -1.0f;
        moamoa->m_WindPower = -0.1f;
        if (party->m_PartyMemberType == 5) {
            collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape);
            if (IsShapeOn(root->FindShape("wind_hit"))) {
                math::Vec3 pos = party->m_Position;
                collision::hit::ShapeObj* wind = root->FindShape("wind_hit");
                wind->MarkChanged();
                pos = pos + wind->GetShape<collision::shape::OBB>().GetCenter();
                f32 dir = party->m_Direction.isLeft() ? 270.0f : 90.0f;
                moamoa = g_Moamoa;
                wld::fld::party::Manager* partyManager = wld::fld::party::g_Manager;
                moamoa->m_WindDir = dir;
                f32 power = std::min(partyManager->m_CloudWindTime / partyManager->m_CloudWindTimeMax * 0.8f + 0.2f,
                                     partyManager->m_CloudWindPowerMax) *
                            12.0f;
                moamoa->m_WindPower = power;
                f32 rad = DegToRad(dir);
                moamoa->m_WindPos = math::Vec3(pos.get_x() + power * nn::util::SinEst(rad), 0.0f,
                                               pos.get_z() - power * nn::util::CosEst(rad));
                math::MoveDir(moamoa->m_WindPos, -9.0f, dir);
            }
        }
    }

    Moamoa* moamoa = g_Moamoa;
    math::Vec3 marioPos = mario->m_Position;
    f32 marioY = marioPos.get_y();
    f32 marioZ = marioPos.get_z();
    s32 count = moamoa->m_PartCount;
    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    moamoa->m_FrameHits = 0;
    // How hard the crowd pushes Mario, the stomped parts that ease it, and whether a part pushes
    // him this frame.
    f32 push = 0.0f;
    s32 stomped = 0;
    bool touching = false;
    bool inPushArea = marioY > 6.0f && marioZ > -5.0f;
    if (count > 0) {
        s32 stop = false;
        for (u32 i = 0;;) {
            moamoa = g_Moamoa;
            moamoa->m_MarioDir = math::CalcDir(npc->pos.get_x() - marioPos.get_x(), npc->pos.get_z() - marioPos.get_z());
            f32 dx = npc->pos.get_x() - marioPos.get_x();
            f32 dz = npc->pos.get_z() - marioPos.get_z();
            moamoa->m_MarioDist = std::sqrt(dx * dx + dz * dz);
            u16 flags = part->m_Flags;
            if ((flags & MOAMOA_PART_FLAG_NO_PUSH) == 0 && (mario->m_Flags->action & 2) == 0) {
                if (mario->m_Position.get_y() > 7.64f) {
                    if (mario->m_Pera->m_Type == wld::chr::PERA_ROLL && marioY > 6.0f && marioZ > -5.0f &&
                        moamoa->m_MarioDist < 3.0f) {
                        push = std::fmin(push + 1.0f, 50.0f);
                    }
                } else if (inPushArea && moamoa->m_MarioDist < 3.0f) {
                    push = std::fmin(push + 1.0f, 50.0f);
                }
            }

            // Mario's and the partner's hits; after a hit the rest of the parts wait a frame.
            if ((moamoa->m_Flags & 1) != 0 && (moamoa->m_Flags & 4) == 0 && !stop) {
                if ((flags & MOAMOA_PART_FLAG_NO_HIT) == 0) {
                    wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
                    wld::fld::party::Party* partner = wld::fld::g_Manager->m_PartyManager->m_Following;
                    stop = false;
                    if (partner != nullptr) {
                        f32 y = npc->pos.get_y();
                        f32 playerY = player->m_Position.get_y();
                        f32 playerH = player->m_HitHeight;
                        // Only a part level with Mario is hit at all. Mario jumps on it.
                        // FAKE: __builtin_expect_with_probability (docs/FAKES.md): main tests height with
                        // fcmp; fccmp #0, le; b.gt hit: and falls into the hit checks (0x830-0xed4).
                        if (__builtin_expect_with_probability(!((playerY > y + 2.0f) | (y > playerY + playerH)), 1, 0.80)) {
                            f32 px = player->m_Position.get_x() - npc->pos.get_x();
                            f32 pz = player->m_Position.get_z() - npc->pos.get_z();
                            if (std::sqrt(px * px + pz * pz) < (player->m_HitWidth + 2.0f) * 0.5f) {
                                math::Vec3 pos = npc->pos;
                                s32 state = player->m_StateManager->m_Current->m_Id;
                                if (y + 1.0f < playerY && (player->m_StatusFlags & 1) == 0 &&
                                    player->m_SystemCtrl->riseSpeed <= 0.0f &&
                                    state != wld::fld::player::STATE_PARTY_ABILITY && !IsRunning(partner->m_SubCommand) &&
                                    state != wld::fld::player::STATE_HIP_ATTACK && g_Moamoa->m_JumpCount < 2 &&
                                    // FAKE: __builtin_expect_with_probability (docs/FAKES.md): main places the stomp
                                    // body late (0x3fdc-0x4204) instead of inline between hit checks.
                                    __builtin_expect_with_probability(!IsRunning(g_Moamoa->m_JumpContext), 0, 0.95)) {
                                    moamoa = g_Moamoa;
                                    if (player->m_Pera->m_Type != wld::chr::PERA_ROLL && !player->isYoshiRide()) {
                                        moamoa->m_StampPos = pos;
                                        as::ScriptHandle script = wld::fld::g_Manager->m_GmapManager->getGmap()->getScript();
                                        moamoa->m_JumpContext = as::g_Manager->createNamedContext(
                                            "moamoa_jump", script, "void rsh::moamoa_hit_jump()", 0, 0x8000, 2);
                                        moamoa = g_Moamoa;
                                    }
                                    moamoa->m_JumpCount++;
                                    part->m_Flags |= MOAMOA_PART_FLAG_STOMPED;
                                    part->m_State = MOAMOA_PART_STATE_STOMPED;
                                    SetPartKindAnimHit(part, "N_DamageA1");
                                    stop = true;
                                    goto hit;
                                }
                            }
                            collision::object::ObjRoot* marioRoot =
                                reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
                            // The hammer's head.
                            if (IsShapeOn(marioRoot->FindShape("hammer_impact")) && (player->m_Flags->action & 2) != 0) {
                                const math::Vec3& head = player->m_SystemCtrl->hammerHeadPos;
                                f32 hx = head.get_x() - npc->pos.get_x();
                                f32 hz = head.get_z() - npc->pos.get_z();
                                f32 distance = std::sqrt(hx * hx + hz * hz);
                                // FAKE: __builtin_expect_with_probability (docs/FAKES.md): main places the hammer_impact
                                // body late (0x3460) instead of inline before hammer_kaiten.
                                if (__builtin_expect_with_probability(head.get_y() < playerY + 1.0f && distance < 3.5f, 0, 0.95)) {
                                    moamoa = g_Moamoa;
                                    moamoa->m_HammerHit = true;
                                    KnockAway(part, npc);
                                    moamoa->m_FrameHits++;
                                    SetPartKindAnimHit(part, "N_DamageA1");
                                    stop = moamoa->m_FrameHits > 19;
                                    goto hit;
                                }
                            }
                            // The spinning hammer.
                            if (IsShapeOn(marioRoot->FindShape("hammer_kaiten"))) {
                                f32 sx = player->m_Position.get_x() - npc->pos.get_x();
                                f32 sz = player->m_Position.get_z() - npc->pos.get_z();
                                if (std::sqrt(sx * sx + sz * sz) < 6.5f) {
                                    moamoa = g_Moamoa;
                                    part->m_HitPos = math::Vec3(npc->pos);
                                    moamoa->m_PartnerHit = true;
                                    part->m_Flags |= MOAMOA_PART_FLAG_HIT;
                                    part->m_State = MOAMOA_PART_STATE_HIT;
                                    moamoa->m_FrameHits++;
                                    SetPartKindAnimHit(part, "N_DamageA1");
                                    stop = false;
                                    goto hit;
                                }
                            }
                            // The partner's shell.
                            if (partner->m_PartyMemberType == 2 && (player->m_Flags->action & 0x2800) != 0) {
                                f32 distance = (partner->m_Position - npc->pos).Length();
                                if (std::isnan(distance)) {
                                    distance = 0.0f;
                                }
                                if (distance < 3.0f) {
                                    math::Vec3 pos = npc->pos;
                                    snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_1",
                                                     snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()), snd::Fade(0.0f),
                                                     0.0f, 1.0f);
                                    KnockAway(part, npc);
                                    g_Moamoa->m_FrameHits++;
                                    SetPartKindAnimHit(part, "N_DamageA1");
                                    stop = true;
                                    goto hit;
                                }
                            }
                            // The partner's gust.
                            if (g_Moamoa->m_WindDir >= 0.0f) {
                                f32 distance = (g_Moamoa->m_WindPos - math::Vec3(npc->pos.get_x(), 0.0f, npc->pos.get_z())).Length();
                                if (std::isnan(distance)) {
                                    distance = 0.0f;
                                }
                                if (distance < 8.0f) {
                                    math::Vec3 pos = npc->pos;
                                    snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_CLDA",
                                                     snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()), snd::Fade(0.0f),
                                                     0.0f, 1.0f);
                                    moamoa = g_Moamoa;
                                    part->m_HitPos = math::Vec3(npc->pos);
                                    f32 dir = (moamoa->m_WindDir + moamoa->m_MarioDir) * 0.5f;
                                    part->m_JumpGoal = math::Vec3(0.0f, 0.0f, 0.0f);
                                    part->m_Flags |= MOAMOA_PART_FLAG_BLOWN;
                                    part->m_State = MOAMOA_PART_STATE_FLY;
                                    f32 speed = RandRange(0.01f, 0.02f);
                                    f32 rad = DegToRad(dir);
                                    part->m_JumpVy = speed * nn::util::SinEst(rad);
                                    part->m_JumpSpeed = RandRange(0.003f, 0.006f);
                                    part->m_JumpTimer = 0.0f;
                                    part->m_JumpTime = 120.0f;
                                    part->m_JumpGravity = speed * -nn::util::CosEst(rad);
                                    SetPartKindAnimHit(part, "N_DamageA1");
                                    stop = true;
                                    goto hit;
                                }
                            }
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
                                        KnockAway(part, npc);
                                        moamoa->m_FrameHits++;
                                        SetPartKindAnimHit(part, "N_DamageA1");
                                        stop = false;
                                        goto hit;
                                    }
                                }
                            }
                        }
                    }
                    stop = false;
                } else if ((flags & MOAMOA_PART_FLAG_STOMPED) == 0) {
                    stop = false;
                } else {
                    stop = false;
                    if (static_cast<s16>(part->m_State) < MOAMOA_PART_STATE_HIDDEN) {
                        stomped++;
                    }
                }
            }
        hit:
            // The parts near Mario hop beside him while he stands, walks or runs.
            if ((g_Moamoa->m_Flags & 1) != 0 && (part->m_Flags & (MOAMOA_PART_FLAG_NO_HIT | 1)) == 0) {
                std::string anime = mario->m_ModelLoads.m_AnimeNames[0].c_str();
                if (anime == "静止" || anime == "歩き" || anime == "走り" ||
                    (mario->isState(wld::fld::player::STATE_KAITEN_HAMMER_START) &&
                     static_cast<wld::fld::player::state::HammerKaiten*>(
                         mario->m_StateManager->m_States[wld::fld::player::STATE_KAITEN_HAMMER_START].get())
                             ->m_Step >= 0) ||
                    static_cast<u32>(mario->m_Pera->m_Type - wld::chr::PERA_SLIT) < 2 ||
                    std::string_view(mario->m_Style->m_Name) == "MarioYoshiRide") {
                    if (marioY > 6.0f && g_Moamoa->m_MarioDist > 3.0f && g_Moamoa->m_MarioDist < 10.0f && i % 5 == 0) {
                        if ((part->m_Flags & MOAMOA_PART_FLAG_JUMP) == 0) {
                            part->m_State = MOAMOA_PART_STATE_AWAY;
                        } else {
                            part->m_ReturnState = MOAMOA_PART_STATE_AWAY;
                        }
                    }
                }
            }

            switch (part->m_State) {
            case MOAMOA_PART_STATE_IDLE: {
                u16 flags = part->m_Flags;
                if ((flags & MOAMOA_PART_FLAG_WALL) == 0) {
                    f32 rad = DegToRad(RandRange(0.0f, 360.0f));
                    f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 0.5f;
                    if ((flags & MOAMOA_PART_FLAG_SPARE) == 0) {
                        f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -0.5f;
                        f32 speed = RandRange(0.03f, 0.05f);
                        f32 gravity = RandRange(0.05f, 0.08f);
                        StartJump(x, 7.54f, z, speed, gravity, npc, part, part->m_State);
                    } else {
                        f32 speed = RandRange(0.03f, 0.05f);
                        f32 gravity = RandRange(0.025f, 0.04f);
                        StartJump(x, 7.54f, -3.1f, speed, gravity, npc, part, part->m_State);
                    }
                }
                break;
            }
            case MOAMOA_PART_STATE_NEAR: {
                f32 dir = g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f) +
                          (npc->pos.get_x() >= mario->m_Position.get_x() ? 90.0f : -90.0f);
                f32 rad = DegToRad(dir);
                f32 y = npc->pos.get_y();
                u16 next = marioY > 6.0f && g_Moamoa->m_MarioDist < 10.0f ? part->m_State : MOAMOA_PART_STATE_IDLE;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f;
                StartJump(x, y, z, 0.1f, 0.04f, npc, part, next);
                break;
            }
            case MOAMOA_PART_STATE_AWAY: {
                f32 dir = g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f) + 180.0f;
                f32 rad = DegToRad(dir);
                f32 dist = g_Moamoa->m_MarioDist;
                f32 y = npc->pos.get_y();
                u16 next = marioY > 6.0f && dist < 10.0f ? part->m_State : MOAMOA_PART_STATE_IDLE;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -3.0f;
                StartJump(x, y, z, 0.2f, 0.08f, npc, part, next);
                touching |= dist < 4.0f && y - 0.5f <= marioY;
                break;
            }
            case MOAMOA_PART_STATE_JUMP: {
                f32 timer = part->m_JumpTimer;
                f32 t = timer / part->m_JumpTime;
                npc->pos.set_z((1.0f - t) * part->m_JumpStart.get_z() + t * part->m_JumpGoal.get_z());
                npc->pos.set_x((1.0f - t) * part->m_JumpStart.get_x() + t * part->m_JumpGoal.get_x());
                npc->pos.set_y(part->m_JumpStart.get_y() + timer * part->m_JumpVy +
                               timer * timer * part->m_JumpGravity * -0.5f);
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
                    part->m_State = part->m_ReturnState;
                    if (part->m_State == MOAMOA_PART_STATE_FUSED) {
                        npc->flags |= 2;
                        npc->dir = 90.0f;
                    } else if (part->m_State == MOAMOA_PART_STATE_HIDDEN) {
                        HidePart(part, npc);
                    }
                }
                break;
            case MOAMOA_PART_STATE_FUSE:
            case MOAMOA_PART_STATE_HIDDEN:
            case 0x3c:
                part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 0.0f) {
                    part->m_StateTimer = 0.0f;
                    part->m_State++;
                }
                break;
            case MOAMOA_PART_STATE_GATHER: {
                math::Vec3& base = g_Moamoa->m_BasePos;
                f32 bx = base.get_x() - npc->pos.get_x();
                f32 bz = base.get_z() - npc->pos.get_z();
                if (std::sqrt(bx * bx + bz * bz) > 3.1f) {
                    f32 rad = DegToRad(math::CalcDir(base.get_x() - npc->pos.get_x(), base.get_z() - npc->pos.get_z()));
                    f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                    f32 y = x >= 190.0f ? 7.81f : 7.54f;
                    f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -3.0f;
                    StartJump(x, y, z, 0.3f, 0.15f, npc, part, part->m_State);
                } else {
                    math::Vec3 pos(1.0f, 1.0f, 1.0f);
                    GetBonePos(part, &pos);
                    math::Vec3 goal = pos + part->m_Offset;
                    StartJump(goal.get_x(), goal.get_y(), goal.get_z(), 0.3f, 0.16f, npc, part, MOAMOA_PART_STATE_FUSED);
                    part->m_Flags |= MOAMOA_PART_FLAG_FUSED;
                    npc->flags |= 5;
                }
                break;
            }
            case MOAMOA_PART_STATE_STOMPED:
            case MOAMOA_PART_STATE_STOMPED + 1:
            case MOAMOA_PART_STATE_STOMPED + 2: {
                f32 fromX = marioPos.get_x();
                f32 fromZ = marioZ;
                if ((part->m_Flags & MOAMOA_PART_FLAG_BASE) != 0) {
                    fromX = g_Moamoa->m_BasePos.get_x();
                    fromZ = g_Moamoa->m_BasePos.get_z();
                }
                f32 dir = math::CalcDir(npc->pos.get_x() - fromX, npc->pos.get_z() - fromZ);
                f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                math::Vec3 from = npc->pos;
                u16 next = part->m_State + 1;
                f32 x = from.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 y = from.get_y();
                f32 z = from.get_z() + nn::util::CosEst(rad) * -1.5f;
                StartJump(x, y, z, 0.1f, 0.1f, npc, part, next, true);
                break;
            }
            case MOAMOA_PART_STATE_SHRINK:
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer >= 30.0f) {
                    npc->scale = math::Vec3(0.0f, 0.0f, 0.0f);
                    part->m_State = MOAMOA_PART_STATE_HIDDEN;
                } else {
                    npc->scale.set_y(npc->scale.get_y() * 0.9f * 0.9f);
                }
                break;
            case MOAMOA_PART_STATE_HIT: {
                f32 rad = DegToRad(RandRange(135.0f, 225.0f));
                f32 dist = RandRange(30.0f, 50.0f);
                f32 y = s_BasePos.get_y();
                f32 x = npc->pos.get_x() + dist * nn::util::SinEst(rad);
                f32 z = npc->pos.get_z() - dist * nn::util::CosEst(rad);
                f32 speed = RandRange(0.5f, 0.6f);
                f32 gravity = RandRange(0.02f, 0.03f);
                StartJump(x, y, z, speed, gravity, npc, part, MOAMOA_PART_STATE_HIDDEN);
                break;
            }
            case MOAMOA_PART_STATE_FLY: {
                part->m_JumpTimer += pouch::g_PouchData->fieldTimeStep;
                if (part->m_JumpTime <= part->m_JumpTimer) {
                    HidePart(part, npc);
                    break;
                }
                part->m_JumpGoal.set_x(part->m_JumpGoal.get_x() + part->m_JumpVy * pouch::g_PouchData->fieldTimeStep);
                part->m_JumpGoal.set_y(part->m_JumpGoal.get_y() + part->m_JumpSpeed * pouch::g_PouchData->fieldTimeStep);
                part->m_JumpGoal.set_z(part->m_JumpGoal.get_z() + part->m_JumpGravity * pouch::g_PouchData->fieldTimeStep);
                npc->pos.set_x(npc->pos.get_x() + part->m_JumpGoal.get_x());
                npc->pos.set_y(npc->pos.get_y() + part->m_JumpGoal.get_y());
                npc->pos.set_z(npc->pos.get_z() + part->m_JumpGoal.get_z());
                break;
            }
            case MOAMOA_PART_STATE_RETURN: {
                npc->mtx = math::Mtx43::Identity();
                f32 cameraX = vgetq_lane_f32(camera->m_View->m_Eye._v, 0);
                if (cameraX - npc->pos.get_x() > 25.0f || npc->pos.get_x() - cameraX > 25.0f) {
                    npc->flags |= 1;
                    npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
                    part->m_Flags = 0;
                    part->m_State = MOAMOA_PART_STATE_IDLE;
                    SetPartAnim(part, "モアモア", "N_WaitA1");
                    part->m_StateTimer = 0.0f;
                }
                break;
            }
            case MOAMOA_PART_STATE_CIRCLE: {
                part->m_JumpSpeed = RandRange(0.0f, 20.0f);
                f32 r = RandRange(0.0f, 1.0f);
                part->m_StateTimer = 0.0f;
                part->m_State++;
                part->m_JumpGravity = part->m_JumpSpeed * 30.0f / 200.0f * r + 0.0f;
            }
                [[fallthrough]];
            case MOAMOA_PART_STATE_CIRCLE + 1: {
                f32 fade = part->m_StateTimer < 200.0f ? 1.0f : (800.0f - part->m_StateTimer) / 600.0f;
                if (fade < 0.0f) {
                    fade = 0.0f;
                    part->m_Flags |= MOAMOA_PART_FLAG_FUSED;
                }
                math::Vec3& base = g_Moamoa->m_BasePos;
                f32 rad = static_cast<f32>(pouch::g_PouchData->vCount + i) * 0.25f;
                f32 radius = part->m_JumpGravity;
                npc->pos = math::Vec3(
                    npc->pos.get_x() + (base.get_x() + fade * radius * nn::util::SinEst(rad) - npc->pos.get_x()) / 15.0f,
                    npc->pos.get_y() + (base.get_y() + fade * part->m_JumpSpeed - npc->pos.get_y()) / 15.0f,
                    npc->pos.get_z() + (base.get_z() + fade * nn::util::CosEst(rad) * -radius - npc->pos.get_z()) / 15.0f);
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                break;
            }
            case MOAMOA_PART_STATE_FUSED: {
                math::Vec3 pos(1.0f, 1.0f, 1.0f);
                GetBonePos(part, &pos);
                npc->pos = pos + part->m_Offset;
                break;
            }
            case MOAMOA_PART_STATE_REMOVED:
                part->m_Flags |= MOAMOA_PART_FLAG_GONE;
                npc->flags = (npc->flags & ~1u) | 4;
                break;
            case MOAMOA_PART_STATE_BLOWN: {
                f32 rad = DegToRad(RandRange(225.0f, 315.0f));
                f32 speed = RandRange(0.2f, 0.3f);
                math::Vec3& base = g_Moamoa->m_BasePos;
                f32 bx = base.get_x() - npc->pos.get_x();
                f32 by = base.get_y() - 1.0f - npc->pos.get_y();
                part->m_StateTimer = (8.0f - std::sqrt(bx * bx + by * by)) * 0.125f * 300.0f;
                part->m_JumpGoal.set_x(speed * nn::util::SinEst(rad));
                part->m_JumpGoal.set_y(RandRange(0.1f, 0.2f));
                part->m_State++;
                part->m_JumpGoal.set_z(speed * -nn::util::CosEst(rad));
                break;
            }
            case MOAMOA_PART_STATE_BLOWN + 1:
                part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 0.0f) {
                    part->m_State++;
                }
                break;
            case MOAMOA_PART_STATE_BLOWN + 2: {
                math::Vec3& speed = part->m_JumpGoal;
                speed = math::Vec3(speed.get_x() * 1.1f, speed.get_y() * 1.02f, speed.get_z() * 1.1f);
                npc->pos = npc->pos + speed;
                math::Mtx43 rot;
                rot.SetRotateAxis('y', 12.0f);
                npc->flags &= ~2u;
                npc->mtx = rot * npc->mtx;
                if (npc->pos.get_x() < s_BasePos.get_x() - 100.0f) {
                    part->m_State = MOAMOA_PART_STATE_REMOVED;
                }
                break;
            }
            default:
                break;
            }

            // The parts the camera has left behind go round to its other side.
            if ((part->m_Flags & MOAMOA_PART_FLAG_NO_MOVE) == 0) {
                f32 x = npc->pos.get_x();
                f32 cameraX = vgetq_lane_f32(camera->m_View->m_Eye._v, 0);
                if (cameraX - x > 25.0f) {
                    x += 45.0f;
                    if (x < 187.5f) {
                        npc->pos.set_x(x);
                        if ((part->m_Flags & MOAMOA_PART_FLAG_WALL) != 0) {
                            if (std::fabs(std::fmod(x, 37.0f) - 20.5f) < 8.0f) {
                                npc->pos.set_y(intplGetValue(math::MOVE_TYPE_SIN_DECEL, 3.5f, 0.0f,
                                                             std::fabs(std::fmod(npc->pos.get_x(), 37.0f) - 20.5f), 8.0f) +
                                               part->m_WallY);
                            } else {
                                npc->pos.set_y(part->m_WallY);
                            }
                        }
                    }
                } else if (x - cameraX > 25.0f) {
                    x -= 45.0f;
                    if ((part->m_Flags & MOAMOA_PART_FLAG_WALL) == 0) {
                        if (x > 3.9f) {
                            npc->pos.set_x(x);
                        }
                    } else if (x > 2.0f) {
                        npc->pos.set_x(x);
                        if (std::fabs(std::fmod(x, 37.0f) - 20.5f) < 8.0f) {
                            npc->pos.set_y(intplGetValue(math::MOVE_TYPE_SIN, 3.5f, 0.0f,
                                                         std::fabs(std::fmod(npc->pos.get_x(), 37.0f) - 20.5f), 8.0f) +
                                           part->m_WallY);
                        } else if (npc->pos.get_x() < 4.0f) {
                            f32 r = RandRange(0.0f, 0.5f);
                            npc->pos.set_x(intplGetValue(math::MOVE_TYPE_LINEAR, 2.0f, 0.0f, npc->pos.get_y() + 2.0f, 12.54f) +
                                           r + 2.0f);
                        } else {
                            npc->pos.set_y(part->m_WallY);
                        }
                    }
                }
            }
            // And keep within the room.
            f32 x = npc->pos.get_x();
            if ((part->m_Flags & MOAMOA_PART_FLAG_NO_MOVE) == 0) {
                if (x > 200.0f) {
                    x = RandRange(0.0f, 0.5f) + 200.0f;
                    npc->pos.set_x(x);
                }
                if ((part->m_Flags & MOAMOA_PART_FLAG_WALL) == 0) {
                    if (x < 3.9f) {
                        x = RandRange(3.9f, 4.4f);
                    }
                    f32 z = npc->pos.get_z();
                    if (z <= -2.5f) {
                        z = -2.5f;
                    }
                    npc->pos = math::Vec3(x, npc->pos.get_y(), std::fmin(z, 7.5f));
                } else if (x < 2.0f) {
                    x = RandRange(2.0f, 2.5f);
                    npc->pos.set_x(x);
                }
            }
            part->m_LastX = x;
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
                if ((part->m_Anim | 2) == 2) {
                    npc->texId = std::uniform_int_distribution<s32>(anim.m_First, anim.m_First + anim.m_Num - 1)(
                        math::g_RandomEngine);
                } else {
                    npc->texId = anim.m_First + static_cast<s32>(t * static_cast<f32>(anim.m_Num - 1));
                }
                moamoa = g_Moamoa;
            }
        }
    }

    // The crowd pushes Mario back unless he holds the stick to the right.
    mario->m_MovePowerForPaperModeGame = false;
    mario->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
    if ((g_Moamoa->m_Flags & 0x18) == 0) {
        f32 byX = intplGetValue(math::MOVE_TYPE_LINEAR, 0.25f, 1.0f, marioPos.get_x(), 30.0f);
        f32 byZ = intplGetValue(math::MOVE_TYPE_LINEAR, 1.5f, 3.0f, std::fabs(2.0f - mario->m_Position.get_z()), 5.0f);
        push = std::fmax(push - static_cast<f32>(stomped), 0.0f);
        push = std::fmin(push * byX * byZ, 100.0f);
        f32 scale = 1.0f - intplGetValue(math::MOVE_TYPE_DECEL, 0.0f, 1.0f, push, 100.0f);
        if (hid::g_Manager->m_Sticks[0] > 0.0f) {
            moamoa = g_Moamoa;
            if (scale > moamoa->m_Scale) {
                moamoa->m_Scale += 1.0f / 60.0f;
            } else if (scale < moamoa->m_Scale) {
                moamoa->m_Scale = scale;
            }
            mario->m_MovePowerForPaperModeGame = false;
            mario->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
            mario->m_StickMoveScale = moamoa->m_Scale;
            if (moamoa->m_Scale < 1.0f) {
                touching = true;
            }
        } else {
            mario->m_MovePowerForPaperModeGame = false;
            mario->m_StickMoveScale = 1.0f;
            f32 power = (1.0f - scale) * -0.25f;
            mario->m_MovePower = math::Vec3(power, 0.0f, 0.0f);
            if (power < 0.0f) {
                touching = true;
            }
        }
    }

    // The loop of the push, while Mario walks into the crowd.
    if (!s_PushSe.isValid()) {
        if (mario->m_HitOffsetY >= 0.0f && mario->m_MoveVec.get_x() < 0.0f && push > 0.0f) {
            s_PushSe = mario->playSE("SE_EVT_rsh_MOA_Push_lp", 1.0f, 0.0f);
            s_PushTime = 0.0f;
        }
    } else if (mario->m_HitOffsetY < -0.1f || IsZero(mario->m_MoveVec.get_x())) {
        s_PushSe.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
    } else if (mario->m_MoveVec.get_x() > 0.0f) {
        s_PushTime += pouch::g_PouchData->fieldTimeStep;
        if (s_PushTime >= 30.0f) {
            s_PushSe.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
        }
    } else {
        s_PushTime = 0.0f;
    }

    if (g_Moamoa->m_FrameHits > 0) {
        collision::object::ObjRoot* marioRoot = reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape);
        if (IsShapeOn(marioRoot->FindShape("hammer_impact"))) {
            const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
            PlayFlyOffSe(math::Vec3(head.get_x(), head.get_y(), head.get_z()));
        }
        if (g_Moamoa->m_PartnerHit) {
            PlayFlyOffSe(wld::fld::party::g_Manager->m_Following->m_Position);
        }
    }
    if (mario->m_Position.get_y() <= 7.54f) {
        g_Moamoa->m_JumpCount = 0;
    }
    // The pad shakes every other frame the crowd pushes Mario.
    moamoa = g_Moamoa;
    if (touching && moamoa->m_TouchFrames++ > 0) {
        if ((moamoa->m_Flags & 0x10) == 0) {
            snd::se::PlayPos("", "VIB_NPC_tou_Touch", snd::fnd::Vec3(marioPos.get_x(), marioY, marioZ), snd::Fade(0.0f), 0.0f, 1.0f);
            moamoa = g_Moamoa;
        }
        moamoa->m_TouchFrames = 0;
    }
}

// Where `part` sits between its two bones of the base NPC: from the second bone's position to
// the first's by its place among the parts of its bone pair. The bones' world positions are
// those of the locators of the base model's current object (made on demand, their reference
// count raised); zero without a model.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from updateCrowd.
// 0x7100a6e0a0
__attribute__((noinline)) static void GetBonePos(const rsh_06::MoamoaPart* part, math::Vec3* pos) {
    wld::fld::npc::Npc* base = GetBaseNpc();
    gfx::models::DefaultObj* obj = base->m_ModelLoads.m_Model->getCurrentObj();
    math::Vec3 from(0.0f, 0.0f, 0.0f);
    math::Vec3 to(0.0f, 0.0f, 0.0f);
    if (obj != nullptr) {
        from = obj->m_Locators->add(rsh_06::g_Moamoa->m_Bones[static_cast<s16>(part->m_Bone)].m_From)->m_WorldPos;
        to = obj->m_Locators->add(rsh_06::g_Moamoa->m_Bones[static_cast<s16>(part->m_Bone)].m_To)->m_WorldPos;
    }
    f32 t = static_cast<f32>(part->m_BoneSlot) / static_cast<f32>(rsh_06::g_Moamoa->m_BoneCounts[static_cast<s16>(part->m_Bone)]);
    math::Vec3 near;
    near = from * t;
    math::Vec3 far;
    far = to * (1.0f - t);
    *pos = near + far;
}

// The fly-off sound at `pos`, louder the more parts were hit this frame.
// 0x7100a6e350
// FAKE: noinline (docs/FAKES.md): main calls it from updateCrowd.
__attribute__((noinline)) static void PlayFlyOffSe(const math::Vec3& pos) {
    s32 hits = rsh_06::g_Moamoa->m_FrameHits;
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
