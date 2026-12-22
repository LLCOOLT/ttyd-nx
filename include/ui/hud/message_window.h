#pragma once

// The HUD's message windows (unit ui/hud/selector): ten slots, each holding a msg::Message and
// the work of the natives that print in it, run every frame by their main callback. The design
// follows the GameCube game's window driver (windowEntry, windowMain, windowReInit) and message
// driver (msgWindow_Entry, msgWindow_Add, msgWindow_Continue, msgWindow_ForceClose); the names
// are taken from there (NAME_PROVENANCE.md).

#include <stddef.h>

#include "math/vector.h"
#include "msg/handle.h"
#include "msg/message.h"
#include "types.h"

namespace ui {
namespace hud {

class Selector;

// The work of one window's message (GameCube MsgWinData). Only what the natives touch is mapped.
struct MessageWindowOwner {
    enum Flag {
        FLAG_BATTLE_UNIT = 0x8,  // a battle unit speaks (m_UnitId)
    };

    const char* m_Label;  // 0x00: the message's label (CloseMessage matches it)
    u32 m_Flags;          // 0x08: FLAG_*
    u8 pad_0c[0x30 - 0x0c];
    s64 m_ContinueTime;  // 0x30: the field time of the last Continue
    u8 pad_38[0xf210 - 0x38];
    char m_SpeakerName[0x40];  // 0xf210: the speaker's NPC or partner name
    s32 m_UnitId;              // 0xf250: the battle unit that speaks (FLAG_BATTLE_UNIT)
    u8 pad_f254[0xf290 - 0xf254];
    // The speaker's animations while talking and while waiting (SetMessageTalkPose).
    char m_TalkPose[0x40];  // 0xf290
    char m_StayPose[0x40];  // 0xf2d0
};

// One slot (0xb0 bytes; GameCube WindowEntry).
struct MessageWindow {
    enum Flag {
        FLAG_OPEN = 0x1,  // the slot is used
        FLAG_BUSY = 0x2,  // the message prints on (Continue waits until it is cleared)
    };
    // The tail settings TogeSetUpdate gives the window (m_TogeStyle).
    // FIXME: the names are read from TogeSetUpdate alone.
    enum TogeStyle {
        TOGE_STYLE_SHOW = 0x1,
        TOGE_STYLE_FIXED = 0x2,
        TOGE_STYLE_RIGHT = 0x4,
        TOGE_STYLE_UP = 0x8,
        TOGE_STYLE_2D = 0x10,
        TOGE_STYLE_CORNER = 0x20,
        TOGE_STYLE_SIDE = 0x40,
        TOGE_STYLE_AUTO = 0x80,
    };
    // m_Request values.
    enum Request {
        REQUEST_NONE = 0,
        REQUEST_CONTINUE = 1,  // the message prints on
        REQUEST_CLOSED = 4,    // the selector has closed
        REQUEST_FORCE_CLOSE = 7,
    };

    // Empties the window (windowEntry; the Select natives' abort handlers inline it too).
    void clear() {
        m_Request = REQUEST_NONE;
        m_Flags = 0;
        m_Alpha = 0;
        m_Type = 0;
        m_Width = 0.0f;
        m_Height = 0.0f;
        m_Time = 0;
        m_Owner = nullptr;
        m_TogeStyle = 0;
        m_TogePos = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Main = nullptr;
        m_Delete = nullptr;
        m_Message = msg::Handle<msg::Message>();
        m_Speaker = msg::Handle<msg::Message>();
        if (m_Selector != nullptr) {
            closeSelector();
        }
    }
    // Empties every field the window has up to its tail settings (the Select natives' abort handlers).
    void clearAll() {
        m_Request = REQUEST_NONE;
        m_Flags = 0;
        m_Priority = 0;
        m_Alpha = 0;
        m_Type = 0;
        m_Width = 0.0f;
        m_Height = 0.0f;
        m_Reserved14 = 0;
        m_Time = 0;
        m_Reserved20 = 0;
        m_Owner = nullptr;
        m_TogeStyle = 0;
        m_TogePos = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Main = nullptr;
        m_Delete = nullptr;
        m_Message = msg::Handle<msg::Message>();
        m_Speaker = msg::Handle<msg::Message>();
        if (m_Selector != nullptr) {
            closeSelector();
        }
    }
    // Asks the window's selector to close and forgets it.
    void closeSelector();

    u16 m_Request;    // 0x00: Request
    u16 m_Flags;      // 0x02: FLAG_*
    s16 m_Priority;   // 0x04: windowEntry's argument
    u16 m_Alpha;      // 0x06
    s32 m_Type;       // 0x08
    f32 m_Width;      // 0x0c
    f32 m_Height;     // 0x10
    u32 m_Reserved14; // 0x14
    s32 m_Time;       // 0x18
    u8 pad_1c[0x20 - 0x1c];
    s64 m_Reserved20; // 0x20
    MessageWindowOwner** m_Owner;  // 0x28
    u16 m_TogeStyle;               // 0x30: TOGE_STYLE_*
    u8 pad_32[0x40 - 0x32];
    math::Vec3 m_TogePos;          // 0x40
    // Run every frame by UpdateMessageWindows, and when the slot is released.
    void (*m_Main)(MessageWindow* window);    // 0x50
    void (*m_Delete)(MessageWindow* window);  // 0x58
    // The handles are 0x20 bytes, their vtable first: ReInitMessageWindows (0x710097ae30) clears
    // the serial at 0x68, the index and type at 0x70 and the object at 0x78 of each slot.
    msg::Handle<msg::Message> m_Message;  // 0x60: the window's message
    // FIXME: a second handle of the same shape (cleared with the first); what it holds is not
    // traced.
    msg::Handle<msg::Message> m_Speaker;  // 0x80
    Selector* m_Selector;  // 0xa0: the choices the message offers, or null
    u8 pad_a8[0xb0 - 0xa8];
};
static_assert(sizeof(MessageWindow) == 0xb0, "MessageWindow layout");
// ReInitMessageWindows (0x710097ae30): the owner, the message's handle and the selector.
static_assert(offsetof(MessageWindow, m_Owner) == 0x28, "MessageWindow layout");
static_assert(offsetof(MessageWindow, m_Message) == 0x60, "MessageWindow layout");
static_assert(offsetof(MessageWindow, m_Selector) == 0xa0, "MessageWindow layout");

const s32 MESSAGE_WINDOW_COUNT = 10;

// The HUD's message windows (0x7102605298).
struct MessageWindowManager {
    MessageWindow m_Windows[MESSAGE_WINDOW_COUNT];
};
// ReInitMessageWindows allocates 0x6e0 bytes for it.
static_assert(sizeof(MessageWindowManager) == 0x6e0, "MessageWindowManager layout");
extern __attribute__((visibility("hidden"))) MessageWindowManager* g_MessageWindowManager;

// Makes the windows (0x710097ad00; GameCube windowInit), releases every window's work and empties
// them (0x710097ae30; windowReInit), takes a free slot for a window of `priority`, -1 when none
// is free (0x710097b3b0; windowEntry), and runs the open windows for a frame (0x710097b500;
// windowMain).
void InitMessageWindows();
void ReInitMessageWindows();
s32 EntryMessageWindow(s16 priority);
void UpdateMessageWindows();

// Opens message `label` in a new window and returns the window (0x7100977d50; GameCube
// msgWindow_Entry). FIXME: the second and fourth parameters are the print settings of
// msg::pm2::PrintCore and SelectCore; their types are not traced.
s32 EntryMessage(const char* label, const void* settings, s16 priority, const void* param);
// Adds the text of `param` to the message of window `window` (0x710097a250; msgWindow_Add).
// FIXME: the first parameter is not read; `param` is a msg::pm2::WindowParam (msg/pm2.h).
void AddMessage(const void* reserved, s32 window, const void* param);
// Lets the message of window `window` print on (0x710097a730; msgWindow_Continue).
void ContinueMessage(s32 window);
// Asks window `window` to close when it shows a message (name invented; main has it inlined in
// BattleWork::end).
void ForceCloseMessage(s32 window);

}  // namespace hud
}  // namespace ui
