#pragma once

// What turns the controller into a character's keys (RTTI wld::chr::KeyControl, abstract, and
// wld::chr::KeyField, the field's). The key bits and the state's members are invented after
// KeyField::update (NAME_PROVENANCE.md).

#include "types.h"

namespace wld {
namespace chr {

// The keys of one character (the class name is not known).
struct KeyState {
    u32 hold;      // 0x00: held, after the mask
    u32 trigger;   // 0x04: pressed this frame
    u32 release;   // 0x08: released this frame
    u32 raw;       // 0x0c: the keys before the mask
    u32 mask;      // 0x10: keys ignored
    u32 prevMask;  // 0x14: the mask of the last update
    u32 keep;      // 0x18: held keys kept while masked
    f32 stickX;    // 0x1c
    f32 stickY;    // 0x20
    // The stick reads as centred until it points against `lockDir`.
    bool stickLocked;  // 0x24
    f32 lockDirX;      // 0x28
    f32 lockDirY;      // 0x2c
};
static_assert(offsetof(KeyState, keep) == 0x18, "KeyState layout");
static_assert(offsetof(KeyState, lockDirY) == 0x2c, "KeyState layout");

// KeyState bit of the stick out of its centre (also used to mask the stick).
const u32 KEY_STICK = 0x10;

class KeyControl {
public:
    // Reads this frame's keys into `state` (slot 0).
    virtual void update(KeyState* state) = 0;
    virtual ~KeyControl();  // 0x710041fd18
};

// The field's keys: the joy pad of hid::Manager.
class KeyField : public KeyControl {
public:
    void update(KeyState* state) override;  // 0x710041fb74
};

// The holder of the field keys every player shares (wld::fld::player::Player's constructor
// makes the holder and the keys on first use).
extern KeyField** g_KeyFieldHolder;

}  // namespace chr
}  // namespace wld
