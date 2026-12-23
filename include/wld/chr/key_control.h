#pragma once

// What turns the controller into a character's keys (wld::chr::KeyControl, abstract, and wld::chr::KeyField,
// the field's). The names of the key bits and members are invented after KeyField::update.

#include "types.h"

namespace wld {
namespace chr {

/** The keys of one character (the class name is not known). */
struct KeyState {
    u32 hold = 0;      // 0x00: held, after the mask
    u32 trigger = 0;   // 0x04: pressed this frame
    u32 release = 0;   // 0x08: released this frame
    u32 raw = 0;       // 0x0c: the keys before the mask
    u32 mask = 0;      // 0x10: keys ignored
    u32 prevMask = 0;  // 0x14: the mask of the last update
    u32 keep = 0;      // 0x18: held keys kept while masked
    f32 stickX = 0.0f;    // 0x1c
    f32 stickY = 0.0f;    // 0x20
    // The stick reads as centred until it points against `lockDir`.
    bool stickLocked = false;    // 0x24
    u8 reserved_25[0x28 - 0x25] = {};
    f32 lockDirX = 0.0f;      // 0x28
    f32 lockDirY = 0.0f;      // 0x2c
};
static_assert(offsetof(KeyState, keep) == 0x18, "KeyState layout");
static_assert(offsetof(KeyState, lockDirY) == 0x2c, "KeyState layout");

// KeyState bit of the stick out of its centre (also used to mask the stick).
const u32 KEY_STICK = 0x10;

class KeyControl {
public:
    /** Reads this frame's keys into `state` (slot 0). */
    virtual void update(KeyState* state) = 0;
    virtual ~KeyControl();
};

/** The field's keys: the joy pad of hid::Manager. */
class KeyField : public KeyControl {
public:
    void update(KeyState* state) override;
};

// The holder of the field keys every player shares (wld::fld::player::Player's constructor
// makes the holder and the keys on first use).
extern KeyField** g_KeyFieldHolder;

}  // namespace chr
}  // namespace wld
