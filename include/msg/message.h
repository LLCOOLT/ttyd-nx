#pragma once

// msg::Message: one message window (speech balloon, sign, narration...). RTTI: it derives
// privately from msg::HandlePtr (scripts reach it through msg::Handle<Message>) and publicly
// from nn::util::IntrusiveListBaseNode<Message>, the node of msg::Manager's list of windows.
//
// Each frame `update` (vtable slot 2) runs the handler of the current state from a table of
// member function pointers (0x7100ebdc58), one per State.

#include <functional>
#include <new>
#include <string>
#include <stddef.h>
#include <string.h>
#include <typeinfo>

#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/scissor_obj.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "msg/text_writer.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_IntrusiveList.h"
#include "script/game.h"
#include "snd/snd.h"
#include "gfx/shapes/text_pane.h"
#include "ui/hud/selector.h"
#include "ui/ui.h"
#include "types.h"
#include "wld/btl/unit/unit_handle.h"
#include "wld/chr/handle.h"

namespace gfx {
class SceneObj;
namespace models {
class PeraChara;
class ScissorObj;
}
}  // namespace gfx

namespace msg {

// One record of the style table wld::fld::data::s_uiMessageData (0x98 bytes), which the field
// data file exports by that symbol name; the message keeps a pointer to its style.
struct MessageStyle {
    const char* name;
    const char* layout;     // the window's model, contents:/<layout>.bfres
    const char* inAnime;    // played when the text scrolls in
    const char* outAnime;   // played when the window closes or the text scrolls out
    const char* waitAnime;  // played once the window is open
    // The window's sounds (Message::m_OpenSE, m_CloseSE, m_PageSE, m_PageLastSE), or null.
    const char* openSE;  // 0x28
    const char* closeSE;
    const char* pageSE;
    const char* pageLastSE;
    // Where the text starts in the window (Message::calcTextPos), and where in the languages
    // that use the second position.
    f32 textX;
    f32 textY;
    u8 pad_50[0x58 - 0x50];
    f32 textXAlt;
    f32 textYAlt;
    f32 textZ;  // 0x60
    bool tailAnime;  // a free tail plays its direction's animation (Toge::updateFree)
    bool autoDepth;  // the manager orders the window's depth among the open windows
    bool nextKeyWait;  // see Message::m_NextKeyWait
    u8 pad_67;
    bool widthChange;    // 0x68
    bool fixedToge;      // 0x69: the balloon tail is drawn by Toge::updateFixed
    bool faceSmallTalk;  // 0x6a
    u8 pad_6b[0x98 - 0x6b];
};
static_assert(sizeof(MessageStyle) == 0x98, "MessageStyle layout");
static_assert(offsetof(MessageStyle, faceSmallTalk) == 0x6a, "MessageStyle layout");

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
class SelectMessage;
struct MessageParam;

// The tail of a message window's balloon, which points at the speaker.
struct Toge {
    // Turns the tail to m_Dir and shows it as m_Visible says, for the styles with a fixed tail
    // (the Tail_Pos animation's frame) and for the others (one locator per direction)
    // (0x71002a3ce4, 0x71002a4060).
    void updateFixed();
    void updateFree();
    // Points the tail in direction `dir`, rebuilding it once it exists (0x71002a3cbc).
    // Points the tail at `pos` and shows it (inlined by link-time optimisation).
    void setTarget(math::Vec3 pos);
    void setDir(s32 dir);
    // Where the tail points: the target position, the speaker's balloon locator or the battle
    // unit, with the target offset; false when there is none (0x710029eac8).
    bool getTargetPos(math::Vec3* pos);
    // Finds the window's Tail_U, Tail_D, Tail_L and Tail_R locators that are not found yet, and
    // hooks a MulTranslateVec3 callback on each (0x71002a3938).
    void createTails();

    explicit Toge(Message* owner) : m_Owner(owner) {}

    Message* m_Owner = nullptr;
    s32 m_ShownDir = 4;  // the direction the tail was last turned to
    s32 m_Dir = 1;
    s32 m_Fix = 7;
    s32 m_DirSign = 0;
    bool m_Visible = true;
    bool m_Auto = false;
    bool m_Created = false;
    bool m_FixRotate = false;
    f32 m_FixRotateDeg = 0.0f;
    s32 m_TargetCheckCount = 0;
    f32 m_ScaleFrame = 0.0f;
    f32 m_ScaleFrames = 0.0f;
    f32 m_ScaleFrom = 1.0f;
    f32 m_ScaleTo = 1.0f;
    f32 m_Scale = 1.0f;
    s32 m_ScaleInterp = 11;
    // While a selector is open the tail shrinks, after m_ShrinkDelay frames.
    bool m_Shrink = false;
    s32 m_ShrinkDelay = 0;
    u8 pad_44[0x50 - 0x44];
    math::Vec3 m_Target = {0.0f, 0.0f, 0.0f};  // where the tail points
    math::Vec3 m_TargetOffset = {0.0f, 0.0f, 0.0f};
    // The speaker the tail points at: a character or a battle unit (m_TargetType), or the
    // position m_Target once m_TargetSet.
    wld::chr::ChrHandle m_TargetChr;
    wld::btl::unit::UnitHandle m_TargetUnit;
    s32 m_TargetType = 0;  // Message::TargetType
    bool m_TargetSet = false;
    bool m_FixLong = false;
    // The frames the target's talk animation runs before the voice moves on (startTalk).
    s32 m_TalkWait = 0;
    std::string m_TalkAnime = "\xE4\xBC\x9A\xE8\xA9\xB1";  // the speaker's animations while the text prints and waits
    std::string m_StayAnime = "\xE9\x9D\x99\xE6\xAD\xA2";
    std::string m_Motion = "";  // the speaker's motion (wld::chr::Chr::changeMotion)
    u8 pad_108[0x110 - 0x108] = {};
    // The locator of a fixed tail (Toge + 0x110; what finds it is not known).
    gfx::lct::Locator* m_TailLocator = nullptr;
    // The tail's locators (Tail_U, Tail_D, Tail_L, Tail_R) and the MulTranslateVec3 orders
    // added to them (Toge + 0x118 and + 0x138).
    gfx::lct::Locator* m_TailLocators[4] = {};
    gfx::SrtOrderVec3* m_TailOrders[4];
    u8 pad_158[0x160 - 0x158];
};

// A value a tag in the text inserts (SetValue): a number or a text, told apart by its type.
struct Value {
    Value() : type(nullptr), bits(0) {}
    Value(s32 value) : type(&typeid(s32)), intValue(value) {}
    Value(const char* value) : type(&typeid(std::string)) {
        char buffer[0x100];
        strcpy(buffer, value);
        text = buffer;
    }
    Value(const Value&) = default;
    Value(Value&&) = default;
    Value& operator=(const Value&) = default;
    // FAKE: main's string move assignment zeroes the whole moved-from string (the older libc++
    // `__str.__zero()`), so `values[n] = x` clears the slot's text as one byte and a 23-byte run;
    // the newer one clears two bytes. Destroying the text and move-constructing it is the same.
    Value& operator=(Value&& other) {
        // The type and the union, copied as the implicit assignment copies them.
        memcpy(this, &other, offsetof(Value, text));
        text.~basic_string();
        new (&text) std::string(std::move(other.text));
        return *this;
    }

    const std::type_info* type;
    union {
        s32 intValue;
        u64 bits;  // what a copy moves
    };
    std::string text;
};

namespace pm2 {

// The values a message's text inserts (Message::m_Values, MessageParam::values), as the Print
// natives pass them on. The destructor is out of line in main (0x710029a3dc): MessageParam's
// destructor and InsertValues' call it.
struct InsertValuesBase {
    InsertValuesBase() = default;
    // FAKE: the explicit copy constructor only makes the class a non-aggregate, so that `{}` (a
    // MessageParam's `= {}`) value-initialises it as main does: the 0x140 bytes zeroed in the
    // caller, then the default member initialisers. As an aggregate the braces initialise the
    // members one by one and the zeroing goes. The copies and moves are the implicit ones.
    explicit InsertValuesBase(const InsertValuesBase&) = default;
    InsertValuesBase(InsertValuesBase&&) = default;
    InsertValuesBase& operator=(const InsertValuesBase&) = default;
    InsertValuesBase& operator=(InsertValuesBase&&) = default;
    ~InsertValuesBase();

    Value& operator[](s32 index) { return values[index]; }
    const Value& operator[](s32 index) const { return values[index]; }

    Value values[8] = {0, 0, 0, 0, 0, 0, 0, 0};
};

struct InsertValues : InsertValuesBase {
    // Out of line (src/msg/message.cpp): inline, the optimiser merges a holder's zero member stores
    // before the values into a memset after the values' own one, where main keeps them before it.
    InsertValues();
    explicit InsertValues(InsertValuesBase base) : InsertValuesBase(base) {}

    bool set = false;
};

}  // namespace pm2

// The order of the bases is the RTTI's: the list node is constructed first (HandlePtr, the first
// polymorphic base, still comes first in the object).
class Message : public nn::util::IntrusiveListBaseNode<Message>, private HandlePtr {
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
        Icon() {}
        std::string name;
        u8 pad_18[0x20 - 0x18];
        math::Vec3 pos = {0.0f, 0.0f, 0.0f};  // where the icon is drawn (16 bytes)
        f32 param;  // the icon tag's parameter
        u8 pad_34[0x40 - 0x34];
    };

    // Up to three lines of a message text, as UTF-8 (0x20). The constructor reads them from the
    // text with the window's label; the scroll state takes the speaker's motion, talk and stay
    // animations from them.
    struct Lines {
        // Reads the lines of the text with this label (0x71002a2cf4).
        void load(const char* label);

        static const s32 MAX = 3;
        std::string lines[MAX];
        s32 count = 0;
    };

    // A value a tag in the text inserts (SetValue): a number or a text, told apart by its type.
    using Value = msg::Value;

    // The star that blinks while the window waits for the key (Info_KeyStar.bfres). RTTI names it
    // through std::bind(&Star::..., Star*), which the states store in m_State; each frame the
    // window runs the current one.
    struct Star {
        explicit Star(Message* owner = nullptr)
            : m_Owner(owner),
              m_State(std::bind(&Star::stateSetup, this)),
              m_Locator(nullptr),
              m_KeyLock(0),
              m_KeyWaitDisabled(false),
              m_File(nullptr),
              m_Model(nullptr) {}
        ~Star() {
            if (m_Model != nullptr) {
                m_Model->destroy();
            }
            if (m_File != nullptr) {
                m_File->m_Manager->release(m_File);
            }
        }

        void stateSetup();    // find the star's locator in the window (0x71002a442c)
        void stateIn();       // show the star and play its in animation (0x71002a4574)
        void stateNone();     // (0x71002a4860)
        void stateInWait();   // wait for the in animation, then play the wait one (0x71002a4864)
        void stateOut();      // play the out animation (0x71002a4760)
        void stateOutWait();  // wait for it, then hide the star (0x71002a4990)

        // Plays the star's animation `name`, or `altName` when the model has no `name`.
        void playAnime(const char* name, const char* altName) {
            if (m_Model->m_AnimSet->hasAnime(name)) {
                m_Model->m_AnimSet->play(name, 0, 0);
            } else if (m_Model->m_AnimSet->hasAnime(altName)) {
                m_Model->m_AnimSet->play(altName, 0, 0);
            }
        }
        // Shows or hides the bone the star sits on.
        void showLocator() {
            gfx::lct::Locator* locator = m_Locator;
            if (locator != nullptr && !locator->m_IsVisible) {
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = true;
            }
        }
        void hideLocator() {
            gfx::lct::Locator* locator = m_Locator;
            if (locator != nullptr) {
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = false;
            }
        }
        // Where the locator is in the world.
        math::Vec3 getLocatorPos() const {
            math::Vec3 pos;
            pos = reinterpret_cast<const math::Vec3&>(m_Locator->m_WorldPos);
            return pos;
        }
        // Makes the star leave, unless pages do not wait for the key.
        void out() {
            if (!m_KeyWaitDisabled) {
                m_State = std::bind(&Star::stateOut, this);
            }
        }

        // The channel of the window's animation the star waits for.
        static const s32 OWNER_ANIM_CHANNEL = 3;

        Message* m_Owner;
        u8 pad_08[0x10 - 0x08];
        std::function<void()> m_State;
        gfx::lct::Locator* m_Locator;  // the window's Pos_Star or Lct_KeyStar locator, or null
        s32 m_KeyLock;  // while positive the key states do not react
        bool m_KeyWaitDisabled;  // pages do not wait for the key
        fs::File* m_File;  // contents:/ui/cmn/Info_KeyStar.bfres
        gfx::models::DefaultObj* m_Model;  // the star's model, or null
    };

    // Opens the window of the Print natives' parameter block on `manager` (0x7100299374).
    Message(Manager* manager, const MessageParam& param);
    virtual ~Message();  // 0x710029ad04 (deleting: 0x710029b62c)
    virtual void update();             // 0x710029bbd4
    virtual bool isTextEnd() const;    // 0x71002a2c40
    virtual bool isPageKeyWait() const;  // 0x71002a2c84
    virtual bool isKeyWait() const;    // 0x71002a2c50
    virtual bool isNextPageWait() const;  // 0x71002a2cb4
    virtual bool isFinish() const;     // 0x71002a2cd0
    virtual bool isSelect() const;     // 0x71002a2ce0

    // What the tail points at (m_Toge.m_TargetType).
    enum TargetType {
        TARGET_POS = 0,
        TARGET_CHR = 1,
        TARGET_UNIT = 2,
        TARGET_FIXED = 3,  // the position m_Target, set or not
    };
    // m_TalkState values.
    enum TalkState {
        TALK_PLAY = 1,
        TALK_STOP = 2,
    };
    void stopTalkAnime() {
        if (m_TalkEndState == TALK_PLAY) {
            m_TalkEndState = TALK_STOP;
        }
        m_TalkState = TALK_STOP;
    }
    // Stops the speaker's talk animation and the voice (0x71002a348c).
    void stopTalk();
    // Starts the speaker's talk animation: the character's or battle unit's m_TalkAnime, or the
    // paper model's N_TalkA1 (0x71002a3160).
    void startTalk();
    // Plays the window's voice sound m_Voice, its ghost variant for the KAG voices, or the
    // system sound when there is none (0x71002a36a4).
    void playVoice();
    // Appends a page break and the expanded text of `param`'s label to the text, taking its
    // insert values; the text scrolls on to it (0x71002a2690).
    void addText(const MessageParam& param);

    // Whether the key that moves the text on is pressed: A or B (and X when m_KeyX is set), or
    // B held. 0 or 1.
    u32 isNextKey() const {
        hid::Manager* hid = hid::g_Manager;
        bool trigger = (hid->m_PadTrigger & (m_KeyX ? hid::PAD_A | hid::PAD_B | hid::PAD_X : hid::PAD_A | hid::PAD_B)) != 0;
        u32 hold = (hid->m_PadHold & hid::PAD_B) != 0 ? hid->m_Hold.b : 0;
        return hold | trigger;
    }
    // Whether the text moves on: the key is pressed. Main tests both that the hint mode is off
    // or the key pressed, and that the hint mode is on or the key pressed.
    bool isNext() const {
        u32 key = isNextKey();
        return (!m_HintMode || key) && (m_HintMode || key);
    }
    // Plays the sound effect `se`, unless it is empty.
    static void playSE(const std::string& se) {
        if (!se.empty()) {
            snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }

    // The styles "Echo" and "Ending" (0x71002a2bec).
    bool isEchoOrEnding() const;

    void stateLoad();        // 0x7100294894
    void stateCreate();      // 0x7100294aa4
    void stateOpen();        // 0x7100295784
    // Places the tail: points it at the target's screen position and shrinks or hides it
    // (0x710029d484; called by update, stateCreate and stateOpen).
    void updateToge();
    void stateReady();       // 0x7100295758
    void stateOpenWait();    // 0x71002965a0
    void statePrint();       // 0x7100296604
    void statePageKey();     // 0x7100297fe4
    void statePageDelay();   // 0x7100298178
    void stateKey();         // 0x71002981b4
    void statePageTimer();   // 0x7100298398
    void stateTextEnd();     // 0x710029841c
    void stateClose();       // 0x7100298420
    void stateCloseWait();   // 0x71002984a0
    void stateFinish();      // 0x71002984e0
    void stateNextKey();     // 0x7100298500
    void stateNextDelay();   // 0x71002986bc
    void stateNextPage();    // 0x7100298718
    void stateIdle();        // 0x7100298adc
    void stateSelectWait();  // 0x7100298ae0
    void stateSelect();      // 0x7100298b6c
    void stateScrollOutWait();  // 0x7100298edc
    void stateScrollKey();   // 0x7100298d10
    void stateScrollDelay(); // 0x7100298e34
    void stateScrollOut();   // 0x7100298e54
    void stateScroll();      // 0x710029900c
    void stateScrollIn();    // 0x7100299268
    void stateScrollInWait();  // 0x7100299310

    // Whether the tail has something to point at.
    bool hasTarget() const {
        switch (m_Toge.m_TargetType) {
        case TARGET_POS:
            return m_Toge.m_TargetSet;
        default:
            return true;
        }
    }
    // The manager orders the window's depth.
    bool isAutoDepth() const { return !m_PosZSet && m_Style->autoDepth; }

    // The window shows the speaker's face on one side.
    bool hasSpeakerIcon() const { return m_FaceLeft || m_FaceRight; }

    void clearIcons() {
        m_Icons[0].name.clear();
        m_Icons[1].name.clear();
    }

    void setState(State state) { m_State = state; }

    // ui::hud::Selector::m_State once the selector has closed.
    static const s32 SELECTOR_CLOSED = 4;
    // The frames before the tail shrinks back (Toge::m_ShrinkDelay).
    static const s32 TOGE_SHRINK_DELAY = 4;

    // The writer of the window's text pane.
    TextWriter* getTextWriter() const { return m_TextLocator->m_TextPane->m_Writer.get(); }
    // The text pane, or null when it is gone.
    gfx::shapes::TextPane* getTextPane() const {
        return static_cast<gfx::shapes::TextPane*>(m_TextLocator->m_TextPane.get());
    }
    // Places the text of `locator` at `pos` below the scroll and, while the page scrolls,
    // prints the page into a copy of its writer to move the cursor past it.
    // FAKE: always_inline; main inlines both calls of stateNextPage.
    __attribute__((always_inline)) void printPage(ui::UI* locator, const math::Vec2& pos) {
        // FAKE: the writer read as the raw pointer behind the unique_ptr; through get() stateNextPage
        // keeps one register fewer (956 vs 964 bytes).
        TextWriter* writer = *reinterpret_cast<TextWriter* const*>(&locator->m_TextPane->m_Writer);
        writer->SetCursor(pos.get_x(), pos.get_y() + m_ScrollY);
        writer->StartPrint();
        if (m_ScrollFrame < m_ScrollFrames) {
            const u16* text = &m_Text[m_PageTop];
            s32 length = m_TextPos - m_PageTop;
            nn::font::TextWriterBase<u16> copy = *writer;
            copy.PrintImpl(text, length, 0, nullptr, nullptr);
            writer->SetCursor(copy.GetCursorX(), copy.GetCursorY());
        }
        writer->EndPrint();
    }
    // Where the window's text starts (0x71002a1e64; not decompiled yet).
    void calcTextPos(f32* x, f32* y);
    // Empties the text pane of `locator`.
    static void clearText(ui::UI* locator) {
        TextWriter* writer = locator->m_TextPane->m_Writer.get();
        writer->StartPrint();
        writer->EndPrint();
    }

    // How far from the 3D camera of the scene on screen the tail points (inlined everywhere).
    f32 getTargetDistance();
    // Places the window above or below its target by where the target is on screen, the tail
    // pointing at it (0x71002a1d10).
    void setPosAuto();
    // The animations the speaker plays while talking and while waiting (0x71002a3074).
    void setChrAnime(const char* talkAnime, const char* stayAnime);
    // The speaker's motion, which a character also starts (inlined into stateScroll).
    inline void setMotion(const std::string& motion);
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
        m_Toge.m_TargetSet = true;
        m_Toge.m_Visible = true;
        m_Toge.m_Target = pos;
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
    // Takes the voice of the player, NPC or partner called `name` (0x710029ab38): the player's
    // by the message's label, the others' from the character.
    void setSpeaker(const char* name);
    // Points the tail at the character `chr` and takes its voice (0x71002a2588).
    void setTargetChr(const wld::chr::ChrHandle& chr);
    // Defined in src/msg/message.cpp: the native that calls it ends in a tail call, so the
    // temporaries are not in its frame.
    void setValue(s32 no, const char* text);
    void setTargetOffset(math::Vec3 offset) { m_Toge.m_TargetOffset = offset; }
    void setScale(math::Vec3 scale) { m_Scale = scale; }

    // Handles reach the message through its private base.
    template <class T>
    friend class Handle;

    // The members below are set by the script natives (src/script/msg.cpp) directly.
    Lines m_AnimeLines = {};  // the speaker's motion, then its talk and stay animations
    Icon m_Icons[2];
    Manager* m_Manager;  // the manager whose list holds the window
    bool m_Stopped;  // update does nothing
    u8 pad_f9[0x100 - 0xf9];
    gfx::SceneObj* m_Scene;  // 0x100
    char m_Label[0x40];  // the label of the message text
    TagProcessor m_TagProcessor;  // 0x148
    u32 m_SelectFilter;  // the choices a selection window offers, a bit each
    s32 m_SelectResult;  // the choice made
    s32 m_SelectIndex;  // its place among the offered choices
    u8 pad_18c[0x190 - 0x18c];
    fs::File* m_LayoutFile;       // the style's layout, contents:/<layout>.bfres
    fs::File* m_SpeakerIconFile;  // contents:/ui/cmn/SpeakerIcon.bfres, with m_FaceLeft or m_FaceRight
    gfx::models::DefaultObj* m_Model;  // the window's model (MessageStyle::layout)
    gfx::models::DefaultObj* m_SpeakerIconModel;  // 0x1a8
    gfx::lct::Locator* m_SpeakerIconLocator;      // 0x1b0
    fs::File* m_PeraCharaFile;                    // 0x1b8
    gfx::models::PeraChara* m_PeraChara;  // the speaker's paper model in the window ("message::PeraChara"), or null
    std::string m_PeraAnime;  // the animation the paper model plays
    gfx::lct::Locator* m_PeraCharaLocator;  // 0x1e0
    s32 m_PeraTalkWait;  // as Toge::m_TalkWait, for the paper model
    u8 pad_1ec[0x1f0 - 0x1ec];
    ui::SceneNode* m_Node;  // the window's node of the 2D scene
    ui::UI* m_TextLocator;  // the "Txt_" locator of the window's model, whose pane prints the text
    ui::UI* m_SubTextLocator;  // a second text locator, cleared with the first (nothing here sets it)
    u16 m_Text[0x1000];  // the message text, tags included
    u8 pad_2208[0x2408 - 0x2208];
    s64 m_TextLength;  // the units of m_Text in use
    s32 m_TextPos;  // the character printed next
    s32 m_PageTop;  // the first character the window shows
    s32 m_Page;
    s32 m_State;
    s32 m_StateDelay;  // frames before the state handler runs again
    u8 pad_2424[0x2428 - 0x2424];
    nn::os::Tick m_PageTimerStart;  // when the page timer started (the timer's total ticks)
    u8 pad_2430[0x2434 - 0x2430] = {};
    s32 m_PageTimerMsec;
    s32 m_SelectWaitFrame;
    s32 m_SelectDefaultCursor;
    bool m_SelectDefaultCursorSet;
    u8 pad_2441[0x2450 - 0x2441];
    Toge m_Toge;
    Star m_Star;
    s32 m_ShakeCount;  // the shakes left
    f32 m_ShakeAmpX;
    f32 m_ShakeAmpY;
    u8 pad_261c[0x2620 - 0x261c];
    struct Scissor {
        ~Scissor() {
            if (top != nullptr) {
                top->destroy();
                top = nullptr;
            }
            if (bottom != nullptr) {
                bottom->destroy();
                bottom = nullptr;
            }
        }
        gfx::models::ScissorObj* top;     // 0x00
        gfx::models::ScissorObj* bottom;  // 0x08
    };
    Scissor m_Scissor;                         // 0x2620
    gfx::lct::Locator* m_ScissorTopLocator;    // 0x2630
    gfx::lct::Locator* m_ScissorBottomLocator; // 0x2638
    const MessageStyle* m_Style;
    bool m_Follow;  // the window follows its target
    bool m_FollowStarted;
    u8 pad_264a[0x2650 - 0x264a];
    math::Vec3 m_FollowOffset;
    // The text is centred vertically in the window (calcTextPos tests either).
    bool m_CenterLines;
    bool m_CenterPage;
    bool m_CenteringY;
    bool m_FollowClamp;
    bool m_PosZSet;
    bool m_Billboard;
    u8 pad_2666[0x2668 - 0x2666];
    s32 m_PageWaitMsec;  // set: a page ends by itself after this time
    f32 m_PageTimerExtraMsec;  // added to the page timer while the text waits

    s32 m_WaitFrame;
    // The scroll of the text into a new page: frame and frames of the move, from and to, the
    // offset now and the curve (math::MOVE_TYPE_*).
    f32 m_ScrollFrame;
    f32 m_ScrollFrames;
    f32 m_ScrollFrom;
    f32 m_ScrollTo;
    f32 m_ScrollY;
    s32 m_ScrollInterp;
    bool m_OpenRequest;
    bool m_CloseRequest;
    bool m_StopOnFinish;
    u8 pad_268f[0x2690 - 0x268f];
    math::Vec3 m_Pos;
    math::Vec3 m_Scale;
    math::Vec3 m_Rot;  // 0x26b0
    u8 pad_26c0[0x26d0 - 0x26c0] = {};
    bool m_Priority;
    nn::util::Color4u8 m_TextColor;          // 0x26d1
    u8 pad_26d5[0x26d8 - 0x26d5];
    s32 m_PrintSpeed;                        // 0x26d8
    f32 m_PrintAccum;                        // 0x26dc
    s32 m_WindowIndex;                       // 0x26e0
    u8 pad_26e4[0x26f0 - 0x26e4];
    std::function<void(s32)> m_Callback;     // 0x26f0
    // The natives' insert arguments arg0..arg3, then the rest of the pm2::InsertValues that
    // addText copies in (ExpandText reads all eight).
    pm2::InsertValues m_Values;              // 0x2720
    Handle<SelectMessage> m_SelectMessage;  // a selection window the text opened
    ui::hud::Selector* m_Selector;  // a selector the text opened
    std::string m_Voice;
    std::string m_Holder;  // 0x28a8
    std::string m_FaceState;
    f32 m_VoicePan;  // the voice's pan, 0 for the middle
    bool m_SmallVoice;
    bool m_VoiceDisabled;
    bool m_FaceLeft;
    bool m_FaceRight;
    bool m_Skip;  // the rest of the text prints at once
    bool m_Skippable;  // the text can be skipped

    bool m_HintMode;
    bool m_TextOnly;
    bool m_TextClip;  // 0x28e4
    bool m_AutoHide;
    bool m_SmallVoice2DMode;
    u8 pad_28e7[0x28e8 - 0x28e7];
    s32 m_TalkAnimeFrame;  // EnableSmallTalkAnime sets 20
    u8 pad_28ec = 0;
    bool m_VoicePlayed;  // playVoice ran (or found the voice disabled)
    bool m_KeyX;  // X moves the text on too
    bool m_SkipLocked;  // the keys do not skip the text
    bool m_NextKeyWait;  // with the style's nextKeyWait: the next page waits for the key
    bool m_PrintAtOnce = false;  // print speed 0 (the style or a speed tag): open goes straight to printing
    bool m_Toge4;
    u8 pad_28f3[0x28f4 - 0x28f3] = {};
    s32 m_ScrollFrameNum;
    // The script msg::WaitScript runs the talk and stay functions of, and the functions.
    as::Context* m_ScriptContext;  // 0x28f8
    std::string m_TalkScript;      // 0x2900
    std::string m_StayScript;      // 0x2918
    s32 m_TalkState;  // TALK_*: the speaker's talk animation
    s32 m_TalkEndState;  // TALK_*: becomes TALK_STOP with m_TalkState once it plays

    std::string m_OpenSE;
    std::string m_CloseSE;
    std::string m_PageSE;  // played when the key moves the text on
    std::string m_PageLastSE;
    std::string m_ScrollSE;
    std::string m_Unk29b0;  // 0x29b0
    u8 pad_29c8[0x29d0 - 0x29c8] = {};
    snd::VoiceHandle m_VoiceHandle;  // the voice of the text
    bool m_ClipScroll;  // the text pane cuts the text while a page scrolls in
    s32 m_VoiceCount;  // the voices played since the text started
};
static_assert(sizeof(Message) == 0x29f0, "Message layout");
static_assert(offsetof(Message, m_Scene) == 0x100, "Message layout");
static_assert(offsetof(Message, m_ScissorTopLocator) == 0x2630, "Message layout");
static_assert(offsetof(Message, m_Values) == 0x2720, "Message layout");
static_assert(offsetof(Message, m_StayScript) == 0x2918, "Message layout");
static_assert(sizeof(Message::Scissor) == 0x10, "Message::Scissor layout");
static_assert(offsetof(Message::Scissor, bottom) == 0x8, "Message::Scissor layout");

// A message window that offers choices (RTTI msg::SelectMessage). Only its result is mapped.
class SelectMessage : public Message {
public:
    u8 pad_29e8[0x24];
    s32 m_Result;  // the choice made
};

namespace pm2 {

// Writes the text `label` to `out` (at most `size` UTF-16 units) with its tags expanded, and
// returns the units written (0x710029f12c; not decompiled yet). It reads the text with
// LMS_GetTextByLabel from the open message files (" " when none has it), copies it unit by unit
// and, at each tag (0xe group, type, byte size; 0xf closes one), inserts the value the tag names:
// the first s32 value formatted with "%d", or the texts whose labels are the std::string values,
// which it reads the same way. It also keeps the capital after a line feed and at the start of a
// sentence, swapping "ij"/"IJ" as a pair in language 8.
size_t ExpandText(const InsertValues& values, char16_t* out, size_t size, const char* label,
                  const void* reserved = nullptr);

}  // namespace pm2

// What the Print natives pass to a new window, and what opens or extends one (the script's
// msg::Add and the field's talks fill one on the stack; 0x1d0 bytes). Its destructor is out of
// line (the values', 0x710029a3dc).
// FIXME: defined twice before (here and with the members up to `flag` before Message); merged.
struct MessageParam {
    const char* label;                 // 0x000; null: "<noname>"
    const void* target;                // 0x008: copied to the window's 0x100
    std::function<void(s32)> callback; // 0x010: called when the window closes
    pm2::InsertValuesBase values;      // 0x040: the values the text's tags insert
    wld::chr::ChrHandle speaker;       // 0x180: the character the tail points at (msg::PrintStart)
    wld::btl::unit::UnitHandle unit;   // 0x1a0: the battle unit the tail points at
    bool flag;                         // 0x1c0: copied to the window's 0x29e0

    // FAKE: always_inline: main inlines it in every caller, the values' destructor staying a call.
    __attribute__((always_inline)) ~MessageParam() = default;
};
static_assert(sizeof(MessageParam) == 0x1d0, "MessageParam layout");
static_assert(offsetof(MessageParam, flag) == 0x1c0, "MessageParam layout");

// Where the line through `from` and `to` meets the plane y = -`height` (0x71002a43a8).
void IntersectPlane(math::Vec3 from, math::Vec3 to, f32 height, math::Vec3* out);

}  // namespace msg

// Kept (possibly original): msg::Handle<Message>'s vtable is reached through the GOT, as when another unit defines it
// (main keeps the handle's deleting destructor next to msg::Message's code).
extern template class msg::Handle<msg::Message>;
