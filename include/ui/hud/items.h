#pragma once

// HUD items that the ui::hud natives drive (RTTI ui::hud::Caption, Explain, UseItem, KpaUI, Status,
// Skip, Keyboard, TouRanking, Model; each derives from ui::hud::Item). Only the members the
// natives use are mapped; the methods are not decompiled yet.

#include <arm_neon.h>

#include <vector>

#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace msg {
class Message;
// Kept (possibly original): instantiated in another file, as in main.
extern template class Handle<Message>;
}  // namespace msg

namespace ui {
namespace hud {

class Selector;

// ui::hud::NotificationItem is in ui/hud/notification.h.

// The caption at the top of the screen (0x71009915f0).
class Caption : public Item {
public:
    explicit Caption(Manager* manager);  // 0x71009915f0
    ~Caption() override;                 // 0x71009917d0
    void update() override;   // 0x71009920f8
    bool prepare() override;  // 0x7100991a58
    void close() override;    // 0x7100991a34

    // Opens the caption when it has a message and is not on its way in already; `useStay` shows
    // the message it keeps, and without `force` a held caption opens only on a request
    // (0x7100991ce4).
    void open(bool holding, bool useStay, bool force);
    // Sets the message the caption shows, and the one it keeps showing (0x7100991afc).
    void setMessage(const char* msgLabel, const char* stayMsgLabel, bool overwrite, bool openRequest);
    // The message of the course the map is on: the one kept with `overwrite` while the map is the
    // same, else the map's entry of g_CaptionPlaces (0x7100991e28; ui::hud::GetCaptionCourseName).
    std::string getCourseName();

    SceneNode* m_Node;  // 0x60: the caption's node of the 2D scene ("caption")
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;    // 0x70
    bool m_Holding = true;  // 0x1d0: close() leaves the caption open while set
    bool m_OpenRequest = false;  // setMessage got a new message: update opens the caption
    bool m_Stopped = false;
    u8 pad_1d3;
    // 4 and above: closing or closed.
    s32 m_State = 0;
    s32 m_Timer = 0;  // frames a held caption stays
    u8 pad_1dc[0x1e0 - 0x1dc];
    // Separate members, not an array: the constructor's zeroing stores schedule as main's only so.
    std::string m_MsgLabel;        // 0x1e0: the label of the message open() shows
    std::string m_StayMsgLabel;    // 0x1f8: the label of the message that stays
    std::string m_CourseMsgLabel;  // 0x210: the message last set with `overwrite`
    std::string m_CourseMap;       // 0x228: the map's name when it was set
};
static_assert(sizeof(Caption) == 0x240, "Caption layout");

const s32 CAPTION_STATE_CLOSE = 4;

// The caption's message for a map, and the one it keeps (0x7100ef3500, 294 entries).
struct CaptionPlace {
    const char* map;  // "aji_00"
    const char* msgLabel;      // "Info_Place_aji01", or null
    const char* stayMsgLabel;
};
const s32 CAPTION_PLACE_COUNT = 294;
// Not written yet (0x7100ef3500): hidden, main reaches it with adrp from this file.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const CaptionPlace g_CaptionPlaces[CAPTION_PLACE_COUNT];

// The banner of a chapter's title (RTTI ui::hud::Telop; 0x7100992574 onward).
class Telop : public Item {
public:
    explicit Telop(Manager* manager);  // 0x7100992574
    ~Telop() override;                 // 0x7100992734
    void update() override;   // 0x7100992b58
    bool prepare() override;  // 0x7100992aa0
    void close() override;    // 0x7100992a7c

    SceneNode* m_Node;  // 0x60: "telop"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;   // 0x70
    // Set: the banner closes by itself once m_Timer has run out (update), and close() leaves it.
    bool m_Holding = true;  // 0x1d0
    u8 pad_1d1[0x1d4 - 0x1d1];
    s32 m_State = 0;  // 0x1d4: CAPTION_STATE_CLOSE and above once closing
    s32 m_Timer = 0;  // 0x1d8: frames left, from m_Msec
    u8 pad_1dc[0x1e0 - 0x1dc];
    std::string m_MsgLabel;  // 0x1e0
    s32 m_Msec = 0;          // 0x1f8: how long the banner shows (OpenTelop's msec)
    s32 m_PosIndex = 3;      // 0x1fc: 1 slides in from the left, others from the right (posIndex)
};
static_assert(sizeof(Telop) == 0x200, "Telop layout");
static_assert(offsetof(Telop, m_Node) == 0x60, "Telop layout");
static_assert(offsetof(Telop, m_PosIndex) == 0x1fc, "Telop layout");

// The "saving" mark (RTTI ui::hud::SaveEffect).
class SaveEffect : public Item {
public:
    // Loads the "Save" layout in the fade scene; `skipIn` starts the mark waiting (0x7100992fc8).
    SaveEffect(Manager* manager, bool skipIn);
    ~SaveEffect() override;   // 0x71009931f4
    void update() override;   // 0x710099356c
    bool prepare() override;  // 0x71009934e8
    void close() override;    // 0x71009934e4 (nothing to do)

    SceneNode* m_Node;  // 0x60: "SaveEffect"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State;          // 0x1d0: the step update() is at
    bool m_EndRequested;  // 0x1d4: the mark leaves once it is waiting
    u8 pad_1d5[0x1d8 - 0x1d5];
    math::Vec2 m_Pos;  // 0x1d8: where the mark shows
    bool m_SkipIn;     // 0x1e0: starts waiting, without the appearing animation
};
static_assert(sizeof(SaveEffect) == 0x1f0, "SaveEffect layout");
static_assert(offsetof(SaveEffect, m_Node) == 0x60, "SaveEffect layout");
static_assert(offsetof(SaveEffect, m_SkipIn) == 0x1e0, "SaveEffect layout");

// The explanation window (0x71009968bc).
class Explain : public Item {
public:
    explicit Explain(Manager* manager);  // 0x71009968bc
    ~Explain() override;                 // 0x7100996ab8
    void update() override;   // 0x7100997938
    bool prepare() override;  // 0x7100996cfc
    void close() override;    // 0x7100996cf0

    void out(s32 mode);  // 0x7100997730
    // Keeps `owner` and the texts with labels `label`, `label1` and `label2` (0x7100996e88).
    void setTexts(const void* owner, const char* label, const char* label1, const char* label2);
    // Shows the texts set last in the window's parts (0x7100997404).
    void updateTexts();
    // Scrolls the text on the stick and moves the scroll bar (inlined into update()).
    void updateScroll();

    SceneNode* m_Node;  // 0x60: "Explain"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Wdw_Explain
    // The item the texts explain (a wld::fld::item::ItemData; the hands part counts it), or null.
    const void* m_Owner = nullptr;  // 0x1d0
    std::string m_Texts[3];  // 0x1d8
    s32 m_Line = 0;  // 0x220: the first line shown (two at a time)
    s32 m_LineCount;  // 0x224: the text's lines plus one (setTexts)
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
    bool m_InRequested = false;  // 0x245
    bool m_LayoutReady = false;  // 0x246: prepare() has built the layout
    bool m_ShowHands = false;  // 0x247: the hands part shows the owner's count
    bool m_ShowShine = false;  // 0x248
    bool m_ControlEnabled = true;  // 0x249
    bool m_Ending = false;  // 0x24a: out() was called
    bool m_Shown = false;   // 0x24b
    s32 m_NeedBp = -1;  // 0x24c: the BP shown as needed, none when negative
};
static_assert(sizeof(Explain) == 0x250, "Explain layout");
static_assert(offsetof(Explain, m_Node) == 0x60, "Explain layout");
static_assert(offsetof(Explain, m_Line) == 0x220, "Explain layout");
static_assert(offsetof(Explain, m_LayoutReady) == 0x246, "Explain layout");
static_assert(offsetof(Explain, m_NeedBp) == 0x24c, "Explain layout");

// A party member the item-use window lists: its index in PouchData::party and its name's label.
// The window reads them from a table of 0x20-byte entries (0x7100f0e940).
struct UseItemParty {
    s32 party;
    const char* name;  // 0x08
    u8 pad_10[0x20 - 0x10];
};
static_assert(sizeof(UseItemParty) == 0x20, "UseItemParty layout");
static_assert(offsetof(UseItemParty, name) == 0x8, "UseItemParty layout");

// UseItem's partners, in the order of their slots after the one following Mario. Defined outside
// ui/hud/use_item: UseItem::update reaches it through the GOT and loads its entries.
extern UseItemParty g_UseItemParties[7];

// The item-use window (0x71009b2ff8).
class UseItem : public Item {
public:
    explicit UseItem(Manager* manager);  // 0x71009b2ff8
    ~UseItem() override;                 // 0x71009b35f0
    void update() override;   // 0x71009b3d08
    bool prepare() override;  // 0x71009b37e4
    void close() override;    // 0x71009b37d8
    // Opens the window for m_Item (0x71009b3838; name invented in the drafting of ui/hud_3). The
    // pause menu passes true.
    void open(bool fromMenu);
    // Shows the name and HP of the party member `party` (null: none) on the window's slot `slot`
    // (0x71009b3928; name invented).
    void setPartyStatus(s32 slot, const UseItemParty* party);
    // Plays the animation `anim` on channel `channel` of the slot `slot`'s button
    // (0x71009b5990; name invented).
    void playSlotAnim(s32 slot, const char* anim, s32 channel, bool force);

    SceneNode* m_Node;  // 0x60: "UseItem"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;   // 0x70: Wdw_Select_UseItem, on the window's locator Lct_IO
    Layer m_Window;  // 0x1d0: Wdw_Common
    Layer m_Cursor;  // 0x330: Cursor_Finger
    // Not 0 while the window is open.
    s32 m_Busy = 0;  // 0x490
    s32 m_Result = 0;
    s32 m_Item = 0;  // 0x498: the item used (WinWork::useItem)
    u32 pad_49c = 0;
    u32 pad_4a0 = 0;
    // The partners open() counts: joined and not away.
    s32 m_PartyCount = 0;  // 0x4a4
    u64 pad_4a8[2] = {};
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

// The key and button guides of the HUD (0x71009a3218).
class KpaUI : public Item {
public:
    explicit KpaUI(Manager* manager);  // 0x71009a3218
    ~KpaUI() override;                 // 0x71009a34ac
    void update() override;   // 0x71009a4524
    bool prepare() override;  // 0x71009a4208
    void close() override;    // 0x71009a41fc

    void show();               // 0x71009a37d8
    // Sets the text and animations of the key guide on locator `lct` (0x71009a3920).
    void setKey(const char* lct, const char* textNode, const char* msgLabel, const char* typeAnim,
                const char* inAnim);
    void keySettingHide();     // 0x71009a3aa4
    void keySettingGround();   // 0x71009a3bb4
    void keySettingSea();      // 0x71009a3cfc
    void keySettingPlane();    // 0x71009a3e3c
    void keySettingRoll();     // 0x71009a3f7c
    void keySettingPaper();    // 0x71009a40c0

    SceneNode* m_Node;  // 0x60: "KpaUI"
    u8 pad_68[0x70 - 0x68];
    Layer m_KeyLayer;     // 0x70: Info_kpa
    Layer m_ButtonLayer;  // 0x1d0: Info_Status_Key
    bool m_LifeShown = false;  // 0x330 (DispLife)
};
static_assert(sizeof(KpaUI) == 0x340, "KpaUI layout");
static_assert(offsetof(KpaUI, m_Node) == 0x60, "KpaUI layout");
static_assert(offsetof(KpaUI, m_LifeShown) == 0x330, "KpaUI layout");

// Status::m_TokenState.
const s32 TOKEN_STATE_NONE = 0;
const s32 TOKEN_STATE_IN = 1;
const s32 TOKEN_STATE_SHOWN = 2;
const s32 TOKEN_STATE_OUT = 3;

// What the status bar's token counter counts (Status::m_TokenKind).
const s32 TOKEN_KIND_MONTE = 0;
const s32 TOKEN_KIND_STAR_PIECE = 1;
const s32 TOKEN_KIND_SHINE = 2;
const s32 TOKEN_KIND_ITEM = 3;

// The status bar: HP, FP, coins and the counters next to them (0x71009a4568).
class Status : public Item {
public:
    explicit Status(Manager* manager);  // 0x71009a4568
    ~Status() override;                 // 0x71009a4810
    void update() override;   // 0x71009a5860
    bool prepare() override;  // 0x71009a4b40
    void close() override;    // 0x71009a4b3c (nothing to do)

    // Shows the item counts; `yuu` leaves the layout as it is (the StatusItemOn_yuu native).
    void itemOn(bool yuu);                       // 0x71009a541c
    void shineOn();                              // 0x71009a5584
    void starPieceOn();                          // 0x71009a56f0
    void monteOn(bool show, bool onlyLayout);    // 0x71009a4e4c

    // Starts the item display of the shop-style info (0x71009a520c).
    void setupItem();
    // Moves the token count shown towards `count`, with the sound of its kind (0x71009a502c).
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
    s32 m_CountsHeld = 0;  // 0x340: not 0: update() leaves the counts as they are
};
static_assert(sizeof(Status) == 0x350, "Status layout");
static_assert(offsetof(Status, m_Node) == 0x60, "Status layout");
static_assert(offsetof(Status, m_CountsHeld) == 0x340, "Status layout");

// The "skip" prompt of cut scenes (0x71009b60a4).
class Skip : public Item {
public:
    explicit Skip(Manager* manager);  // 0x71009b60a4
    ~Skip() override;                 // 0x71009b62b0
    void update() override;   // 0x71009b67dc
    bool prepare() override;  // 0x71009b65a4
    void close() override;    // 0x71009b65a0
    // Shows the prompt: the key guide's "on" animation and the text "Info_Skip".
    void on();  // 0x71009b665c

    SceneNode* m_Node;  // 0x60: "Skip"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Info_System_Key, in the fade scene; SkipOff hides it
};
static_assert(sizeof(Skip) == 0x1d0, "Skip layout");
static_assert(offsetof(Skip, m_Node) == 0x60, "Skip layout");
static_assert(offsetof(Skip, m_Layer) == 0x70, "Skip layout");

// The puni counter of the Great Boggly Tree (RTTI ui::hud::PuniCounter).
class PuniCounter : public Item {
public:
    explicit PuniCounter(Manager* manager);  // 0x71009a1300
    // Shows the two counts for a frame, with the changing look when `change`
    // (mri::DispPuniNum; 0x71009a1884).
    void dispNum(s32 count1, s32 count2, bool change);
    ~PuniCounter() override;                 // 0x71009a14b0
    void update() override;   // 0x71009a1fb0
    bool prepare() override;  // 0x71009a17c0
    void close() override;    // 0x71009a17a0

    SceneNode* m_Node;  // 0x60: "Info_Puni"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State = 0;  // 0x1d0: the step update() is at
    s32 pad_1d4 = 0;
    s32 m_Count = 0;  // 0x1d8: frames to wait in the current step
};
static_assert(sizeof(PuniCounter) == 0x1e0, "PuniCounter layout");
static_assert(offsetof(PuniCounter, m_Node) == 0x60, "PuniCounter layout");
static_assert(offsetof(PuniCounter, m_Count) == 0x1d8, "PuniCounter layout");

// The count-down timer (RTTI ui::hud::Timer).
class Timer : public Item {
public:
    explicit Timer(Manager* manager);  // 0x71009a2158
    // Shows `seconds` and `hundredths` on the digits for a frame, opening the timer when `show`
    // and closing it otherwise (wld::CountDownMain; 0x71009a272c).
    void setTime(s32 seconds, s32 hundredths, bool show);
    ~Timer() override;                 // 0x71009a2310
    void update() override;   // 0x71009a2fb4
    bool prepare() override;  // 0x71009a267c
    void close() override;    // 0x71009a2600

    SceneNode* m_Node;  // 0x60: "Info_Timer"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70
    s32 m_State = 0;  // 0x1d0: the step update() is at
    s32 pad_1d4 = 0;
    s32 m_Count = 0;  // 0x1d8: frames to wait in the current step
    bool m_EventPos = false;  // 0x1dc: shown at its place for events ("Info_Timer_Pos_Event")
    bool m_Closed = false;  // 0x1dd: the closing animation has ended
};
static_assert(sizeof(Timer) == 0x1e0, "Timer layout");
static_assert(offsetof(Timer, m_Node) == 0x60, "Timer layout");
static_assert(offsetof(Timer, m_Closed) == 0x1dd, "Timer layout");

// One key of the on-screen keyboard (RTTI ui::hud::KeyModel; 0x1c0 bytes): a
// "Btn_Common_Keyboard_Word" layout showing its character, and the keys the cursor moves to.
class KeyModel {
public:
    virtual ~KeyModel();  // 0x71009af2d0

    // Has `layer` (the key's own m_Layer) print the key's character once it has loaded (the
    // lambda is 0x71009af7ac; the call is inlined into Keyboard::update).
    void setup(Layer* layer);
    // Plays animation `name` on the key's layout at once, dropping the queued ones (inlined).
    void playAnim(const std::string& name) {
        m_Layer.m_AnimQueue.clear();
        m_Layer.playAnim(name.c_str(), 0, true, false, false);
    }
    // Queues animation `name` behind the one that plays (inlined).
    void queueAnim(const std::string& name) { m_Layer.queueAnim(name.c_str(), 0); }

    u64 pad_8 = 0;
    Layer m_Layer;  // 0x10
    // The character(s) the key types, in UTF-16, and their count.
    u16 m_Text[0x10];       // 0x170
    s32 m_TextLength = 0;   // 0x190
    // The keys the cursor moves to up, down, left and right (KEY_DIR_*); null where there is none.
    KeyModel* m_Next[4] = {};  // 0x198
    // The directions that leave the key grid for the decision button (KEY_DIR_*).
    u32 m_EdgeDirs = 0;  // 0x1b8
    // The key of the region's default character, where the cursor starts.
    bool m_IsDefault = false;  // 0x1bc
    u8 pad_1bd[0x1c0 - 0x1bd];
};
static_assert(sizeof(KeyModel) == 0x1c0, "KeyModel layout");

// The directions of the keyboard's cursor (update's moveCursor lambda).
const u32 KEY_DIR_UP = 0x1;
const u32 KEY_DIR_DOWN = 0x2;
const u32 KEY_DIR_LEFT = 0x4;
const u32 KEY_DIR_RIGHT = 0x8;

// The on-screen keyboard (0x71009ab980).
class Keyboard : public Item {
public:
    explicit Keyboard(Manager* manager);  // 0x71009ab980
    ~Keyboard() override;                 // 0x71009ac00c
    void update() override;               // 0x71009acf90
    bool prepare() override;              // 0x71009acefc
    void close() override;                // 0x71009ac274
    void setupToOffScreen();  // 0x71009ac450
    // The word typed so far: the typed keys' characters up to the last one, a space for an
    // empty slot between them (0x71009ac280; name invented).
    std::string getInputWord();
    // The steps of update(), one call each (inlined there by the link; names invented): makes the
    // keys from the message, lays them out and links them, moves the cursor and types, waits for
    // the decision.
    void setupKeys();
    void setupLayout();
    void updateStep();

    s32 m_State = 0;  // 0x60: the step update() is at
    u8 pad_64[0x68 - 0x64];
    SceneNode* m_Node;  // 0x68: "Keyboard"
    // The keys of the grid; the destructor releases their layouts but not the keys.
    std::vector<KeyModel*> m_KeyModels;  // 0x70
    u8 pad_88[0x90 - 0x88];
    Layer m_Window;         // 0x90: Wdw_Common
    Layer m_KeyboardLayer;  // 0x1f0: Wdw_Keyboard
    Layer m_Cursor;         // 0x350: Cursor_Finger
    s32 m_Type;  // 0x4b0: the kind of word typed (BeginKeyboard's type)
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

// The window that changes the partner (0x71009afb04).
class PartySelect : public Item {
public:
    explicit PartySelect(Manager* manager);  // 0x71009afb04
    ~PartySelect() override;                 // 0x71009afee8
    void update() override;                  // 0x71009b04a4
    bool prepare() override;                 // 0x71009b0460
    void close() override;                   // 0x71009b0214
    // Opens the window when two partners or more can be chosen, stopping Mario for it
    // (0x71009b0220; name invented).
    void open();
    // Lists the partners that joined and are not away, in the window's order (0x71009b0320;
    // name invented).
    void collectParty();

    SceneNode* m_Node = nullptr;  // 0x60: "PartySelect"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Info_PartyChange
    Layer m_Fade;   // 0x1d0: Fade
    // The wheel's turn: the frame and length of the move, where it started and where it goes,
    // the angle now (degrees), and the interpolation (intplGetValue).
    // One block with its own initialisers: the constructor stores the interpolation through the
    // block's address (add 0x330, then +0x14), as main does.
    struct {
        f32 m_TurnFrame = 0.0f;   // 0x330
        f32 m_TurnFrames = 0.0f;  // 0x334
        f32 m_TurnFrom = 0.0f;    // 0x338
        f32 m_TurnTo = 0.0f;      // 0x33c
        f32 m_Angle = 0.0f;       // 0x340
        s32 m_TurnInterp = 4;     // 0x344
    };
    s32 m_State = 0;          // 0x348: the step update() is at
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

// The "new mail" notice (RTTI ui::hud::Incoming).
class Incoming : public Item {
public:
    // A mail waiting to be announced (RTTI ui::hud::Incoming::DisplayItem; 0x28 bytes).
    class DisplayItem {
    public:
        DisplayItem(std::string id, bool first);
        DisplayItem(const std::string& id, bool first, s32 time) : m_Id(id), m_First(first), m_Time(time) {}
        virtual ~DisplayItem();  // 0x71009b2f18

        std::string m_Id;  // 0x8: the mail's name in s_UIMailData
        // 0x20: the queue was empty when it came (the notice vibrates for it).
        bool m_First;
        s32 m_Time;  // 0x24: frames left to show it (UI_PARAM_INCOMING_OPEN_TIME)
    };

    explicit Incoming(Manager* manager);  // 0x71009b1b1c
    ~Incoming() override;                 // 0x71009b1cc8
    void update() override;               // 0x71009b1fc8
    bool prepare() override;              // 0x71009b1f04
    void close() override;                // 0x71009b1ef8
    // Whether the notice must wait: a cut scene holds it, a menu is open, Mario is busy, ...
    // (0x71009b2a6c; name invented).
    bool isBlocked();
    // Queues mail `id` for the notice (0x71009b2b88).
    void show(const char* id);

    std::vector<DisplayItem> m_Items;  // 0x60
    SceneNode* m_Node;  // 0x78: "Incoming"
    Layer m_Layer;      // 0x80: Info_NewMail
    s32 m_State = 0;    // 0x1e0: the step update() is at
    // The sender title's scroll: its step, the frames left in it, the width of the text and the
    // scroll done.
    s32 m_ScrollState = 0;   // 0x1e4
    s32 m_ScrollCount = 0;   // 0x1e8
    f32 m_TextWidth = 0.0f;  // 0x1ec
    f32 m_Scroll = 0.0f;     // 0x1f0
    // Set while a cut scene shows the notice (StartDemoIncomingMail): 1 holds it, 2 lets it through.
    s32 m_DemoMode = 0;  // 0x1f4
};
static_assert(offsetof(Incoming, m_DemoMode) == 0x1f4, "Incoming layout");
static_assert(sizeof(Incoming::DisplayItem) == 0x28, "Incoming::DisplayItem layout");
static_assert(offsetof(Incoming::DisplayItem, m_Time) == 0x24, "Incoming::DisplayItem layout");

// The ranking window of the Tou minigame (0x7100ab77dc).
class TouRanking : public Item {
public:
    explicit TouRanking(Manager* manager);  // 0x7100ab77dc
    ~TouRanking() override;                 // 0x7100ab8cd8
    void update() override;   // 0x7100ab924c
    bool prepare() override;  // 0x7100ab90c4: every layout has built
    void close() override;    // 0x7100ab90b8

    // Sets the rows' layouts up (inlined into update; its lambda names it).
    void buildModel();
    // The steps of update (inlined at the link; invented names).
    void openList();
    void selectRow();
    void openQuestion();
    void openAnswer();
    void decideAnswer();
    void reopen();
    void updateLayers();

    // The window's state: 0 building the rows, 1 filling them in, 2 opening, 3 choosing, 4 to 6
    // the chosen fighter's question, 7 closing, 8 opening again, 9 closed.
    s32 m_State = 0;  // 0x60
    u8 pad_64[0x68 - 0x64];
    SceneNode* m_Node = nullptr;  // 0x68: "TouRanking"
    Layer m_Window;  // 0x70: Wdw_Common
    Layer m_Layer;   // 0x1d0: Wdw_Select_Arena
    Layer m_Cursor;  // 0x330: Cursor_Finger
    // The rows of the ranking, Unit_Select_Arena or Btn_Select_Arena by the kind of list.
    Layer m_Units[21];  // 0x490
    s32 m_Type = 0;  // 0x2170: Ranking or Exhibition (BeginTouRanking)
    // Set once the player has left the ranking.
    bool m_Finished = false;  // 0x2174
    u8 pad_2175[0x2178 - 0x2175];
    s32 m_Choice = 0;  // 0x2178: the row chosen
    s32 m_Count = 0;   // 0x217c: the rows shown (21 at most)
    s32 m_Result = -1;  // 0x2180
    f32 m_Scroll = 0.0f;  // 0x2184: eases half way to the first row shown each frame
    s32 m_Top = 0;     // 0x2188: the first of the seven rows shown
    u8 pad_218c[0x2190 - 0x218c];
    Selector* m_Selector = nullptr;  // 0x2190
    // FAKE: Unowned: main's destructor doesn't destroy the handle.
    util::Unowned<msg::Handle<msg::Message> > m_Message;  // 0x2198
    u8 pad_21b8[0x21c0 - 0x21b8];
};
static_assert(sizeof(TouRanking) == 0x21c0, "TouRanking size");

// A HUD layout that a script shows (script handle ui::model, unit 0x710097fb58; RTTI
// ui::hud::Model, derived from ui::hud::Item).
class Model : public Item {
public:
    explicit Model(Manager* manager);  // 0x710097fb58
    ~Model() override;                 // 0x710097fcc4
    void update() override;   // 0x71009819c0
    bool prepare() override;  // 0x71009801b4: prepares the layout, true once it is
    void close() override;    // 0x71009801a4: hides it and asks for deletion

    // Starts loading layout `name` into the fade scene (`priority`, the Create natives' flag) or
    // the 2D scene of the field (0x710097ffb4), or always into the fade scene (0x71009800b8;
    // names invented).
    void setup(const char* name, bool priority);
    void setupToFadeScene(const char* name);
    void itemTextureReplace(const char* itemId);                     // 0x7100980258
    void createLocator(const char* node, const char* lctNode);       // 0x7100980318
    // The world position of locator `node` of the model on locator `lct`, zero when it has
    // none (0x71009803c8; name invented after the GetLocatorWorldPos native).
    math::Vec3 getLocatorWorldPos(const char* lct, const char* node);
    // Shows digit `digit` (0 the highest) of the coin counter as `value`, or moves it out of
    // sight for a negative value (0x7100981694; name invented).
    void setCoinDigit(s32 digit, s32 value);
    void setTextCursor(const char* node, f32 x, f32 y);              // 0x710098050c
    void setTextDrawFlagLeft(const char* node);                      // 0x71009805c4
    void setTextLineHeight(const char* node, s32 height);            // 0x710098066c
    s32 calcTextWidth(const char* node, const char* msgLabel);       // 0x7100980744
    void setText(const char* node, const char* msgLabel);            // 0x7100980884
    void setText(const char* node, const char* msgLabel, s32 value);  // 0x7100980aac
    void setText(const char* node, const char* msgLabel, s32 value1, s32 value2);  // 0x7100980ce0
    void setText(const char* node, const char* msgLabel, s32 value1, s32 value2, s32 value3);  // 0x7100980f20
    void setText(const char* node, const char* msgLabel, const char* value1, s32 value2);  // 0x7100981168
    void setBindText(const char* lct, const char* node, const char* msgLabel, s32 value, s32 value1, s32 value2);  // 0x7100981478
    void setupCoin(s32 num);                                         // 0x7100981850

    SceneNode* m_Node;  // 0x60: "Model"
    u8 pad_68[0x70 - 0x68];
    // Its layout; the layout's parts are the models drawn with it (SetTargetMonitorID sets the
    // monitor of each).
    Layer m_Layer;  // 0x70
    bool m_Loading;  // 0x1d0: setup() started a layout; close() clears it
    bool m_Visible;  // 0x1d1
    bool m_LayoutReady;  // 0x1d2: prepare() has built the layout
};
static_assert(sizeof(Model) == 0x1e0, "Model layout");
static_assert(offsetof(Model, m_Node) == 0x60, "Model layout");
static_assert(offsetof(Model, m_LayoutReady) == 0x1d2, "Model layout");

}  // namespace hud
}  // namespace ui
