#pragma once

// msg::Message: one message window (speech balloon, sign, narration...). RTTI: it derives
// privately from msg::HandlePtr (scripts reach it through msg::Handle<Message>) and publicly
// from nn::util::IntrusiveListBaseNode<Message>, the node of msg::Manager's list of windows.
//
// Each frame `update` (vtable slot 2) runs the handler of the current state from a table of
// member function pointers (0x7100ebdc58), one per State.

#include <string>
#include <string.h>
#include <typeinfo>

#include "math/vector.h"
#include "msg/handle.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace msg {

// One record of the style table wld::fld::data::s_uiMessageData (0x98 bytes), which the field
// data file exports by that symbol name; the message keeps a pointer to its style.
struct MessageStyle {
    const char* name;
    u8 pad_08[0x18 - 0x08];
    const char* outAnime;   // played when the window closes or the text scrolls out
    const char* waitAnime;  // played once the window is open
    u8 pad_28[0x69 - 0x28];
    bool fixedToge;  // the balloon tail is drawn by Toge::updateFixed
    u8 pad_6a[0x98 - 0x6a];
};

// A picture that a tag in a text can show next to the text (the table at 0x7100ebdfa0).
struct IconData {
    const char* name;
    const char* iconId;
    f32 offsetX;
    f32 offsetY;
    u8 pad_18[8];
    const char* se;  // sound played when it appears, or null
    u8 pad_28[8];
};

// The icon with this name (0x71002a35c0), or null.
const IconData* SearchIconData(const char* name);

class Manager;
class Message;

// The tail of a message window's balloon, which points at the speaker.
struct Toge {
    // Rebuilds the tail, for the styles with a fixed tail and for the others (0x71002a3ce4,
    // 0x71002a4060; not decompiled yet).
    void updateFixed();
    void updateFree();

    Message* m_Owner;
    u8 pad_08[0xc - 0x8];
    s32 m_Dir;
    s32 m_Fix;
    u8 pad_14[0x18 - 0x14];
    bool m_Visible;
    bool m_Auto;
    bool m_Created;
    bool m_FixRotate;
    f32 m_FixRotateDeg;
};

class Message : private HandlePtr, public nn::util::IntrusiveListBaseNode<Message> {
public:
    enum State {
        STATE_LOAD = 0,             // load the layout files (0x7100294894)
        STATE_CREATE = 1,           // build the window from the style (0x7100294aa4)
        STATE_READY = 2,            // wait for an open or close request (0x7100295758)
        STATE_OPEN = 3,             // place the window, start the open animation (0x7100295784)
        STATE_OPEN_WAIT = 4,        // wait for the open animation (0x71002965a0)
        STATE_PRINT = 5,            // print the text (0x7100296604)
        STATE_PAGE_KEY = 6,         // a page is done: wait for the key (0x7100297fe4)
        STATE_PAGE_DELAY = 7,       // count down before the page ends (0x7100298178)
        STATE_KEY = 8,              // wait for the key inside a page (0x71002981b4)
        STATE_PAGE_TIMER = 9,       // wait a time before the page ends (0x7100298398)
        STATE_TEXT_END = 10,        // the text is done (0x710029841c)
        STATE_CLOSE = 11,           // start the close animation (0x7100298420)
        STATE_CLOSE_WAIT = 12,      // wait for the close animation (0x71002984a0)
        STATE_FINISH = 13,          // closed (0x71002984e0)
        STATE_NEXT_KEY = 14,        // wait for the key before the next page (0x7100298500)
        STATE_NEXT_DELAY = 15,      // count down, then clear the page (0x71002986bc)
        STATE_NEXT_PAGE = 16,       // start the next page (0x7100298718)
        STATE_IDLE = 17,            // nothing (0x7100298adc)
        STATE_SELECT_WAIT = 18,     // wait for a selection window (0x7100298ae0)
        STATE_SELECT = 19,          // (0x7100298b6c)
        STATE_SCROLL_KEY = 20,      // wait for the key before scrolling (0x7100298d10)
        STATE_SCROLL_DELAY = 21,    // count down before scrolling (0x7100298e34)
        STATE_SCROLL_OUT = 22,      // start the text-out animation (0x7100298e54)
        STATE_SCROLL_OUT_WAIT = 23, // (0x7100298edc)
        STATE_SCROLL = 24,          // (0x710029900c)
        STATE_SCROLL_IN = 25,       // start the text-in animation (0x7100299268)
        STATE_SCROLL_IN_WAIT = 26,  // wait for it, then print on (0x7100299310)
        STATE_COUNT
    };

    // A picture placed by a tag in the text, with the name of its effect.
    struct Icon {
        std::string name;
        u8 pad_18[0x40 - 0x18];
    };

    // A value a tag in the text inserts (SetValue): a number or a text, told apart by its type.
    struct Value {
        Value(s32 value) : type(&typeid(s32)), intValue(value) {}
        Value(const char* value) : type(&typeid(std::string)) {
            char buffer[0x100];
            strcpy(buffer, value);
            text = buffer;
        }

        const std::type_info* type;
        union {
            s32 intValue;
            u64 bits;  // what a copy moves
        };
        std::string text;
    };

    virtual ~Message();
    virtual void update();             // 0x710029bbd4
    virtual bool isTextEnd() const;    // 0x71002a2c40
    virtual bool isPageKeyWait() const;  // 0x71002a2c84
    virtual bool isKeyWait() const;    // 0x71002a2c50
    virtual bool isNextPageWait() const;  // 0x71002a2cb4
    virtual bool isFinish() const;     // 0x71002a2cd0
    virtual bool isSelect() const;     // 0x71002a2ce0

    // The styles "Echo" and "Ending" (0x71002a2bec).
    bool isEchoOrEnding() const;

    void stateReady();       // 0x7100295758
    void statePageDelay();   // 0x7100298178
    void stateTextEnd();     // 0x710029841c
    void stateFinish();      // 0x71002984e0
    void stateNextDelay();   // 0x71002986bc
    void stateIdle();        // 0x7100298adc
    void stateScrollDelay(); // 0x7100298e34

    void clearIcons() {
        m_Icons[0].name.clear();
        m_Icons[1].name.clear();
    }

    void setState(State state) { m_State = state; }

    // Places the window by itself (0x71002a1d10; not decompiled yet).
    void setPosAuto();
    // The animations the speaker plays while talking and while waiting (0x71002a3074).
    void setChrAnime(const char* talkAnime, const char* stayAnime);
    // The small-talk styles ("FaceSmallTalk", "Audience", "small", "SmallTalk", ...), which do not
    // count as an open window (0x710029a7a4).
    bool isSmallTalk() const;

    // The setters the script natives use. The vectors are taken by value: the natives read the
    // whole argument before they store.
    void setPos(f32 x, f32 y) {
        m_Pos.set_x(x);
        m_Pos.set_y(y);
    }
    void setTarget(math::Vec3 pos) {
        m_TargetSet = true;
        m_Toge.m_Visible = true;
        m_Target = pos;
    }
    // Closes the window, or makes it close as soon as it is ready.
    void close() {
        m_OpenRequest = false;
        if (m_State >= STATE_READY) {
            m_State = STATE_CLOSE;
        } else {
            m_CloseRequest = true;
        }
    }
    // "Enable" and "Disable" switch the voice on and off; anything else names it.
    void setVoice(const char* voice) {
        if (strcmp(voice, "Enable") == 0) {
            m_VoiceDisabled = false;
        } else if (strcmp(voice, "Disable") == 0) {
            m_VoiceDisabled = true;
        } else {
            m_Voice = voice;
        }
    }
    // Defined in src/msg/message.cpp: the native that calls it ends in a tail call, so the
    // temporaries are not in its frame.
    void setValue(s32 no, const char* text);
    void setTargetOffset(math::Vec3 offset) { m_TargetOffset = offset; }
    void setScale(math::Vec3 scale) { m_Scale = scale; }

    // Handles reach the message through its private base.
    template <class T>
    friend class Handle;

    // The members below are set by the script natives (src/script/msg.cpp) directly.
    u8 pad_20[0x70 - 0x20];
    Icon m_Icons[2];
    Manager* m_Manager;  // the manager whose list holds the window
    bool m_Stopped;  // update does nothing
    u8 pad_f9[0x108 - 0xf9];
    char m_Label[0x40];  // the label of the message text
    u8 pad_148[0x180 - 0x148];
    u32 m_SelectFilter;  // the choices a selection window offers, a bit each
    u8 pad_184[0x2418 - 0x184];
    s32 m_Page;
    s32 m_State;
    s32 m_StateDelay;  // frames before the state handler runs again
    u8 pad_2424[0x2434 - 0x2424];
    s32 m_PageTimerMsec;
    s32 m_SelectWaitFrame;
    s32 m_SelectDefaultCursor;
    bool m_SelectDefaultCursorSet;
    u8 pad_2441[0x2450 - 0x2441];
    Toge m_Toge;
    u8 pad_2470[0x24a0 - 0x2470];
    math::Vec3 m_Target;  // where the tail points
    math::Vec3 m_TargetOffset;
    u8 pad_24c0[0x2504 - 0x24c0];
    bool m_TargetSet;
    bool m_TogeFixLong;
    u8 pad_2506[0x25f8 - 0x2506];
    s32 m_KeyLock;  // while positive the key states do not react
    bool m_KeyWaitDisabled;  // pages do not wait for the key
    u8 pad_25fd[0x2610 - 0x25fd];
    s32 m_ShakeCount;  // the shakes left
    f32 m_ShakeAmpX;
    f32 m_ShakeAmpY;
    u8 pad_261c[0x2640 - 0x261c];
    const MessageStyle* m_Style;
    bool m_Follow;  // the window follows its target
    bool m_FollowStarted;
    u8 pad_264a[0x2650 - 0x264a];
    math::Vec3 m_FollowOffset;
    u8 pad_2660[0x2662 - 0x2660];
    bool m_CenteringY;
    bool m_FollowClamp;
    bool m_PosZSet;
    bool m_Billboard;
    u8 pad_2666[0x2668 - 0x2666];
    s32 m_PageWaitMsec;  // set: a page ends by itself after this time
    u8 pad_266c[0x2670 - 0x266c];
    s32 m_WaitFrame;
    u8 pad_2674[0x268c - 0x2674];
    bool m_OpenRequest;
    bool m_CloseRequest;
    bool m_StopOnFinish;
    u8 pad_268f[0x2690 - 0x268f];
    math::Vec3 m_Pos;
    math::Vec3 m_Scale;
    u8 pad_26b0[0x26d0 - 0x26b0];
    bool m_Priority;
    u8 pad_26d1[0x2720 - 0x26d1];
    Value m_Values[4];  // the natives' insert arguments arg0..arg3
    u8 pad_27c0[0x2890 - 0x27c0];
    std::string m_Voice;
    u8 pad_28a8[0x28c0 - 0x28a8];
    std::string m_FaceState;
    u8 pad_28d8[0x28dc - 0x28d8];
    bool m_SmallVoice;
    bool m_VoiceDisabled;
    bool m_FaceLeft;
    bool m_FaceRight;
    u8 pad_28e0[0x28e1 - 0x28e0];
    bool m_Skippable;  // the text can be skipped

    bool m_HintMode;
    bool m_TextOnly;
    u8 pad_28e4[0x28e5 - 0x28e4];
    bool m_AutoHide;
    bool m_SmallVoice2DMode;
    u8 pad_28e7[0x28e8 - 0x28e7];
    s32 m_TalkAnimeFrame;  // EnableSmallTalkAnime sets 20
    u8 pad_28ec[0x28f2 - 0x28ec];
    bool m_Toge4;
    u8 pad_28f3[0x28f4 - 0x28f3];
    s32 m_ScrollFrameNum;
    u8 pad_28f8[0x2938 - 0x28f8];
    std::string m_OpenSE;
    std::string m_CloseSE;
    u8 pad_2968[0x2980 - 0x2968];
    std::string m_PageLastSE;
    std::string m_ScrollSE;
};

}  // namespace msg

// FAKE: msg::Handle<Message>'s vtable is reached through the GOT, as when another unit defines it
// (main keeps the handle's deleting destructor next to msg::Message's code).
extern template class msg::Handle<msg::Message>;
