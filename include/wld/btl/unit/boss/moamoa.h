#pragma once

// The Smorg's swarm (the unit boss/moamoa): 750 small moamoa drawn as the large crowd's poses
// (fld::nannpc::SetupWithCount, started by MoamoaOn) along the bone chains of the body, the
// tentacles and the mouth. Only what the boss natives use is mapped; the names follow the
// GameCube release's unit_boss_moamoa.c.

#include <random>

#include "math/vector.h"
#include "types.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

// ExtMoamoa::flags: the moamoa moves on its own (the circling of MoamoaGuruguru, the scattering
// of MoamoaBomb) instead of along its chain.
const u16 EXT_MOAMOA_FLAG_DRIVEN = 1;

// One moamoa of the swarm (0xa0 bytes).
struct ExtMoamoa {
    u16 flags;  // 0x00 (EXT_MOAMOA_FLAG_*)
    u16 flags2;  // 0x02 (only cleared, by MoamoaOn)
    u8 pad_4[0x10 - 0x4];
    // Its offset from its place on the chain.
    math::Vec3 pos;  // 0x10
    // The animation group it shows (ExtMoamoaWork::groups) and the field clock when that started.
    s16 group;  // 0x20
    // The group its pose's texture was last set from (-1 at first).
    s16 shownGroup;  // 0x22
    u8 pad_24[0x28 - 0x24];
    s64 time;   // 0x28
    // Its chain (ExtMoamoaWork::chainJoints), its place on it and that place as a fraction of
    // the chain's moamoa (0 at the chain's second joint, towards 1 at its first).
    s16 chain;  // 0x30
    s16 order;  // 0x32
    f32 ratio;  // 0x34
    // The model whose joints its chain runs between (one of ExtMoamoaWork::chainModels).
    ModelHandle model;  // 0x38
    // Its model (the GameCube release's group_tbl).
    s32 type;  // 0x58
    u8 pad_5c[0x60 - 0x5c];
    // The unit work naming the unit it belongs to; -1 once that unit is gone.
    const UnitWork* owner;  // 0x60
    u8 pad_68[0x70 - 0x68];
    // The circling's start position and the scattering's velocity; the circling's axis and the
    // scattering's position.
    math::Vec3 vel;   // 0x70
    math::Vec3 pos2;  // 0x80
    // The blinking of the MOAB-looking ones while the body has no limb left: started, shown
    // the other way, and the frames to the next change.
    bool blinkStarted;  // 0x90
    bool blinkFlip;     // 0x91
    u8 pad_92[0x94 - 0x92];
    f32 blinkTime;      // 0x94
    u8 pad_98[0xa0 - 0x98];
};
static_assert(sizeof(ExtMoamoa) == 0xa0, "ExtMoamoa layout");
static_assert(offsetof(ExtMoamoa, type) == 0x58, "ExtMoamoa layout");
static_assert(offsetof(ExtMoamoa, blinkTime) == 0x94, "ExtMoamoa layout");

// ExtMoamoaWork::chainModels: the body, tentacles C, B and A, and the mouth.
enum ExtMoamoaModelSlot {
    EXT_MOAMOA_MODEL_BODY = 0,
    EXT_MOAMOA_MODEL_TENTACLE_C = 1,
    EXT_MOAMOA_MODEL_TENTACLE_B = 2,
    EXT_MOAMOA_MODEL_TENTACLE_A = 3,
    EXT_MOAMOA_MODEL_MOUTH = 4,
    EXT_MOAMOA_MODEL_NUM = 5,
};

// The number of chains (g_MoamoaChainBones).
const s32 EXT_MOAMOA_CHAIN_NUM = 61;

// One animation group of the swarm (0x2c bytes): a character's motion, and the run of the
// large crowd's entries showing it.
struct ExtMoamoaGroup {
    char anim[0x10];  // 0x00
    char pose[0x10];  // 0x10
    f32 speed;        // 0x20
    s32 start;        // 0x24
    s32 num;          // 0x28
};
static_assert(sizeof(ExtMoamoaGroup) == 0x2c, "ExtMoamoaGroup layout");
static_assert(offsetof(ExtMoamoaGroup, num) == 0x28, "ExtMoamoaGroup layout");

// The swarm's work.
struct ExtMoamoaWork {
    // Only cleared (MoamoaOn).
    u16 flags;          // 0x00
    u8 pad_2[0x4 - 0x2];
    s32 count;          // 0x04
    ExtMoamoa* elems;   // 0x08
    s32 numGroups;      // 0x10
    ExtMoamoaGroup groups[32];  // 0x14
    // The moamoa on each chain, and the two joints each chain runs between, bone indices of its
    // model's skeleton, two a chain (only the first 61 chains are used).
    s16 chainNum[0x80];                     // 0x594
    s16 chainJoints[0x80 * 2];               // 0x694
    u8 pad_894[0x898 - 0x894];
    // The models the chains run on (EXT_MOAMOA_MODEL_*; empty while that unit has none). Only
    // their handle fields are copied: the work is allocated raw, so no constructor ran.
    ModelHandle chainModels[EXT_MOAMOA_MODEL_NUM];  // 0x898
    // The body's unit (MoamoaOn's argument).
    UnitWork bodyWork;  // 0x938
    u8 pad_948[0x950 - 0x948];
    // The centre the driven moamoa circle, the circling's angle and radius.
    math::Vec3 center;  // 0x950
    f32 angle;          // 0x960
    f32 radius;         // 0x964
    // The scale of the body's own moamoa and the one it eases to.
    f32 targetScale;    // 0x968
    f32 scale;          // 0x96c
    // The frames MoamoaBomb scatters the swarm at most.
    f32 bombTime;       // 0x970
    // 1 with the tentacles (Moamoa1On), 2 with the mouth (Moamoa2On), 0 before.
    s32 stage;          // 0x974
    u8 pad_978[0x980 - 0x978];
};
static_assert(sizeof(ExtMoamoaWork) == 0x980, "ExtMoamoaWork layout");
static_assert(offsetof(ExtMoamoaWork, bodyWork) == 0x938, "ExtMoamoaWork layout");
static_assert(offsetof(ExtMoamoaWork, stage) == 0x974, "ExtMoamoaWork layout");

// The swarm's work (0x71025b7a90).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) ExtMoamoaWork* moamoa_work;
// The random numbers of the natives (0x71025b70c8), seeded from a random device.
extern __attribute__((visibility("hidden"))) std::mt19937 moamoa_random_engine;

// The joints each chain of moamoa runs between (0x7100ecbdd8): tentacles C, B and A (0-17), the
// mouth (18-35), the legs (36-59) and the centre (60). Shared with the field's swarm (rsh_06).
// Defined in moamoa_bones.cpp: main reaches both through the GOT.
extern const char* g_MoamoaChainBones[EXT_MOAMOA_CHAIN_NUM][2];
// The bone the limbs' offsets are measured at (0x7100ecc1a8).
extern const char* g_MoamoaRootBone;

// Moves the swarm onto the tentacles (moamoa1_on) or the mouth (moamoa2_on).
void Moamoa1On();  // 0x7100702c10
void Moamoa2On();  // 0x7100703090
// Creates the swarm for the unit `unitId` (moamoa_on; the native evt_moamoa).
void MoamoaOn(s32 unitId);  // 0x71007033f0
// The large crowd's init and main hooks of the swarm (ext_moamoa_init, ext_moamoa_main).
void MoamoaExtInit();  // 0x7100703f00
void MoamoaExtMain();  // 0x71007040c0
// The body's scale after the parts the unit `unitId` lost; releases the swarm (2) once the unit
// is gone, else 0 (moamoa_set_bodyScale).
s32 MoamoaSetBodyScale(s32 unitId);  // 0x7100705040

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
