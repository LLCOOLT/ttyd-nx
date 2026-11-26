#pragma once

// HUD items that the ui::hud natives drive (RTTI ui::hud::Caption, Explain, UseItem, KpaUI, Status,
// Skip, Keyboard, TouRanking, Model; each derives from ui::hud::Item). Only the members the
// natives use are mapped; the methods are not decompiled yet.

#include <arm_neon.h>

#include <vector>

#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace ui {
namespace hud {

// The notification window of an item got or used (RTTI ui::hud::NotificationItem; built by the
// msg item natives, which keep it in the context's native work).
class NotificationItem {
public:
    u8 pad_0[0xbc0];
    bool m_Use;  // set by the UseEvt natives
    u8 pad_bc1[0xbe0 - 0xbc1];
    math::Vec3 m_Pos;  // where the item appears, when m_PosSet
    bool m_PosSet;
};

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
    // The labels of the message open() shows and of the one that stays, then the last pair set
    // with `overwrite` (the message and the map's name).
    std::string m_Texts[4];  // 0x1e0
};
static_assert(sizeof(Caption) == 0x240, "Caption layout");

const s32 CAPTION_STATE_CLOSE = 4;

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

// The "saving" mark (RTTI ui::hud::SaveEffect).
class SaveEffect : public Item {
public:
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

    SceneNode* m_Node;  // 0x60: "Explain"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Wdw_Explain
    // The members up to 0x24c are only cleared or preset here; their users are not decompiled.
    u64 pad_1d0 = 0;
    std::string m_Texts[3];  // 0x1d8
    s32 pad_220 = 0;
    u8 pad_224[0x228 - 0x224];
    bool pad_228 = false;
    u8 pad_229[0x22c - 0x229];
    s32 pad_22c[5] = {};
    s32 pad_240 = 4;
    u8 pad_244 = 0;
    bool m_InRequested = false;  // 0x245
    u8 pad_246 = 0;
    bool m_ShowHands = false;  // 0x247: the hands part shows the owner's count
    bool m_ShowShine = false;  // 0x248
    bool m_ControlEnabled = true;  // 0x249
    bool m_Ending = false;  // 0x24a: out() was called
    bool m_Shown = false;   // 0x24b
    s32 m_NeedBp = -1;  // 0x24c: the BP shown as needed, none when negative
};

// The item-use window (0x71009b2ff8).
class UseItem : public Item {
public:
    explicit UseItem(Manager* manager);  // 0x71009b2ff8
    ~UseItem() override;                 // 0x71009b35f0

    SceneNode* m_Node;  // 0x60: "UseItem"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;   // 0x70: Wdw_Select_UseItem, on the window's locator Lct_IO
    Layer m_Window;  // 0x1d0: Wdw_Common
    Layer m_Cursor;  // 0x330: Cursor_Finger
    // Not 0 while the window is open.
    s32 m_Busy = 0;  // 0x490
    s32 m_Result = 0;
    u64 pad_498[4] = {};
    bool pad_4b8 = false;
    u8 pad_4b9[0x4c0 - 0x4b9];
    // Added to the item's position for the window's model.
    math::Vec3 m_WindowOffset = math::Vec3Static::Zero();  // 0x4c0
};
static_assert(offsetof(UseItem, m_WindowOffset) == 0x4c0, "UseItem layout");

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

// The "skip" prompt of cut scenes (0x71009b60a4).
class Skip : public Item {
public:
    void on();  // 0x71009b665c
};

// The puni counter of the Great Boggly Tree (RTTI ui::hud::PuniCounter).
class PuniCounter : public Item {
public:
    explicit PuniCounter(Manager* manager);  // 0x71009a1300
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

// The count-down timer (RTTI ui::hud::Timer).
class Timer : public Item {
public:
    explicit Timer(Manager* manager);  // 0x71009a2158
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

// The on-screen keyboard (0x71009ab980).
class Keyboard : public Item {
public:
    explicit Keyboard(Manager* manager);  // 0x71009ab980
    void setupToOffScreen();  // 0x71009ac450

    u8 pad_60[0x68 - 0x60];
    SceneNode* m_Node;  // 0x68: "Keyboard"
    u8 pad_70[0x90 - 0x70];
    Layer m_Window;         // 0x90: Wdw_Common
    Layer m_KeyboardLayer;  // 0x1f0: Wdw_Keyboard
    Layer m_Cursor;         // 0x350: Cursor_Finger
    u8 pad_4b0[0x4f0 - 0x4b0];
    // Eight slots the constructor fills with null.
    std::vector<void*> m_Keys;  // 0x4f0
};
static_assert(offsetof(Keyboard, m_Keys) == 0x4f0, "Keyboard layout");

// The window that changes the partner (0x71009afb04).
class PartySelect : public Item {
public:
    explicit PartySelect(Manager* manager);  // 0x71009afb04

    SceneNode* m_Node;  // 0x60: "PartySelect"
    u8 pad_68[0x70 - 0x68];
    Layer m_Layer;  // 0x70: Info_PartyChange
    Layer m_Fade;   // 0x1d0: Fade
};
static_assert(offsetof(PartySelect, m_Fade) == 0x1d0, "PartySelect layout");

// The ranking window of the Tou minigame (0x7100ab77dc).
class TouRanking : public Item {
public:
    explicit TouRanking(Manager* manager);  // 0x7100ab77dc
    ~TouRanking() override;                 // 0x7100ab8cd8

    u8 pad_60[0x68 - 0x60];
    SceneNode* m_Node;  // 0x68: "TouRanking"
    Layer m_Window;  // 0x70: Wdw_Common
    Layer m_Layer;   // 0x1d0: Wdw_Select_Arena
    Layer m_Cursor;  // 0x330: Cursor_Finger
    // The rows of the ranking, Unit_Select_Arena or Btn_Select_Arena by the kind of list.
    Layer m_Units[21];  // 0x490
    s32 pad_2170;
    // Set once the player has left the ranking.
    bool m_Finished;  // 0x2174
    u8 pad_2175[0x2180 - 0x2175];
    s32 m_Result;
};

// A HUD layout that a script shows (script handle ui::model, unit 0x710097fb58; RTTI
// ui::hud::Model, derived from ui::hud::Item).
class Model : public Item {
public:
    ~Model() override;
    void update() override;   // 0x71009819c0
    bool prepare() override;  // 0x71009801b4: prepares the layout, true once it is
    void close() override;    // 0x71009801a4: hides it and asks for deletion

    void itemTextureReplace(const char* itemId);                     // 0x7100980258
    void createLocator(const char* node, const char* lctNode);       // 0x7100980318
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

    u8 pad_60[0x70 - 0x60];
    // Its layout; the layout's parts are the models drawn with it (SetTargetMonitorID sets the
    // monitor of each).
    Layer m_Layer;  // 0x70
    u8 pad_1d0;
    bool m_Visible;  // 0x1d1
};

}  // namespace hud
}  // namespace ui
