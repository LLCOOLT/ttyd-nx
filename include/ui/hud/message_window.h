#pragma once

// The HUD's message windows (src/ui/hud/selector.cpp): ten slots, each holding a msg::Message and
// the work of the natives that print in it, run every frame by their main callback. The design
// follows the GameCube game's window driver (windowEntry, windowMain, windowReInit) and message
// driver (msgWindow_Entry, msgWindow_Add, msgWindow_Continue, msgWindow_ForceClose); the names
// are taken from there (NAME_PROVENANCE.md).

#include <stddef.h>

#include "math/vector.h"
#include "msg/handle.h"
#include "msg/message.h"
#include "types.h"
#include "wld/system.h"

namespace msg {
namespace pm2 {
struct WindowParam;
}
}  // namespace msg

namespace ui {
namespace hud {

class Selector;
struct MessageWindow;

/** One command of a window's print list (GameCube MsgWinData's list); the names are read from ClearMain. */
struct MessageCommand {
    // m_Type: a character, or one of the control codes at the end of the 16-bit range.
    enum Type {
        TYPE_SKIP_FFF2 = 0xfff2,  // ClearMain passes over it, as over the next two and 0xfff8
        TYPE_SKIP_FFF3 = 0xfff3,
        TYPE_SKIP_FFF4 = 0xfff4,
        TYPE_KEY_LOCK = 0xfff5,   // m_Value: the keys do not hurry the text
        TYPE_CHAR_FFF6 = 0xfff6,  // runs as a character does
        TYPE_CHAR_FFF7 = 0xfff7,
        TYPE_SKIP_FFF8 = 0xfff8,
        TYPE_VOLUME = 0xfff9,    // m_Value: the voice's volume
        TYPE_SPEED = 0xfffa,     // m_Value (m_PrintSpeed)
        TYPE_CALLBACK = 0xfffb,
        TYPE_STOP = 0xfffc,      // goes on with the next command in the next frame
        TYPE_SCROLL = 0xfffd,    // m_Scroll: how far the text scrolls
        TYPE_KEY_WAIT = 0xfffe,  // m_Page: the page that waits
        TYPE_END = 0xffff,
    };
    static const s32 VALUE_SPOKEN = 0x10;    // m_Value of a character: speaks
    static const s32 VALUE_SPOKEN_TAIL = 0x8;  // speaks and moves the tail

    s32 m_Value;    // 0x00
    u16 m_Type;     // 0x04
    s16 m_Page;     // 0x06
    s16 m_Scroll;   // 0x08
    u16 pad_a;
    u32 m_Time;     // 0x0c: the print time it runs at
    u8 pad_10[0x18 - 0x10];
};

struct MessageWindowOwner;
// Why a message calls its callback; the scripts know them as msg::pm2::MSGCB_TYPE_*.
enum MessageCallbackType {
    MESSAGE_CALLBACK_START = 0,
    MESSAGE_CALLBACK_END = 1,
    MESSAGE_CALLBACK_BEFORE_KEY = 2,  // the message waits for a key
    MESSAGE_CALLBACK_AFTER_KEY = 3,   // the page turns
    MESSAGE_CALLBACK_LINE_FEED = 4,   // at a call in the text
    MESSAGE_CALLBACK_CELL = 5,        // at each character
};
typedef void (*MessageCallback)(s32 type, MessageWindowOwner** owner);

/**
 * The work of one window's message (GameCube MsgWinData). Unknown: what the fields named reserved_*
 * mean; they are written and never read.
 */
struct MessageWindowOwner {
    enum Flag {
        FLAG_STARTED = 0x2,   // the start callback has not run yet
        FLAG_FAST = 0x4,      // a key hurries the text
        FLAG_BATTLE_UNIT = 0x8,  // a battle unit speaks (m_UnitId)
        FLAG_SLOW = 0x10,     // the text cannot be hurried
        FLAG_BACK = 0x40,     // an earlier page is shown
        FLAG_KEY_LOCK = 0x80,
        FLAG_KEY_X = 0x100,   // X counts as a key too
        FLAG_NO_STAGE = 0x200,  // the pages are not kept
    };
    // m_PageState
    static const u16 PAGE_PRINT = 0;
    static const u16 PAGE_WAIT = 1;
    static const u16 PAGE_NEXT = 2;
    static const s32 COMMAND_MAX = 0xa00;
    static const s32 STAGE_MAX = 0x6f;

    const char* m_Label;   // 0x00000
    u32 m_Flags;           // 0x00008
    u16 m_Page;            // 0x0000c
    u16 m_PageState;       // 0x0000e: PAGE_*
    u16 m_PageTurned;           // 0x00010: 1 once a page was turned
    u8 pad_12[2];
    s32 m_CommandNo;       // 0x00014
    s64 m_StartTime;       // 0x00018
    s32 m_PrintTime;       // 0x00020: milliseconds
    s32 m_ScrollTarget;    // 0x00024
    s32 m_Scroll;          // 0x00028
    u8 pad_2c[4];
    s64 m_ContinueTime;    // 0x00030
    u8 pad_38[4];
    MessageCommand m_Commands[COMMAND_MAX];  // 0x0003c
    s32 m_Stage;           // 0x0f03c: the page shown while paging back
    s32 m_StageCount;      // 0x0f040
    s32 m_StageScrolls[STAGE_MAX];  // 0x0f044
    // The Print natives' callback.
    MessageCallback m_Callback;  // 0x0f200
    u8 pad_f208[8];
    char m_SpeakerName[0x40];  // 0x0f210
    s32 m_UnitId;          // 0x0f250
    s32 m_PrintSpeed;          // 0x0f254
    u8 m_Volume;           // 0x0f258
    u8 pad_f259[3];
    s32 reserved_f25c[4];  // 0x0f25c: {0, 0, 0, 25}
    s8 m_ChoiceCount;      // 0x0f26c
    s8 m_FirstChoice;      // 0x0f26d
    s8 m_CancelChoice;     // 0x0f26e: -1: cannot be cancelled, -2: closes with no choice
    s8 m_Choice;           // 0x0f26f
    s16 m_BoxWidth;        // 0x0f270
    u8 pad_f272[2];
    s16 m_BoxHeight;       // 0x0f274
    u8 pad_f276[2];
    f32 m_CursorY;         // 0x0f278
    u8 pad_f27c[4];
    MessageWindow* m_Window;  // 0x0f280: the window of the work
    s32 m_TailState;       // 0x0f288: 15 when a character is spoken
    s32 reserved_f28c;     // 0x0f28c
    char m_TalkPose[0x40];  // 0x0f290
    char m_StayPose[0x40];  // 0x0f2d0
};
static_assert(sizeof(MessageCommand) == 0x18, "MessageCommand layout");
static_assert(offsetof(MessageWindowOwner, m_ContinueTime) == 0x30, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_Stage) == 0xf03c, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_Callback) == 0xf200, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_SpeakerName) == 0xf210, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_ChoiceCount) == 0xf26c, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_Window) == 0xf280, "MessageWindowOwner layout");
static_assert(offsetof(MessageWindowOwner, m_StayPose) == 0xf2d0, "MessageWindowOwner layout");
// EntryMessage allocates 0xf320 bytes for it and clears 0xf310.
static_assert(sizeof(MessageWindowOwner) == 0xf310, "MessageWindowOwner layout");

/** The work block that holds a message's work: the windows keep the address of its pointer. */
inline wld::WorkBlock* WorkBlockOf(MessageWindowOwner** owner) {
    return reinterpret_cast<wld::WorkBlock*>(owner);
}

/** One slot (0xb0 bytes; GameCube WindowEntry). */
struct MessageWindow {
    enum Flag {
        FLAG_OPEN = 0x1,  // the slot is used
        FLAG_BUSY = 0x2,  // the message prints on (Continue waits until it is cleared)
        FLAG_WPOS = 0x4,  // the text gave the window its place (GameCube WINDOW_FLAG_WPOS); nothing sets it here
    };
    // m_Type: the look of the window (GameCube WindowType). A window of the type SELECT offers choices.
    enum Type {
        TYPE_NORMAL = 0,
        TYPE_SMALL = 1,
        TYPE_PLATE = 2,
        TYPE_SYSTEM = 3,
        TYPE_KANBAN = 4,  // a sign
        TYPE_SELECT = 5,
        TYPE_BOSS = 6,
        TYPE_DIARY = 7,
        TYPE_TEC = 8,
        TYPE_MAJO = 9,     // the shadow sirens
        TYPE_HOUSOU = 10,  // an announcement
        TYPE_CLEAR = 11,
    };
    // The tail settings TogeSetUpdate gives the window (m_TogeStyle).
    // Guess: the names, read from TogeSetUpdate alone.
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
        REQUEST_IDLE = 2,      // all is printed: waits for more text or for the end
        REQUEST_KEY_WAIT = 3,  // waits for a key at the end of a page
        REQUEST_CLOSED = 4,    // the selector has closed
        REQUEST_OPEN = 5,
        REQUEST_FADE_IN = 6,
        REQUEST_FORCE_CLOSE = 7,
        REQUEST_RELEASE = 8,      // once the message is gone, gives the work back
        REQUEST_SCROLL_BACK = 9,  // scrolls to an earlier page
        REQUEST_SCROLL_ON = 10,   // and back towards the last
        REQUEST_PAGING = 11,      // an earlier page is shown
    };

    // Empties the window (windowEntry; the Select natives' abort handlers inline it too).
    void clear() {
        m_Request = REQUEST_NONE;
        m_Flags = 0;
        m_Alpha = 0;
        m_Type = TYPE_NORMAL;
        m_PosX = 0.0f;
        m_PosY = 0.0f;
        m_Height = 0.0f;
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
        m_Type = TYPE_NORMAL;
        m_PosX = 0.0f;
        m_PosY = 0.0f;
        m_Width = 0.0f;
        m_Height = 0.0f;
        m_RequestTime = 0;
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
    s16 m_Alpha;      // 0x06: 0 to 255
    s32 m_Type;       // 0x08: TYPE_*
    f32 m_PosX;       // 0x0c: the left edge
    f32 m_PosY;       // 0x10: the top edge
    f32 m_Width;      // 0x14
    f32 m_Height;     // 0x18
    u8 pad_1c[0x20 - 0x1c];
    s64 m_RequestTime;  // 0x20: the field time the request started
    MessageWindowOwner** m_Owner;  // 0x28
    u16 m_TogeStyle;               // 0x30: TOGE_STYLE_*
    u8 pad_32[0x40 - 0x32];
    math::Vec3 m_TogePos;          // 0x40
    // Run every frame by UpdateMessageWindows, and when the slot is released.
    void (*m_Main)(MessageWindow* window);    // 0x50
    void (*m_Delete)(MessageWindow* window);  // 0x58
    // The handles are 0x20 bytes, their vtable first: ReInitMessageWindows clears the serial at 0x68, the
    // index and type at 0x70 and the object at 0x78 of each slot.
    msg::Handle<msg::Message> m_Message;  // 0x60: the window's message
    // Unknown: a second handle, cleared with the first; nothing here sets it.
    msg::Handle<msg::Message> m_Speaker;  // 0x80
    Selector* m_Selector;  // 0xa0: the choices the message offers, or null
    u8 pad_a8[0xb0 - 0xa8];
};
static_assert(sizeof(MessageWindow) == 0xb0, "MessageWindow layout");
// ReInitMessageWindows: the owner, the message's handle and the selector.
static_assert(offsetof(MessageWindow, m_Owner) == 0x28, "MessageWindow layout");
static_assert(offsetof(MessageWindow, m_Message) == 0x60, "MessageWindow layout");
static_assert(offsetof(MessageWindow, m_Selector) == 0xa0, "MessageWindow layout");

const s32 MESSAGE_WINDOW_COUNT = 10;

/** The HUD's message windows. */
struct MessageWindowManager {
    MessageWindow m_Windows[MESSAGE_WINDOW_COUNT];
};
// ReInitMessageWindows allocates 0x6e0 bytes for it.
static_assert(sizeof(MessageWindowManager) == 0x6e0, "MessageWindowManager layout");
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) MessageWindowManager* g_MessageWindowManager;

/**
 * Makes the windows (GameCube windowInit), releases every window's work and empties them (windowReInit),
 * takes a free slot for a window of `priority`, -1 when none is free (windowEntry), and runs the open windows
 * for a frame (windowMain).
 */
void InitMessageWindows();
void ReInitMessageWindows();
s32 EntryMessageWindow(s16 priority);
void UpdateMessageWindows();

/**
 * Opens message `label` in a new window and returns the window (GameCube msgWindow_Entry). The
 * settings are in `param`; the second and fourth parameters come from msg::pm2::PrintCore and SelectCore.
 */
s32 EntryMessage(const char* label, MessageCallback callback, s16 priority, const msg::pm2::WindowParam* param);
/**
 * Adds the text of `param` to the message of window `window` (msgWindow_Add). The first parameter is
 * not read; `param` is a msg::pm2::WindowParam (msg/pm2.h).
 */
void AddMessage(const void* reserved, s32 window, const void* param);
/** Lets the message of window `window` print on (msgWindow_Continue). */
void ContinueMessage(s32 window);
/** Asks window `window` to close when it shows a message. */
void ForceCloseMessage(s32 window);

}  // namespace hud
}  // namespace ui
