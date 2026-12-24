#pragma once

// The item and option selection window (RTTI ui::hud::SelectWindow).

#include <string>

#include "math/vector.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace ui {
namespace hud {

/** The type tags of SelectValue (the battle's wld::btl::unit::UNITWORK_* values). */
const s32 SELECT_VALUE_INT = -10000000;
const s32 SELECT_VALUE_FLOAT = -230000000;
const s32 SELECT_VALUE_STRING = -260000000;
/** No value, and a list of item indices ended by -1 (the item select windows). */
const s32 SELECT_VALUE_NULL = -250000000;
const s32 SELECT_VALUE_LIST = -270000000;

/**
 * A value as the window natives pass it, with the type tag of a battle UnitWork
 * (wld::btl::unit::UNITWORK_INT, UNITWORK_FLOAT, UNITWORK_STRING).
 */
struct SelectValue {
    s32 type;
    union {
        s64 i;
        f32 f;
        const s32* list;     // SELECT_VALUE_LIST
        const char* string;  // SELECT_VALUE_STRING
    } value;  // 0x8
};
static_assert(sizeof(SelectValue) == 0x10, "SelectValue layout");
static_assert(offsetof(SelectValue, value) == 0x8, "SelectValue layout");

/** One entry of the window kinds' table (wld::fld::data::s_UISelectWindowData in data_ui.elf). */
struct UISelectWindowData {
    const char* layoutName;  // 0x0: the window's layout (buildWindow)
    u8 pad_8[0x10 - 0x8];
    const char* title;        // 0x10: the window's title message (getTitle)
    const char* titleSingle;  // 0x18: added to the title when the list has one item or none
    const char* cursorLct;    // 0x20: the locator that follows the cursor's row, or null
    const char* animPrefix;  // 0x28: put before the window's animation names
    const char* rowAnimPrefix;  // 0x30: put before the rows' animation names (playRowAnim)
    const char* nameNode;   // 0x38: the text node of a row's name (drawRow)
    const char* extraNode;  // 0x40: the text node some kinds print a second text on, or null
    const char* nameLabel;  // 0x48: the message a row's name goes into, or null
    const char* scrollName;  // 0x50: the scroll bar's animation name (updateScrollBar)
    bool showsExplain;       // 0x58: the explanation window comes in with it
    u8 pad_59[0x5c - 0x59];
    s32 offsetX;   // 0x5c: added to the window's base x
    s32 rowCount;  // 0x60: rows shown before the list scrolls
    u8 pad_64[0x68 - 0x64];
};
static_assert(sizeof(UISelectWindowData) == 0x68, "UISelectWindowData layout");
static_assert(offsetof(UISelectWindowData, nameNode) == 0x38, "UISelectWindowData layout");
static_assert(offsetof(UISelectWindowData, rowCount) == 0x60, "UISelectWindowData layout");

/**
 * The state of the select window's list (the object at SelectWindow + 0xa50; the class name is not known).
 */
struct SelectWork {
    // The entry of s_UISelectWindowData for the window's kind, or null.
    const UISelectWindowData* getWindowData() const;
    // The kind as an index into s_UISelectWindowData.
    s32 getKindIndex() const {
        s32 index;
        if (kind.type == SELECT_VALUE_INT) {
            index = kind.value.i;
        } else if (kind.type == SELECT_VALUE_FLOAT) {
            index = kind.value.f;
        } else if (kind.type == SELECT_VALUE_STRING) {
            index = kind.value.i;
        } else {
            index = 0;
        }
        return index;
    }
    // Moves the cursor towards the selected row, half the way each frame unless `immediate`.
    void updateCursorPos(bool immediate);

    struct Item {
        u16 flags;  // ITEM_UNSELECTABLE to ITEM_ORDERED
        s16 itemId;  // the item's index in the item table (wld::fld::data::s_Data)
        u16 value;  // 0x4: the price or count the shop windows show (setSelectValue)
        u16 pouchIndex;
    };

    // WORK_*
    u16 flags;
    u8 pad_2[2];
    // SELECT_STEP_*; the scripts add one to it at SELECT_STEP_HOLD to have the window closed.
    s32 step;
    s32 cursor;
    s32 top;  // 0xc: the first row shown
    math::Vec2 cursorPos;  // 0x10
    f32 scroll;  // 0x18: the list's scroll, added to each row's height
    s32 entryCount;  // 0x1c: number of counter entries opened for this window
    union {
        s32 entries[3];      // 0x20..0x2b
        struct {
            s32 titleEntry;     // 0x20: the counter entry (g_CounterEntries) of the title window
            s32 helpEntry;      // 0x24: and of the help window
            s32 itemHelpEntry;  // 0x28: and of the item-help window
        };
    };
    Item items[300];
    s32 itemCount;  // 0x98c
    s32 addItem;  // 0x990: the item the discard window adds at the top, or 0
    u8 pad_994[0x9a0 - 0x994];
    math::Vec3 basePos;  // 0x9a0: where the cursor points at the first row shown
    math::Vec3 rowPos;   // 0x9b0: where the cursor points at the second row shown
    f32 rowHeight;       // 0x9c0
    bool hasLayout;      // 0x9c4: whether basePos and rowPos have been read
    bool closesOnDecide;  // 0x9c5: the window closes by itself after the choice; else the script closes it
    u8 pad_9c6[0x9c8 - 0x9c6];
    // The window's kind, an index into s_UISelectWindowData, as the script passed it.
    SelectValue kind;  // 0x9c8
};
static_assert(offsetof(SelectWork, kind) == 0x9c8, "SelectWork layout");
static_assert(sizeof(SelectWork::Item) == 0x8, "SelectWork::Item layout");
static_assert(offsetof(SelectWork::Item, value) == 0x4, "SelectWork::Item layout");
/** Empties the work of a selection window, its kind the integer 0. */
void ResetSelectWork(SelectWork* work);

/** SelectWork::flags. */
const u16 WORK_CAN_CANCEL = 0x100;  // B cancels the window (every window sets it)
const u16 WORK_DECIDED = 0x1000;    // the player has chosen or cancelled
const u16 WORK_CANCELLED = 0x2000;  // it was cancelled
const u16 WORK_CLOSED = 0x4000;     // the window has gone
const u16 WORK_PRESS_Y = 0x8000;    // the choice was made with Y

/** SelectWork::step: the steps of the window (SelectMain in selector.cpp). */
const s32 SELECT_STEP_OPEN = 0;
const s32 SELECT_STEP_BUILD = 1;  // waits for the layouts, then brings the window in
const s32 SELECT_STEP_PLACE = 2;
const s32 SELECT_STEP_WAIT_IN = 3;
const s32 SELECT_STEP_SHOW_CURSOR = 4;
const s32 SELECT_STEP_SELECT = 5;  // the player chooses
const s32 SELECT_STEP_DECIDED = 6;
const s32 SELECT_STEP_HOLD = 7;  // stays open for the script, unless closesOnDecide is set
const s32 SELECT_STEP_CLOSE = 8;
const s32 SELECT_STEP_END = 9;

/** SelectWork::Item::flags. */
const u16 ITEM_GRAY = 0x1;      // the icon is gray
const u16 ITEM_DISABLED = 0x2;  // plays the Disable animations
const u16 ITEM_UNSELECTABLE = 0x3;  // both: the row cannot be chosen (setSelectable)
const u16 ITEM_STAT_MAX = 0x4;  // Mario's stat is at its highest already
const u16 ITEM_EQUIPPED = 0x8;  // a badge that is worn
const u16 ITEM_CHECKED = 0x10;  // the row has a check mark
const u16 ITEM_CHECKED_MANY = 0x20;  // or the mark for several of the item
const u16 ITEM_ORDERED = 0x40;  // the request being worked on ("Order_On")

/** The kinds of select window (script constants window::WINMGR_SELECT_*). */
const s32 WINMGR_SELECT_KEYITEM = 0;
const s32 WINMGR_SELECT_ITEM = 1;
const s32 WINMGR_SELECT_ITEM_DISCARD = 2;
const s32 WINMGR_SELECT_BADGE = 3;
const s32 WINMGR_SELECT_SHOP_SELL = 4;
const s32 WINMGR_SELECT_SHOP_LEAVE = 5;
const s32 WINMGR_SELECT_SHOP_RECEIVE = 6;
const s32 WINMGR_SELECT_MODE_PARTYSELECT = 7;
const s32 WINMGR_SELECT_MODE_PARTYUP = 8;
const s32 WINMGR_SELECT_MODE_PARTYDOWN = 9;
const s32 WINMGR_SELECT_MODE_MARIOLEVELUP = 10;
const s32 WINMGR_SELECT_MODE_MARIOLEVELDOWN = 11;
const s32 WINMGR_SELECT_MODE_BADGEBUY = 12;
const s32 WINMGR_SELECT_MODE_BADGESELL = 13;
const s32 WINMGR_SELECT_MODE_BADGECHANGE = 14;
const s32 WINMGR_SELECT_MODE_BOTTAKURUCHANGE = 15;
const s32 WINMGR_SELECT_MODE_BOTTAKURU100 = 16;
const s32 WINMGR_SELECT_MODE_BOTTAKURU_WIN = 17;
const s32 WINMGR_SELECT_MODE_BOTTAKURU_DOU = 18;
const s32 WINMGR_SELECT_MODE_BTERESACHANGE = 19;
const s32 WINMGR_SELECT_MODE_JOHOYAPERFECT = 20;
const s32 WINMGR_SELECT_MODE_LUIGI = 21;
const s32 WINMGR_SELECT_MODE_SEVENWONDERS = 22;
const s32 WINMGR_SELECT_MODE_MOKORIM = 23;
const s32 WINMGR_SELECT_MODE_JOHOYAKETI = 24;
const s32 WINMGR_SELECT_ITEM_COOK = 25;
const s32 WINMGR_SELECT_MODE_QUEST = 26;
const s32 WINMGR_SELECT_MODE_ACMASTER = 27;
const s32 WINMGR_SELECT_BADGE_DISCARD = 28;

/** SelectWindow::m_BuildStep. */
const s32 SELECT_BUILD_LOAD = 0;   // the layouts load
const s32 SELECT_BUILD_IDLE = 1;   // ready, no window is open
const s32 SELECT_BUILD_ROWS = 2;   // the rows are given their look
const s32 SELECT_BUILD_OPEN = 3;
const s32 SELECT_BUILD_CLOSE = 4;  // the closing animation plays

/** SelectWindow::m_EraseRequest: the steps of taking an item out of the open list. */
const s32 SELECT_ERASE_NONE = 0;
const s32 SELECT_ERASE_START = 1;
const s32 SELECT_ERASE_WAIT_ANIM = 2;  // the row's animation plays
const s32 SELECT_ERASE_REMOVE = 3;
const s32 SELECT_ERASE_CLOSE_UP = 4;   // the rows below move up
const s32 SELECT_ERASE_END = 5;

/** The window that lets the player choose an item, a partner or another entry of a list. */
class SelectWindow : public Item {
public:
    explicit SelectWindow(Manager* manager);
    ~SelectWindow() override;
    void update() override;
    bool prepare() override;
    void close() override;

    // `name` with the animation prefix of the window's kind.
    std::string getAnimName(const char* name);
    // Shows the scroll bar when the list has more items than rows.
    void updateScrollAnim();
    // The title shown with the next window.
    void setArgTitle(const char* title);
    void setSelectable(s32 index, bool selectable, bool sameMode);
    // Sets the event flag that item `index` was seen, named by getSeenFlag ("GSWF_EVT_<kind>_ADDED_<id>",
    // empty for the kinds without one).
    void setSeenFlag(s32 index);
    std::string getSeenFlag(s32 index);
    // Keeps the price (and the BP of a badge) of item `index` for the shop window kinds.
    void setSelectValue(s32 kind, s32 index);
    // Plays animation `anim` (Default, Select, Push; their Disable forms on a disabled item) on channel
    // `channel` of row `index`'s part, from `frame` when not negative.
    void playRowAnim(s32 index, const char* anim, s32 channel, s32 frame);
    // Shows row `cursor` selected if it is in view, and row `prev` back as default.
    void updateRowSelect(s32 cursor, s32 prev);
    // Hides the ten row parts.
    void hideRows();
    // Draws row `index`, moving it from row `from`'s place by `rate` when `from` is not negative.
    void drawRow(f32 rate, s32 index, s32 from);
    // The parts of update that fill the visible rows and that erase the window (names invented; the original has
    // them inlined in update).
    void setupRows();
    void updateErase();
    // Updates the scroll bar.
    void updateScrollBar();
    // Prints message `label` on the window's title.
    void printTitle(const char* label);
    // The title: setArgTitle's, or the kind's.
    std::string getTitle();
    // Loads the cursor layout, then the window of the kind the work holds.
    void build();
    // Loads the window layout of kind `kind`.
    void buildWindow(s32 kind);

    s32 m_Price;   // 0x60: the price of the row chosen (setSelectValue)
    s32 m_NeedBp;  // 0x64: the badge's BP (setSelectValue)
    u8 pad_68[0x70 - 0x68];
    SelectWork m_WorkData;  // 0x70: what m_Work points at
    // (the work is 0x9e0 bytes: Vec3 aligns it to 16, so it ends at 0xa50)
    SelectWork* m_Work;
    s32 m_EraseRequest;  // 0xa58: SELECT_ERASE_*, set by ItemSelectIndex_Erase
    s32 m_EraseCount;    // 0xa5c: the frames left of the rows closing up over the erased item
    s32 m_EraseIndex;  // 0xa60: the item to erase
    s32 m_ShowLine;    // 0xa64: shows the line under the title (Wdw_Select_Item_Line_On)
    s32 m_Arg;         // 0xa68: a number from the script (window::SelectWindowSetArg)
    u8 pad_a6c[0xa70 - 0xa6c];
    std::string m_ArgTitle;  // 0xa70: setArgTitle's title
    SceneNode* m_Node;     // 0xa88: "SelectWindow"
    Layer m_Layer;         // 0xa90
    Layer m_WindowLayer;   // 0xbf0: the window buildWindow sets up (Wdw_Select_Item_Key, ...)
    s32 m_BuildStep;       // 0xd50: SELECT_BUILD_*; back to the first when the window's kind changes
};

/**
 * 0 while the select window `work` is open, -1 once cancelled, else 1 with the chosen row's values in
 * `results`.
 */
s32 GetSelectResult(void* work, SelectValue* results);

}  // namespace hud
}  // namespace ui

static_assert(offsetof(ui::hud::SelectWindow, m_Work) == 0xa50, "SelectWindow layout");
static_assert(offsetof(ui::hud::SelectWindow, m_Arg) == 0xa68, "SelectWindow layout");
static_assert(offsetof(ui::hud::SelectWindow, m_ArgTitle) == 0xa70, "SelectWindow layout");
