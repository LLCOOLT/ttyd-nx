#pragma once

// The Atomic Boo's swarm of small Boos (the unit enemy/atomic_teresa), drawn as the large crowd's
// poses (fld::nannpc::SetupWithCount, started by the native teresa_entry). The names follow the
// GameCube release's unit_atmic_teresa.c.

#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace wld {
namespace fld {
namespace nannpc {
struct Entry;
}
}  // namespace fld
}  // namespace wld

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

// The number of small Boos.
const s32 ATM_TERESA_NUM = 30;
// The small Boos that take part in the startle (teresa_appear_bikkuri).
const s32 ATM_TERESA_BIKKURI_NUM = 8;

// AtmTeresa::state values the natives set or wait for (the GameCube release's numbers).
const u8 ATM_TERESA_STATE_BIKKURI = 1;       // the startle (teresa_appear_bikkuri)
const u8 ATM_TERESA_STATE_BIKKURI_END = 15;  // its end (teresa_wait_bikkuri)
const u8 ATM_TERESA_STATE_GATHERED = 30;     // gathered into the Atomic Boo (teresa_wait_bikkuri2)
const u8 ATM_TERESA_STATE_SHRINK = 31;       // shrinking away
const u8 ATM_TERESA_STATE_BREATH_HIT = 51;   // the breath attack's stream, on target
const u8 ATM_TERESA_STATE_BREATH_MISS = 52;  // and missed

// The swarm's crowd entries (0x7100edf510), drawn by teresa_entry's SetupWithCount.
extern const fld::nannpc::Entry teresa_ext_entries[];

// AtmTeresa::animType.
const u8 ATM_TERESA_ANIM_FLOAT = 0;   // texture frames 0-7 looping
const u8 ATM_TERESA_ANIM_GATHER = 1;  // texture 8, then 9-15

// One small Boo (0x60 bytes).
struct AtmTeresa {
    u8 state;      // 0x00
    u8 animType;   // 0x01 (ATM_TERESA_ANIM_*)
    u8 pad_2[0x4 - 0x2];
    f32 animFrame;  // 0x04
    // Frames to stay still before moving, and the frames of the state.
    f32 wait;   // 0x08
    f32 timer;  // 0x0c
    math::Vec3 vel;     // 0x10
    math::Vec3 start;   // 0x20
    math::Vec3 target;  // 0x30
    // The curve of the move from start to target (IntplValue).
    u8 intplMode;  // 0x40
    u8 pad_41[0x48 - 0x41];
    // The sound the Boo plays, moved with it.
    snd::Handle se;  // 0x48
    u8 pad_58[0x60 - 0x58];
};
static_assert(sizeof(AtmTeresa) == 0x60, "AtmTeresa layout");
static_assert(offsetof(AtmTeresa, start) == 0x20, "AtmTeresa layout");
static_assert(offsetof(AtmTeresa, se) == 0x48, "AtmTeresa layout");

// The small Boos (0x71025b8a50, allocated by TeresaExtInit) and the swarm's turn, 0 to 360
// (0x71025b8a98).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) AtmTeresa* teresa;
extern __attribute__((visibility("hidden"))) f32 teresa_count;
// The Atomic Boo's unit (atmic_teresa_id_set), its attack's target and part (target_id_set), and
// the scale the Atomic Boo eases to (0x7100edf6a8-0x7100edf6b4).
extern __attribute__((visibility("hidden"))) s32 atmic_teresa_id;
extern __attribute__((visibility("hidden"))) s32 target_unit_id;
extern __attribute__((visibility("hidden"))) s32 target_parts_id;
extern __attribute__((visibility("hidden"))) f32 atmic_teresa_scale;

// The large crowd's init and main hooks of the swarm (teresa_ext_init, teresa_ext_main).
void TeresaExtInit();  // 0x7100706460
void TeresaExtMain();  // 0x7100706670
// The bodies of the natives teresa_wait_breath and teresa_wait_breath2: 2 once all 30 Boos
// reached the end of the breath attack's stream (60) or its return (70) and were moved on, else
// 0.
s32 TeresaWaitBreath();   // 0x7100708030
s32 TeresaWaitBreath2();  // 0x71007082b0

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
