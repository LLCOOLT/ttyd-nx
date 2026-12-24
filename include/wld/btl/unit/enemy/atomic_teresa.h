#pragma once

// The Atomic Boo's swarm of small Boos (the unit enemy/atomic_teresa), drawn as the large crowd's
// poses (fld::nannpc::SetupWithCount, started by the script function teresa_entry). The names follow the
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

// AtmTeresa::state (the GameCube game's numbers).
const u8 ATM_TERESA_STATE_NONE = 0;  // hidden
// The startle: the Boos come out of the Atomic Boo, circle the target, frighten it and go back.
const u8 ATM_TERESA_STATE_BIKKURI = 1;            // set by teresa_appear_bikkuri
const u8 ATM_TERESA_STATE_BIKKURI_APPEAR = 5;     // grows and flies out for 50 frames
const u8 ATM_TERESA_STATE_BIKKURI_MOVE = 9;       // to the circle around the target
const u8 ATM_TERESA_STATE_BIKKURI_CIRCLE = 10;
const u8 ATM_TERESA_STATE_BIKKURI_END = 15;       // still circles, until all have come here (teresa_wait_bikkuri)
const u8 ATM_TERESA_STATE_BIKKURI_COVER = 18;     // covers its face
const u8 ATM_TERESA_STATE_BIKKURI_COVERED = 19;
const u8 ATM_TERESA_STATE_BIKKURI_SURPRISE = 20;  // shows it
const u8 ATM_TERESA_STATE_BIKKURI_BACK = 23;      // chooses a place at the Atomic Boo
const u8 ATM_TERESA_STATE_BIKKURI_BACK_MOVE = 25;
const u8 ATM_TERESA_STATE_GATHERED = 30;          // back at the Atomic Boo (teresa_wait_bikkuri2)
const u8 ATM_TERESA_STATE_SHRINK = 31;
// The breath: the Boos stream out of the Atomic Boo's mouth to the target and go back.
const u8 ATM_TERESA_STATE_BREATH_HIT = 51;     // set by the attack that hits
const u8 ATM_TERESA_STATE_BREATH_MISS = 52;    // and by the one that misses
const u8 ATM_TERESA_STATE_BREATH_APPEAR = 53;  // the Atomic Boo gets smaller
const u8 ATM_TERESA_STATE_BREATH_MOVE = 55;
const u8 ATM_TERESA_STATE_BREATH_END = 60;     // at the end of the stream (teresa_wait_breath)
const u8 ATM_TERESA_STATE_BREATH_BACK = 63;    // chooses a place at the Atomic Boo
const u8 ATM_TERESA_STATE_BREATH_BACK_MOVE = 65;
const u8 ATM_TERESA_STATE_BREATH_GATHERED = 70;  // back at the Atomic Boo (teresa_wait_breath2)
const u8 ATM_TERESA_STATE_BREATH_SHRINK = 71;

/** The swarm's crowd entries, drawn by teresa_entry's SetupWithCount. */
extern const fld::nannpc::Entry teresa_ext_entries[];

// AtmTeresa::animType.
const u8 ATM_TERESA_ANIM_FLOAT = 0;   // texture frames 0-7 looping
const u8 ATM_TERESA_ANIM_GATHER = 1;  // texture 8, then 9-15

/** One small Boo (0x60 bytes). */
struct AtmTeresa {
    u8 state;      // 0x00 (ATM_TERESA_STATE_*)
    u8 animType;   // 0x01 (ATM_TERESA_ANIM_*)
    u8 pad_2[0x4 - 0x2];
    f32 animFrame;  // 0x04
    // Frames to stay still before moving, and the frames of the state.
    f32 wait;   // 0x08
    f32 timer;  // 0x0c
    math::Vec3 vel;     // 0x10
    math::Vec3 start;   // 0x20
    math::Vec3 target;  // 0x30
    // The curve of the move from start to target (math::MOVE_TYPE_*).
    u8 intplMode;  // 0x40
    u8 pad_41[0x48 - 0x41];
    // The sound the Boo plays, moved with it.
    snd::Handle se;  // 0x48
    u8 pad_58[0x60 - 0x58];
};
static_assert(sizeof(AtmTeresa) == 0x60, "AtmTeresa layout");
static_assert(offsetof(AtmTeresa, start) == 0x20, "AtmTeresa layout");
static_assert(offsetof(AtmTeresa, se) == 0x48, "AtmTeresa layout");

// The small Boos (allocated by TeresaExtInit) and the swarm's turn, 0 to 360.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) AtmTeresa* teresa;
extern __attribute__((visibility("hidden"))) f32 teresa_count;
// The Atomic Boo's unit (atmic_teresa_id_set), its attack's target and part (target_id_set), and the scale the
// Atomic Boo eases to.
extern __attribute__((visibility("hidden"))) s32 atmic_teresa_id;
extern __attribute__((visibility("hidden"))) s32 target_unit_id;
extern __attribute__((visibility("hidden"))) s32 target_parts_id;
extern __attribute__((visibility("hidden"))) f32 atmic_teresa_scale;

/** The large crowd's init and main hooks of the swarm (teresa_ext_init, teresa_ext_main). */
void TeresaExtInit();
void TeresaExtMain();
/**
 * The bodies of the script functions teresa_wait_breath and teresa_wait_breath2: 2 once all 30 Boos reached the end
 * of the breath's stream, or are back from it, and were sent on; else 0.
 */
s32 TeresaWaitBreath();
s32 TeresaWaitBreath2();

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
