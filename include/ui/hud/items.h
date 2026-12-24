#pragma once

// HUD items that the ui::hud natives drive (RTTI ui::hud::Caption, Explain, UseItem, KpaUI, Status,
// Skip, Keyboard, TouRanking, Model; each derives from ui::hud::Item).

#include <arm_neon.h>

#include <vector>

#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace msg {
class Message;
// Kept (possibly original): instantiated in another file, as in the original.
extern template class Handle<Message>;
}  // namespace msg

namespace ui {
namespace hud {

class Selector;

// ui::hud::NotificationItem is in ui/hud/notification.h.

/** The steps of the caption and of the chapter title's banner (Caption::m_State, Telop::m_State). */
const s32 CAPTION_STATE_HIDDEN = 0;
const s32 CAPTION_STATE_OPEN = 1;
const s32 CAPTION_STATE_WAIT_IN = 2;  // the opening animation plays
const s32 CAPTION_STATE_SHOWN = 3;
const s32 CAPTION_STATE_CLOSE = 4;
const s32 CAPTION_STATE_WAIT_OUT = 5;  // the closing animation plays

/** The caption at the top of the screen. */
class Caption : public Item {
public:
    explicit Caption(Manager* manager);
    ~Caption() override;
    void update() override;
    bool prepare() override;
    void close() override;

    // Opens the caption when it has a message and is not on its way in already; `useStay` shows the message
    // it keeps, and without `force` a held caption opens only on a request.
    void open(bool holding, bool useStay, bool force);
    // Sets the message the caption shows, and the one it keeps showing.
    void setMessage(const char* msgLabel, const char* stayMsgLabel, bool overwrite, bool openRequest);
    // The message of the course the map is on: the one kept with `overwrite` while the map is the same, else
    // the map's entry of g_CaptionPlaces (ui::hud::GetCaptionCourseName).
    std::string getCourseName();

    SceneNode* m_Node;  // 0x60: the caption's node of the 2D scene ("caption")
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;    // 0x70
    bool m_Holding = true;  // 0x1d0: close leaves the caption open while set
    bool m_OpenRequest = false;  // setMessage got a new message: update opens the caption
    bool m_Stopped = false;
    u8 pad_1d3;
    s32 m_State = CAPTION_STATE_HIDDEN;  // CAPTION_STATE_*
    s32 m_Timer = 0;  // frames a held caption stays
    u8 pad_1dc[0x1e0 - 0x1dc];
    // Two members, not an array: the original clears them one by one.
    std::string m_MsgLabel;        // 0x1e0: the label of the message open shows
    std::string m_StayMsgLabel;    // 0x1f8: the label of the message that stays
    std::string m_CourseMsgLabel;  // 0x210: the message last set with `overwrite`
    std::string m_CourseMap;       // 0x228: the map's name when it was set
};
static_assert(sizeof(Caption) == 0x240, "Caption layout");

/** The caption's message for a map, and the one it keeps (294 entries). */
struct CaptionPlace {
    const char* map;  // "aji_00"
    const char* msgLabel;      // "Info_Place_aji01", or null
    const char* stayMsgLabel;
};
const s32 CAPTION_PLACE_COUNT = 294;
/** The captions of the maps. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) const CaptionPlace g_CaptionPlaces[CAPTION_PLACE_COUNT];

/** The banner of a chapter's title (RTTI ui::hud::Telop). */
class Telop : public Item {
public:
    explicit Telop(Manager* manager);
    ~Telop() override;
    void update() override;
    bool prepare() override;
    void close() override;

    SceneNode* m_Node;  // 0x60: "telop"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;   // 0x70
    // Set: the banner closes by itself once m_Timer has run out (update), and close leaves it.
    bool m_Holding = true;  // 0x1d0
    u8 pad_1d1[0x1d4 - 0x1d1];
    s32 m_State = CAPTION_STATE_HIDDEN;  // 0x1d4: CAPTION_STATE_*
    s32 m_Timer = 0;  // 0x1d8: frames left, from m_Msec
    u8 pad_1dc[0x1e0 - 0x1dc];
    std::string m_MsgLabel;  // 0x1e0
    s32 m_Msec = 0;          // 0x1f8: how long the banner shows (OpenTelop's msec)
    s32 m_PosIndex = 3;      // 0x1fc: 1 slides in from the left, others from the right (posIndex)
};
static_assert(sizeof(Telop) == 0x200, "Telop layout");
static_assert(offsetof(Telop, m_Node) == 0x60, "Telop layout");
static_assert(offsetof(Telop, m_PosIndex) == 0x1fc, "Telop layout");

/** The steps of the "saving" mark (SaveEffect::m_State). */
const s32 SAVE_EFFECT_STATE_OPEN = 0;
const s32 SAVE_EFFECT_STATE_WAIT_IN = 1;  // the appearing animation plays
const s32 SAVE_EFFECT_STATE_SHOWN = 2;
const s32 SAVE_EFFECT_STATE_CLOSE = 3;
const s32 SAVE_EFFECT_STATE_WAIT_OUT = 4;  // the disappearing animation plays
const s32 SAVE_EFFECT_STATE_DELETE = 5;
const s32 SAVE_EFFECT_STATE_END = 6;

/** The "saving" mark (RTTI ui::hud::SaveEffect). */
class SaveEffect : public Item {
public:
    // Loads the "Save" layout in the fade scene; `skipIn` starts the mark waiting.
    SaveEffect(Manager* manager, bool skipIn);
    ~SaveEffect() override;
    void update() override;
    bool prepare() override;
    void close() override;    // nothing to do

    SceneNode* m_Node;  // 0x60: "SaveEffect"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State;          // 0x1d0: SAVE_EFFECT_STATE_*
    bool m_EndRequested;  // 0x1d4: the mark leaves once it is waiting
    u8 pad_1d5[0x1d8 - 0x1d5];
    math::Vec2 m_Pos;  // 0x1d8: where the mark shows
    bool m_SkipIn;     // 0x1e0: starts waiting, without the appearing animation
};
static_assert(sizeof(SaveEffect) == 0x1f0, "SaveEffect layout");
static_assert(offsetof(SaveEffect, m_Node) == 0x60, "SaveEffect layout");
static_assert(offsetof(SaveEffect, m_SkipIn) == 0x1e0, "SaveEffect layout");

/** The explanation window. */
class Explain : public Item {
public:
    explicit Explain(Manager* manager);
    ~Explain() override;
    void update() override;
    bool prepare() override;
    void close() override;

    // Lets the window go out. A window that the menu holds goes only with bit 0 of `mode` set.
    void out(s32 mode);
    // Keeps `owner` and the texts with labels `label`, `label1` and `label2`.
    void setTexts(const void* owner, const char* label, const char* label1, const char* label2);
    // Shows the texts set last in the window's parts.
    void updateTexts();
    // Scrolls the text on the stick and moves the scroll bar.
    void updateScroll();

    SceneNode* m_Node;  // 0x60: "Explain"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Wdw_Explain
    // The item the texts explain (a wld::fld::item::ItemData; the hands part counts it), or null.
    const void* m_Owner = nullptr;  // 0x1d0
    std::string m_Texts[3];  // 0x1d8
    s32 m_Line = 0;  // 0x220: the first line shown (two at a time)
    s32 m_LineCount;  // 0x224: the text's lines (setTexts)
    // 0x228: the text has more than two lines; the scroll bar is in.
    bool m_Scrollable = false;
    u8 pad_229[0x22c - 0x229];
    // The scroll bar's move to m_ScrollTo percent (update): its frame and length, where it
    // started and where it is, eased by interpolation m_ScrollInterp.
    f32 m_ScrollFrame = 0.0f;   // 0x22c
    f32 m_ScrollFrames = 0.0f;  // 0x230
    s32 m_ScrollFrom = 0;       // 0x234
    s32 m_ScrollTo = 0;         // 0x238
    s32 m_ScrollPos = 0;        // 0x23c
    s32 m_ScrollInterp = 4;     // 0x240
    u8 pad_244 = 0;
    bool m_InRequested = false;  // 0x245: update shows the window; prepare clears it
    bool m_LayoutReady = false;  // 0x246: prepare has built the layout
    bool m_ShowHands = false;  // 0x247: the hands part shows the owner's count
    bool m_ShowShine = false;  // 0x248: the shine sprite part shows
    bool m_ControlEnabled = true;  // 0x249: the stick scrolls the text
    bool m_HeldByMenu = false;  // 0x24a: the pause menu or a selector opened it: only out(1) takes it away
    bool m_Shown = false;       // 0x24b: the window is in, so the stick may scroll it
    s32 m_NeedBp = -1;  // 0x24c: the BP shown as needed, none when negative
};
static_assert(sizeof(Explain) == 0x250, "Explain layout");
static_assert(offsetof(Explain, m_Node) == 0x60, "Explain layout");
static_assert(offsetof(Explain, m_Line) == 0x220, "Explain layout");
static_assert(offsetof(Explain, m_LayoutReady) == 0x246, "Explain layout");
static_assert(offsetof(Explain, m_NeedBp) == 0x24c, "Explain layout");

/**
 * A party member the item-use window lists: its index in PouchData::party and its name's label. The window
 * reads them from a table of 0x20-byte entries.
 */
struct UseItemParty {
    s32 party;
    const char* name;  // 0x08
    u8 pad_10[0x20 - 0x10];
};
static_assert(sizeof(UseItemParty) == 0x20, "UseItemParty layout");
static_assert(offsetof(UseItemParty, name) == 0x8, "UseItemParty layout");

/** UseItem's partners, in the order of their slots after the one following Mario. */
extern UseItemParty g_UseItemParties[7];

/** UseItem::m_Busy: not USE_ITEM_CLOSED while the window has something to do. */
const s32 USE_ITEM_CLOSED = 0;
const s32 USE_ITEM_OPEN = 1;
const s32 USE_ITEM_OPENING = 2;
const s32 USE_ITEM_CHOOSE = 3;
const s32 USE_ITEM_CHANGE = 4;  // the numbers of the one who got the item change
const s32 USE_ITEM_CLOSE = 5;
const s32 USE_ITEM_CLOSING = 6;

/** UseItem::m_Result. */
const s32 USE_ITEM_RESULT_USED = 1;
const s32 USE_ITEM_RESULT_CANCEL = 2;
const s32 USE_ITEM_RESULT_CLOSE_MENU = 3;  // the menu button was pressed

/** The window that asks who gets an item, Mario or one of his partners. */
class UseItem : public Item {
public:
    explicit UseItem(Manager* manager);
    ~UseItem() override;
    void update() override;
    bool prepare() override;
    void close() override;
    // Opens the window for m_Item. The pause menu passes true.
    void open(bool fromMenu);
    // Shows the name and HP of the party member `party` (null: none) on the window's slot `slot`.
    void setPartyStatus(s32 slot, const UseItemParty* party);
    // Plays the animation `anim` on channel `channel` of the slot `slot`'s button.
    void playSlotAnim(s32 slot, const char* anim, s32 channel, bool force);

    SceneNode* m_Node;  // 0x60: "UseItem"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;   // 0x70: Wdw_Select_UseItem, on the window's locator Lct_IO
    Layer m_Window;  // 0x1d0: Wdw_Common
    Layer m_Cursor;  // 0x330: Cursor_Finger
    s32 m_Busy = USE_ITEM_CLOSED;  // 0x490
    s32 m_Result = 0;              // 0x494: USE_ITEM_RESULT_*, 0 before the player chose
    s32 m_Item = 0;  // 0x498: the item used (WinWork::useItem)
    s32 m_CursorRow = 0;   // 0x49c: the row under the cursor, Mario's first
    s32 m_Timer = 0;       // 0x4a0: the frames of the step
    // The partners open counts: joined and not away.
    s32 m_PartyCount = 0;  // 0x4a4
    u64 reserved_4a8 = 0;
    math::Vec2 m_CursorPos;  // 0x4b0: where the finger is
    bool m_FromMenu = false;  // 0x4b8: opened from the pause menu
    u8 pad_4b9[0x4c0 - 0x4b9];
    // Added to the item's position for the window's model.
    math::Vec3 m_WindowOffset = math::Vec3Static::Zero();  // 0x4c0
    // The partners on the window's slots 1 on: the one following Mario, then the others in
    // g_UseItemParties order (update).
    const UseItemParty* m_PartySlots[7];  // 0x4d0
    u8 pad_508[0x520 - 0x508];
};
static_assert(offsetof(UseItem, m_WindowOffset) == 0x4c0, "UseItem layout");
static_assert(sizeof(UseItem) == 0x520, "UseItem layout");

/** The key and button guides of the HUD. */
class KpaUI : public Item {
public:
    explicit KpaUI(Manager* manager);
    ~KpaUI() override;
    void update() override;
    bool prepare() override;
    void close() override;

    void show();
    // Sets the text and animations of the key guide on locator `lct`.
    void setKey(const char* lct, const char* textNode, const char* msgLabel, const char* typeAnim,
                const char* inAnim);
    void keySettingHide();
    void keySettingGround();
    void keySettingSea();
    void keySettingPlane();
    void keySettingRoll();
    void keySettingPaper();

    SceneNode* m_Node;  // 0x60: "KpaUI"
    u8 pad_68[0x70 - 0x68];
    Layer m_KeyLayer;     // 0x70: Info_kpa
    Layer m_ButtonLayer;  // 0x1d0: Info_Status_Key
    bool m_LifeShown = false;  // 0x330 (DispLife)
};
static_assert(sizeof(KpaUI) == 0x340, "KpaUI layout");
static_assert(offsetof(KpaUI, m_Node) == 0x60, "KpaUI layout");
static_assert(offsetof(KpaUI, m_LifeShown) == 0x330, "KpaUI layout");

/** Status::m_TokenState. */
const s32 TOKEN_STATE_NONE = 0;
const s32 TOKEN_STATE_IN = 1;
const s32 TOKEN_STATE_SHOWN = 2;
const s32 TOKEN_STATE_OUT = 3;

/** What the status bar's token counter counts (Status::m_TokenKind). */
const s32 TOKEN_KIND_MONTE = 0;
const s32 TOKEN_KIND_STAR_PIECE = 1;
const s32 TOKEN_KIND_SHINE = 2;
const s32 TOKEN_KIND_ITEM = 3;

/** The status bar: HP, FP, coins and the counters next to them. */
class Status : public Item {
public:
    explicit Status(Manager* manager);
    ~Status() override;
    void update() override;
    bool prepare() override;
    void close() override;    // nothing to do

    // Shows the item counts; `yuu` leaves the layout as it is (the StatusItemOn_yuu native).
    void itemOn(bool yuu);
    void shineOn();
    void starPieceOn();
    void monteOn(bool show, bool onlyLayout);

    // Starts the item display of the shop-style info.
    void setupItem();
    // Moves the token count shown towards `count`, with the sound of its kind.
    void updateTokenCount(s32 count);

    SceneNode* m_Node;  // 0x60: "Shop_Normal"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;     // 0x70: Shop_Normal
    Layer m_KeyLayer;  // 0x1d0: Info_System_Key
    // 0: no token shown; TOKEN_STATE_OUT while it leaves.
    s32 m_TokenState = 0;  // 0x330
    s32 m_MonteChanging = 0;  // 0x334
    s32 m_TokenKind = 0;  // 0x338: TOKEN_KIND_*
    bool m_ShopItemOn = false;  // 0x33c
    s32 m_CountsHeld = 0;  // 0x340: not 0: update leaves the counts as they are
};
static_assert(sizeof(Status) == 0x350, "Status layout");
static_assert(offsetof(Status, m_Node) == 0x60, "Status layout");
static_assert(offsetof(Status, m_CountsHeld) == 0x340, "Status layout");

/** The "skip" prompt of cut scenes. */
class Skip : public Item {
public:
    explicit Skip(Manager* manager);
    ~Skip() override;
    void update() override;
    bool prepare() override;
    void close() override;
    // Shows the prompt: the key guide's "on" animation and the text "Info_Skip".
    void on();

    SceneNode* m_Node;  // 0x60: "Skip"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Info_System_Key, in the fade scene; SkipOff hides it
};
static_assert(sizeof(Skip) == 0x1d0, "Skip layout");
static_assert(offsetof(Skip, m_Node) == 0x60, "Skip layout");
static_assert(offsetof(Skip, m_Layer) == 0x70, "Skip layout");

/** The steps of the Puni counter and of the count-down timer (PuniCounter::m_State, Timer::m_State). */
const s32 INFO_STATE_HIDDEN = 0;
const s32 INFO_STATE_OPEN = 1;
const s32 INFO_STATE_SHOWN = 2;
const s32 INFO_STATE_CLOSE = 3;
const s32 INFO_STATE_WAIT_OUT = 4;  // the closing animation plays

/** The puni counter of the Great Boggly Tree (RTTI ui::hud::PuniCounter). */
class PuniCounter : public Item {
public:
    explicit PuniCounter(Manager* manager);
    // Shows the two counts for a frame, with the changing look when `change` (mri::DispPuniNum).
    void dispNum(s32 count1, s32 count2, bool change);
    ~PuniCounter() override;
    void update() override;
    bool prepare() override;
    void close() override;

    SceneNode* m_Node;  // 0x60: "Info_Puni"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State = INFO_STATE_HIDDEN;  // 0x1d0: INFO_STATE_*
    s32 pad_1d4 = 0;
    s32 m_Count = 0;  // 0x1d8: frames to wait in the current step
};
static_assert(sizeof(PuniCounter) == 0x1e0, "PuniCounter layout");
static_assert(offsetof(PuniCounter, m_Node) == 0x60, "PuniCounter layout");
static_assert(offsetof(PuniCounter, m_Count) == 0x1d8, "PuniCounter layout");

/** The count-down timer (RTTI ui::hud::Timer). */
class Timer : public Item {
public:
    explicit Timer(Manager* manager);
    // Shows `seconds` and `hundredths` on the digits for a frame, opening the timer when `show` and closing
    // it otherwise (wld::CountDownMain).
    void setTime(s32 seconds, s32 hundredths, bool show);
    ~Timer() override;
    void update() override;
    bool prepare() override;
    void close() override;

    SceneNode* m_Node;  // 0x60: "Info_Timer"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State = INFO_STATE_HIDDEN;  // 0x1d0: INFO_STATE_*
    s32 pad_1d4 = 0;
    s32 m_Count = 0;  // 0x1d8: frames to wait in the current step
    bool m_EventPos = false;  // 0x1dc: shown at its place for events ("Info_Timer_Pos_Event")
    bool m_Closed = false;  // 0x1dd: the closing animation has ended
};
static_assert(sizeof(Timer) == 0x1e0, "Timer layout");
static_assert(offsetof(Timer, m_Node) == 0x60, "Timer layout");
static_assert(offsetof(Timer, m_Closed) == 0x1dd, "Timer layout");

/**
 * One key of the on-screen keyboard (RTTI ui::hud::KeyModel; 0x1c0 bytes): a "Btn_Common_Keyboard_Word"
 * layout showing its character, and the keys the cursor moves to.
 */
class KeyModel {
public:
    virtual ~KeyModel();

    // Has `layer` (the key's own m_Layer) print the key's character once it has loaded.
    void setup(Layer* layer);
    // Plays animation `name` on the key's layout at once, dropping the queued ones.
    void playAnim(const std::string& name) {
        m_Layer.m_AnimQueue.clear();
        m_Layer.playAnim(name.c_str(), 0, true, false, false);
    }
    // Queues animation `name` behind the one that plays.
    void queueAnim(const std::string& name) { m_Layer.queueAnim(name.c_str(), 0); }

    f32 m_Column = 0.0f;  // 0x8: the key's place on the keyboard
    f32 m_Row = 0.0f;     // 0xc
    Layer m_Layer;  // 0x10
    // The character(s) the key types, in UTF-16, and their count.
    u16 m_Text[0x10];       // 0x170
    s32 m_TextLength = 0;   // 0x190
    // The keys the cursor moves to left, right, up and down (as KEY_DIR_*); null where there is none.
    KeyModel* m_Next[4] = {};  // 0x198
    // The directions that leave the key grid for the decision button (KEY_DIR_*).
    u32 m_EdgeDirs = 0;  // 0x1b8
    // The key of the letter that is missing or was regained: p in most languages.
    bool m_IsDefault = false;  // 0x1bc
    u8 pad_1bd[0x1c0 - 0x1bd];
};
static_assert(sizeof(KeyModel) == 0x1c0, "KeyModel layout");

/** The directions of the keyboard's cursor, in the order of KeyModel::m_Next and Keyboard::m_DecisionNext. */
const u32 KEY_DIR_LEFT = 0x1;
const u32 KEY_DIR_RIGHT = 0x2;
const u32 KEY_DIR_UP = 0x4;
const u32 KEY_DIR_DOWN = 0x8;

/** Keyboard::m_State. */
const s32 KEYBOARD_STATE_MAKE_KEYS = 0;
const s32 KEYBOARD_STATE_LOAD = 1;     // waits until the layouts are built
const s32 KEYBOARD_STATE_LAYOUT = 2;   // places the keys
const s32 KEYBOARD_STATE_START = 3;    // points the finger at the first key
const s32 KEYBOARD_STATE_INPUT = 4;    // typing
const s32 KEYBOARD_STATE_CONFIRM = 5;  // asks whether the word is right
const s32 KEYBOARD_STATE_FINISH = 6;
const s32 KEYBOARD_STATE_END = 7;

/**
 * Keyboard::m_Type (the script's BeginKeyboard): how the key of the letter stolen in chapter 4
 * (KeyModel::m_IsDefault) looks, and which question is asked.
 */
const s32 KEYBOARD_TYPE_KEY_LOCKED = 0;    // the key is missing
const s32 KEYBOARD_TYPE_KEY_REGAINED = 1;  // the key is back and marked
const s32 KEYBOARD_TYPE_OTHER = 2;         // the messages msg_nameent_4 and msg_nameent_ok_01

/** The on-screen keyboard. */
class Keyboard : public Item {
public:
    explicit Keyboard(Manager* manager);
    ~Keyboard() override;
    void update() override;
    bool prepare() override;
    void close() override;
    void setupToOffScreen();
    // The word typed so far: the typed keys' characters up to the last one, a space for an empty slot between
    // them.
    std::string getInputWord();
    // The steps of update, one call each (invented names): makes the keys from the
    // message, lays them out and links them, moves the cursor and types, waits for the decision.
    void setupKeys();
    void setupLayout();
    void updateStep();

    s32 m_State = KEYBOARD_STATE_MAKE_KEYS;  // 0x60
    u8 pad_64[0x68 - 0x64];
    SceneNode* m_Node;  // 0x68: "Keyboard"
    // The keys of the grid; the destructor releases their layouts but not the keys.
    std::vector<KeyModel*> m_KeyModels;  // 0x70
    u8 pad_88[0x90 - 0x88];
    Layer m_Window;         // 0x90: Wdw_Common
    Layer m_KeyboardLayer;  // 0x1f0: Wdw_Keyboard
    Layer m_Cursor;         // 0x350: Cursor_Finger
    s32 m_Type;  // 0x4b0: KEYBOARD_TYPE_*
    u8 pad_4b4[0x4b8 - 0x4b4];
    // The key under the cursor, then the keys the decision button leaves to in each direction.
    KeyModel* m_CursorKey = nullptr;  // 0x4b8
    KeyModel* m_DecisionNext[4] = {};  // 0x4c0
    s32 m_InputPos = 0;  // 0x4e0: the slot of m_Keys the next key fills
    // The word is decided (WaitKeyboard then reads it), and WaitKeyboard's first call has been.
    bool m_Finished;  // 0x4e4
    bool m_Waited;    // 0x4e5
    u8 pad_4e6[0x4e8 - 0x4e6];
    // The direction the cursor left the grid in onto the decision button, 0 while on a key.
    u32 m_DecisionDir = 0;  // 0x4e8
    u8 pad_4ec[0x4f0 - 0x4ec];
    // The typed keys, one per slot of the word; eight slots the constructor fills with null.
    std::vector<KeyModel*> m_Keys;  // 0x4f0
};
static_assert(offsetof(Keyboard, m_Keys) == 0x4f0, "Keyboard layout");

/** PartySelect::m_State. */
const s32 PARTY_SELECT_STATE_LOAD = 0;
const s32 PARTY_SELECT_STATE_CLOSED = 1;
const s32 PARTY_SELECT_STATE_OPEN = 2;
const s32 PARTY_SELECT_STATE_CHOOSE = 3;
const s32 PARTY_SELECT_STATE_DECIDE = 4;
const s32 PARTY_SELECT_STATE_DECIDED = 5;  // waits for the icon's animation
const s32 PARTY_SELECT_STATE_CLOSE = 6;
const s32 PARTY_SELECT_STATE_CLOSING = 7;
const s32 PARTY_SELECT_STATE_CHANGE = 8;  // changes the partner and lets Mario go on

/** The wheel that changes the partner, open while L is held. */
class PartySelect : public Item {
public:
    explicit PartySelect(Manager* manager);
    ~PartySelect() override;
    void update() override;
    bool prepare() override;
    void close() override;
    // Opens the window when two partners or more can be chosen, stopping Mario for it.
    void open();
    // Lists the partners that joined and are not away, in the window's order.
    void collectParty();

    SceneNode* m_Node = nullptr;  // 0x60: "PartySelect"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Info_PartyChange
    Layer m_Fade;   // 0x1d0: Fade
    // The wheel's turn: the frame and length of the move, where it started and where it goes,
    // the angle now (degrees), and the curve (math::MOVE_TYPE_*).
    struct {
        f32 m_TurnFrame = 0.0f;   // 0x330
        f32 m_TurnFrames = 0.0f;  // 0x334
        f32 m_TurnFrom = 0.0f;    // 0x338
        f32 m_TurnTo = 0.0f;      // 0x33c
        f32 m_Angle = 0.0f;       // 0x340
        s32 m_TurnInterp = math::MOVE_TYPE_DECEL;  // 0x344
    };
    s32 m_State = PARTY_SELECT_STATE_LOAD;  // 0x348
    // What the last input came from (the left stick, the right one, the direction buttons), and
    // whether any came since the wheel opened.
    bool m_UseLeftStick = false;   // 0x34c
    bool m_UseRightStick = false;  // 0x34d
    bool m_UseButtons = false;  // 0x34e
    bool m_HadInput = false;   // 0x34f
    s32 m_Cursor = 0;          // 0x350: the index in m_Party of the partner chosen
    s32 m_Count = 0;           // 0x354
    s32 m_Party[8] = {};       // 0x358: the party ids that can be chosen
};
static_assert(offsetof(PartySelect, m_Fade) == 0x1d0, "PartySelect layout");
static_assert(offsetof(PartySelect, m_Party) == 0x358, "PartySelect layout");

/** Incoming::m_State. */
const s32 INCOMING_STATE_WAIT = 0;  // no notice shows
const s32 INCOMING_STATE_OPEN = 1;
const s32 INCOMING_STATE_OPENING = 2;
const s32 INCOMING_STATE_SHOWN = 3;
const s32 INCOMING_STATE_CLOSING = 4;

/** Incoming::m_ScrollState. */
const s32 INCOMING_SCROLL_WAIT = 0;
const s32 INCOMING_SCROLL_RUN = 1;
const s32 INCOMING_SCROLL_END = 2;

/** Incoming::m_DemoMode. */
const s32 INCOMING_DEMO_NONE = 0;
const s32 INCOMING_DEMO_HOLD = 1;  // a cut scene shows the notice and keeps it open
const s32 INCOMING_DEMO_PASS = 2;  // it shows and closes although Mario is stopped; nothing seen sets it

/** The "new mail" notice (RTTI ui::hud::Incoming). */
class Incoming : public Item {
public:
    // A mail waiting to be announced (RTTI ui::hud::Incoming::DisplayItem; 0x28 bytes).
    class DisplayItem {
    public:
        DisplayItem(std::string id, bool first);
        DisplayItem(const std::string& id, bool first, s32 time) : m_Id(id), m_First(first), m_Time(time) {}
        virtual ~DisplayItem();

        std::string m_Id;  // 0x8: the mail's name in s_UIMailData
        // 0x20: the queue was empty when it came (the notice vibrates for it).
        bool m_First;
        s32 m_Time;  // 0x24: frames left to show it (UI_PARAM_INCOMING_OPEN_TIME)
    };

    explicit Incoming(Manager* manager);
    ~Incoming() override;
    void update() override;
    bool prepare() override;
    void close() override;
    // Whether the notice must wait: a menu is open, Mario is busy or the coins are shown.
    bool isBlocked();
    // Queues mail `id` for the notice.
    void show(const char* id);

    std::vector<DisplayItem> m_Items;  // 0x60
    SceneNode* m_Node;  // 0x78: "Incoming"
    Layer m_Layer;      // 0x80: Info_NewMail
    s32 m_State = INCOMING_STATE_WAIT;  // 0x1e0
    // The sender title's scroll: its state, the frames left in it, the width of the text and how far it is.
    s32 m_ScrollState = INCOMING_SCROLL_WAIT;  // 0x1e4
    s32 m_ScrollCount = 0;   // 0x1e8
    f32 m_TextWidth = 0.0f;  // 0x1ec
    f32 m_Scroll = 0.0f;     // 0x1f0
    s32 m_DemoMode = INCOMING_DEMO_NONE;  // 0x1f4 (msg::StartDemoIncomingMail)
};
static_assert(offsetof(Incoming, m_DemoMode) == 0x1f4, "Incoming layout");
static_assert(sizeof(Incoming::DisplayItem) == 0x28, "Incoming::DisplayItem layout");
static_assert(offsetof(Incoming::DisplayItem, m_Time) == 0x24, "Incoming::DisplayItem layout");

/** TouRanking::m_Type. */
const s32 TOU_RANKING_TYPE_RANKING = 0;
const s32 TOU_RANKING_TYPE_EXHIBITION = 1;

/** TouRanking::m_State. */
const s32 TOU_RANKING_STATE_LOAD = 0;
const s32 TOU_RANKING_STATE_FILL = 1;  // fills the rows in once they are loaded
const s32 TOU_RANKING_STATE_OPENING = 2;
const s32 TOU_RANKING_STATE_CHOOSE = 3;
const s32 TOU_RANKING_STATE_QUESTION = 4;  // asks about the fighter chosen
const s32 TOU_RANKING_STATE_ANSWER = 5;    // opens the yes and no choice
const s32 TOU_RANKING_STATE_DECIDE = 6;
const s32 TOU_RANKING_STATE_CLOSING = 7;
const s32 TOU_RANKING_STATE_REOPEN = 8;
const s32 TOU_RANKING_STATE_CLOSED = 9;

/** The list of fighters of the Glitz Pit: the ranking, or the choice of an exhibition match. */
class TouRanking : public Item {
public:
    explicit TouRanking(Manager* manager);
    ~TouRanking() override;
    void update() override;
    bool prepare() override;  // Every layout has built
    void close() override;

    // Starts loading the rows' layouts.
    void buildModel();
    // The steps of update (invented names).
    void openList();
    void selectRow();
    void openQuestion();
    void openAnswer();
    void decideAnswer();
    void reopen();
    void updateLayers();

    s32 m_State = TOU_RANKING_STATE_LOAD;  // 0x60
    u8 pad_64[0x68 - 0x64];
    SceneNode* m_Node = nullptr;  // 0x68: "TouRanking"
    Layer m_Window;  // 0x70: Wdw_Common
    Layer m_Layer;   // 0x1d0: Wdw_Select_Arena
    Layer m_Cursor;  // 0x330: Cursor_Finger
    // The rows of the ranking, Unit_Select_Arena or Btn_Select_Arena by the kind of list.
    Layer m_Units[21];  // 0x490
    s32 m_Type = TOU_RANKING_TYPE_RANKING;  // 0x2170
    // Set once the player has left the ranking.
    bool m_Finished = false;  // 0x2174
    u8 pad_2175[0x2178 - 0x2175];
    s32 m_Choice = 0;  // 0x2178: the row chosen
    s32 m_Count = 0;   // 0x217c: the rows shown (21 at most)
    s32 m_Result = -1;  // 0x2180: the fighter chosen for an exhibition match, or -1
    f32 m_Scroll = 0.0f;  // 0x2184: eases half way to the first row shown each frame
    s32 m_Top = 0;     // 0x2188: the first of the seven rows shown
    u8 pad_218c[0x2190 - 0x218c];
    Selector* m_Selector = nullptr;  // 0x2190
    // FAKE: Unowned: the original's destructor doesn't destroy the handle.
    util::Unowned<msg::Handle<msg::Message> > m_Message;  // 0x2198
    u8 pad_21b8[0x21c0 - 0x21b8];
};
static_assert(sizeof(TouRanking) == 0x21c0, "TouRanking size");

/**
 * A HUD layout that a script shows (script handle ui::model; RTTI ui::hud::Model, derived
 * from ui::hud::Item).
 */
class Model : public Item {
public:
    explicit Model(Manager* manager);
    ~Model() override;
    void update() override;
    bool prepare() override;  // Prepares the layout, true once it is
    void close() override;    // Hides it and asks for deletion

    // Starts loading layout `name` into the fade scene (`priority`, the Create natives' flag) or the 2D scene
    // of the field, or always into the fade scene.
    void setup(const char* name, bool priority);
    void setupToFadeScene(const char* name);
    void itemTextureReplace(const char* itemId);
    void createLocator(const char* node, const char* lctNode);
    // The world position of locator `node` of the model on locator `lct`, zero when it has none (name
    // invented after the GetLocatorWorldPos native).
    math::Vec3 getLocatorWorldPos(const char* lct, const char* node);
    // Shows digit `digit` (0 the highest) of the coin counter as `value`, or moves it out of sight for a
    // negative value.
    void setCoinDigit(s32 digit, s32 value);
    void setTextCursor(const char* node, f32 x, f32 y);
    void setTextDrawFlagLeft(const char* node);
    void setTextLineHeight(const char* node, s32 height);
    s32 calcTextWidth(const char* node, const char* msgLabel);
    void setText(const char* node, const char* msgLabel);
    void setText(const char* node, const char* msgLabel, s32 value);
    void setText(const char* node, const char* msgLabel, s32 value1, s32 value2);
    void setText(const char* node, const char* msgLabel, s32 value1, s32 value2, s32 value3);
    void setText(const char* node, const char* msgLabel, const char* value1, s32 value2);
    void setBindText(const char* lct, const char* node, const char* msgLabel, s32 value, s32 value1, s32 value2);
    void setupCoin(s32 num);

    SceneNode* m_Node;  // 0x60: "Model"
    u8 pad_68[0x70 - 0x68];
    // Its layout; the layout's parts are the models drawn with it (SetTargetMonitorID sets the
    // monitor of each).
    Layer m_Layer;  // 0x70
    bool m_Loading;  // 0x1d0: setup started a layout; close clears it
    bool m_Visible;  // 0x1d1
    bool m_LayoutReady;  // 0x1d2: prepare has built the layout
};
static_assert(sizeof(Model) == 0x1e0, "Model layout");
static_assert(offsetof(Model, m_Node) == 0x60, "Model layout");
static_assert(offsetof(Model, m_LayoutReady) == 0x1d2, "Model layout");

}  // namespace hud
}  // namespace ui
