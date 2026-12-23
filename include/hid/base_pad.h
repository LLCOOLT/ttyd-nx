#pragma once

// hid::BasePad (RTTI name): one controller's buttons, as the input manager keeps them (three of
// them, 0x130 bytes apart, with the manager's own button masks in the first). A pad either reads
// its own device or forwards to another pad. The member names are invented (NAME_PROVENANCE.md).

#include "types.h"

namespace hid {

class BasePad {
public:
    // The number of buttons in a mask (PAD_A to PAD_RS_RIGHT in script/game.h).
    static const s32 BUTTON_COUNT = 27;
    // Frames a button is held before it starts to repeat, and frames between two repeats.
    static const s32 REPEAT_DELAY = 20;
    static const s32 REPEAT_INTERVAL = 4;

    // Starts with no button held and nothing to forward to.
    BasePad() : m_Hold(0), m_Repeat(), m_Trigger(0), m_Release(0), m_HoldFrames(), m_RepeatFrames(), m_Sticks(), m_Source(nullptr) {}

    // hold is noescape so BasicAA knows the call's vtable loads can't touch it: the post-RA
    // scheduler then puts update()'s `add x1` before the `str wzr` as main does.
    // FAKE: noescape.
    virtual void read(u32* hold __attribute__((noescape)), f32 (*sticks)[4]) = 0;

    // Reads the buttons and works out which were pressed, released and repeated since the last
    // call (0x71003115c8).
    void update();

    u32 m_Hold;     // 0x08: the buttons held now
    u32 m_Repeat[1];  // 0x0c: pressed now, or held long enough to repeat
    u32 m_Trigger;  // 0x10: pressed since the last update
    u32 m_Release;  // 0x14: released since the last update
    // Frames each button has been held, and frames since its last repeat (counted in the time
    // manager's root rate).
    f32 m_HoldFrames[BUTTON_COUNT];    // 0x18
    f32 m_RepeatFrames[BUTTON_COUNT];  // 0x84
    f32 m_Sticks[4];                   // 0xf0
    BasePad* m_Source;                 // 0x100: reads for this pad, if not null
};
static_assert(sizeof(BasePad) == 0x108, "BasePad layout");
static_assert(offsetof(BasePad, m_Source) == 0x100, "BasePad layout");

// The controllers the console reads through nn::hid (RTTI hid::JoyPad; 0x130 bytes). The member
// names are invented.
class JoyPad : public BasePad {
public:
    // The rumble and motion state built at start-up (0x238 bytes, constructor 0x7100276ea4; not
    // traced further).
    struct Device;

    JoyPad();  // 0x71003116d0
    // Reads the handheld controller, two Joy-Con or a Pro Controller, whichever is connected
    // (0x71003117dc).
    void read(u32* hold, f32 (*sticks)[4]) override;

    Device* m_Device;          // 0x108
    bool m_IsJoyDual;          // 0x110: two Joy-Con are read
    bool m_IsHandheld;         // 0x111: the handheld controller is read
    bool m_IsFullKey;          // 0x112: a Pro Controller is read
    u8 pad_113[0x130 - 0x113];
};
static_assert(sizeof(JoyPad) == 0x130, "JoyPad layout");
static_assert(offsetof(JoyPad, m_Device) == 0x108, "JoyPad layout");
static_assert(offsetof(JoyPad, m_IsFullKey) == 0x112, "JoyPad layout");

// The debug controller (RTTI hid::DebugPad): reads nothing in this build.
class DebugPad : public BasePad {
public:
    // Clears the buttons and the sticks (0x71003116c0).
    void read(u32* hold, f32 (*sticks)[4]) override;

    u8 pad_108[0x158 - 0x108];
    // Cleared when the pad is built (not traced further).
    u8 m_State[0x191 - 0x158] = {};
    bool m_IsConnected = false;  // 0x191
    u8 pad_192[0x1b0 - 0x192];
};
static_assert(sizeof(DebugPad) == 0x1b0, "DebugPad layout");
static_assert(offsetof(DebugPad, m_IsConnected) == 0x191, "DebugPad layout");

// Another pad that reads nothing in this build (RTTI hid::DebugInput).
class DebugInput : public BasePad {
public:
    // Clears the buttons and the sticks (0x710090df08).
    void read(u32* hold, f32 (*sticks)[4]) override;
};

}  // namespace hid
