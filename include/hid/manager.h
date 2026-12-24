#pragma once

// The game's input manager: the pads it owns and the buttons and sticks the rest of the game reads.

#include <arm_neon.h>

#include "hid/base_pad.h"
#include "nn/os/os_ReaderWriterLock.h"
#include "nn/os/os_TimerEvent.h"
#include "types.h"

namespace hid {

// Bits of the button masks of hid::Manager, in the order the script's hid natives test them.
const u32 PAD_A = 1u << 0;
const u32 PAD_B = 1u << 1;
const u32 PAD_X = 1u << 2;
const u32 PAD_Y = 1u << 3;
const u32 PAD_STICK_L = 1u << 4;
const u32 PAD_STICK_R = 1u << 5;
const u32 PAD_MINUS = 1u << 6;
const u32 PAD_PLUS = 1u << 7;
const u32 PAD_START = 1u << 8;
const u32 PAD_SELECT = 1u << 9;
const u32 PAD_ZL = 1u << 10;
const u32 PAD_ZR = 1u << 11;
const u32 PAD_L = 1u << 12;
const u32 PAD_R = 1u << 13;
const u32 PAD_TOUCH = 1u << 14;
const u32 PAD_UP = 1u << 15;
const u32 PAD_DOWN = 1u << 16;
const u32 PAD_LEFT = 1u << 17;
const u32 PAD_RIGHT = 1u << 18;
const u32 PAD_LS_UP = 1u << 19;
const u32 PAD_LS_DOWN = 1u << 20;
const u32 PAD_LS_LEFT = 1u << 21;
const u32 PAD_LS_RIGHT = 1u << 22;
const u32 PAD_RS_UP = 1u << 23;
const u32 PAD_RS_DOWN = 1u << 24;
const u32 PAD_RS_LEFT = 1u << 25;
const u32 PAD_RS_RIGHT = 1u << 26;

/** One bit per button (the game's own order, not nn::hid's). */
struct Buttons {
    u32 a : 1;
    u32 b : 1;
    u32 x : 1;
    u32 y : 1;
    u32 : 6;
    u32 zL : 1;
    u32 zR : 1;
    u32 l : 1;
    u32 r : 1;
    u32 : 1;
    u32 up : 1;
    u32 down : 1;
    u32 left : 1;
    u32 right : 1;
    u32 lsUp : 1;
    u32 lsDown : 1;
    u32 lsLeft : 1;
    u32 lsRight : 1;
    u32 rsUp : 1;
    u32 rsDown : 1;
    u32 rsLeft : 1;
    u32 rsRight : 1;
    u32 : 5;
};

/** The input manager (0x4a0 bytes, made at start-up). */
class Manager {
public:
    // Builds the pads, reads which controllers are connected and the operation mode.
    Manager();
    /**
     * Updates the three pads and copies the joy pad's buttons and sticks to m_PadHold onward; then follows
     * the controllers being connected and the operation mode.
     */
    bool main();

    /**
     * The pads the manager owns, built in place: a hid::DebugPad at 0 (the manager's own button masks are
     * its BasePad fields), a hid::JoyPad at 0x1b0 and a hid::DebugInput at 0x2e0.
     */
    struct Pads {
        Pads() {}
        DebugPad m_DebugPad;      // 0x000
        JoyPad m_JoyPad;          // 0x1b0
        DebugInput m_DebugInput;  // 0x2e0
        u8 pad_3e8[0x3f0 - 0x3e8];
    };
    union {
        Pads m_Pads;
        /** The fields of the pads that the rest of the game reads, by offset. */
        struct {
            u8 pad_0[0x8];
            Buttons m_Hold;     // held this frame
            Buttons m_Repeat;   // held, with key repeat
            Buttons m_Trigger;  // pressed this frame
            Buttons m_Release;  // released this frame
            u8 pad_18[0x2b8 - 0x18];
            /** The controller vibration (snd::TargetVibration makes its players on its motors). */
            class JoyVibration* m_JoyVibration;  // 0x2b8
            u8 pad_2c0[0x2c1 - 0x2c0];
            // The console is in handheld mode.
            bool m_IsHandheld;
            // A Pro Controller (full key) is in use: the menus show its button pictures.
            bool m_IsFullKey;  // 0x2c2
            u8 pad_2c3[0x3f0 - 0x2c3];
        };
    };
    // The buttons (PAD_*): held, repeating, just pressed and just released, in the same bit order as Buttons.
    u32 m_PadHold = 0;
    u32 m_PadRepeat = 0;
    u32 m_PadTrigger = 0;
    u32 m_PadRelease = 0;
    // The left stick's x and y, then the right stick's.
    float32x4_t m_Sticks = {};
    // 0x410: + and - count as PAD_START and PAD_SELECT, not PAD_PLUS and PAD_MINUS; nothing seen sets it
    u8 m_ReadStartSelect = 0;
    u8 reserved_411 = 1;
    u8 pad_412[0x418 - 0x412];
    // The lock of m_ResumeCount (the notification thread counts a resume under it).
    nn::os::ReaderWriterLock m_ResumeLock;  // 0x418
    s32 m_ResumeCount = 0;                  // 0x448: set to 1 on a resume notification
    u8 pad_44c[0x450 - 0x44c];
    nn::os::TimerEventType m_Timer;         // 0x450
    // Set when the console is docked (sys::NotificationMessage).
    bool m_IsConsoleMode;                   // 0x490
    // The first player's controller and the handheld one were connected in the last frame.
    bool m_No1Connected;                    // 0x491
    bool m_HandheldConnected;               // 0x492
    bool m_DisconnectPending;               // 0x493: m_Timer runs until the controller screen shows
    bool m_OperationMode;                   // 0x494: the console was out of its dock in the last frame
};
static_assert(sizeof(Manager) == 0x4a0, "Manager layout");
static_assert(offsetof(Manager, m_IsConsoleMode) == 0x490, "Manager layout");
static_assert(offsetof(Manager, m_OperationMode) == 0x494, "Manager layout");
static_assert(sizeof(Manager::Pads) == 0x3f0, "Manager::Pads layout");
static_assert(offsetof(Manager::Pads, m_DebugInput) == 0x2e0, "Manager::Pads layout");

extern Manager* g_Manager;

}  // namespace hid
