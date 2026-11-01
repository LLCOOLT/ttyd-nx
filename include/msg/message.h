#pragma once

// msg::Message: one message window (speech balloon, sign, narration...). RTTI: it derives
// privately from msg::HandlePtr (scripts reach it through msg::Handle<Message>) and publicly
// from nn::util::IntrusiveListBaseNode<Message>, the node of msg::Manager's list of windows.
//
// Each frame `update` (vtable slot 2) runs the handler of the current state from a table of
// member function pointers (0x7100ebdc58), one per State.

#include <string>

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
    u8 pad_28[0x98 - 0x28];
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

private:
    u8 pad_20[0x70 - 0x20];
    Icon m_Icons[2];
    u8 pad_f0[0xf8 - 0xf0];
    bool m_Stopped;  // update does nothing
    u8 pad_f9[0x241c - 0xf9];
    s32 m_State;
    s32 m_StateDelay;  // frames before the state handler runs again
    u8 pad_2424[0x2434 - 0x2424];
    s32 m_PageTimerMsec;
    u8 pad_2438[0x25f8 - 0x2438];
    s32 m_KeyLock;     // while positive the key states do not react
    u8 pad_25fc[0x2640 - 0x25fc];
    const MessageStyle* m_Style;
    u8 pad_2648[0x2668 - 0x2648];
    s32 m_PageWaitMsec;  // set: a page ends by itself after this time
    u8 pad_266c[0x2670 - 0x266c];
    s32 m_WaitFrame;
    u8 pad_2674[0x268c - 0x2674];
    bool m_OpenRequest;
    bool m_CloseRequest;
    bool m_StopOnFinish;
    u8 pad_268f[0x2690 - 0x268f];
};

}  // namespace msg
