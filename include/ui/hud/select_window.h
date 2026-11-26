#pragma once

// The item and option selection window (RTTI ui::hud::SelectWindow; its code is the unit at
// 0x71009915f0). Only the members the window natives use are mapped.

#include <string>

#include "math/vector.h"
#include "types.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace ui {
namespace hud {

// The type tags of SelectValue (the battle's wld::btl::unit::UNITWORK_* values).
const s32 SELECT_VALUE_INT = -10000000;
const s32 SELECT_VALUE_FLOAT = -230000000;
const s32 SELECT_VALUE_STRING = -260000000;

// A value as the window natives pass it, with the type tag of a battle UnitWork
// (wld::btl::unit::UNITWORK_INT, UNITWORK_FLOAT, UNITWORK_STRING).
struct SelectValue {
    s32 type;
    union {
        s64 i;
        f32 f;
    } value;  // 0x8
};

// One entry of the window kinds' table (wld::fld::data::s_UISelectWindowData in data_ui.elf).
struct UISelectWindowData {
    const char* layoutName;  // 0x0: the window's layout (buildWindow)
    u8 pad_8[0x28 - 0x8];
    const char* animPrefix;  // 0x28: put before the window's animation names
    u8 pad_30[0x5c - 0x30];
    s32 offsetX;   // 0x5c: added to the window's base x
    s32 rowCount;  // 0x60: rows shown before the list scrolls
    u8 pad_64[0x68 - 0x64];
};

// The state of the select window's list (the object at SelectWindow + 0xa50; the class name is
// not known).
struct SelectWork {
    // The entry of s_UISelectWindowData for the window's kind, or null (0x71009a5d58).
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
    // Moves the cursor towards the selected row, half the way each frame unless `immediate`
    // (0x71009aab34).
    void updateCursorPos(bool immediate);

    struct Item {
        u16 flags;  // ITEM_CHECKED, ITEM_CHECKED_MANY
        s16 itemId;  // the item's index in the item table (wld::fld::data::s_Data)
        u8 pad_4[2];
        u16 pouchIndex;
    };

    // WORK_CLOSED, WORK_PRESS_Y
    u16 flags;
    u8 pad_2[2];
    s32 closeRequests;
    s32 cursor;
    s32 top;  // 0xc: the first row shown
    math::Vec2 cursorPos;  // 0x10
    u8 pad_18[0x2c - 0x18];
    Item items[300];
    s32 itemCount;  // 0x98c
    s32 addItem;  // 0x990: the item the discard window adds at the top, or 0
    u8 pad_994[0x9a0 - 0x994];
    math::Vec3 basePos;  // 0x9a0: where the cursor points at the first row shown
    u8 pad_9b0[0x9c0 - 0x9b0];
    f32 rowHeight;       // 0x9c0
    u8 pad_9c4[0x9c8 - 0x9c4];
    // The window's kind, an index into s_UISelectWindowData, as the script passed it.
    SelectValue kind;  // 0x9c8
};
static_assert(offsetof(SelectWork, kind) == 0x9c8, "SelectWork layout");

const u16 WORK_CLOSED = 0x4000;
const u16 WORK_PRESS_Y = 0x8000;
const u16 ITEM_CHECKED = 0x10;
const u16 ITEM_CHECKED_MANY = 0x20;

// The kinds of select window (script constants window::WINMGR_SELECT_*).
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

class SelectWindow : public Item {
public:
    ~SelectWindow() override;  // 0x71009a62e0
    void update() override;    // 0x71009a6e54
    bool prepare() override;   // 0x71009a6e4c
    void close() override;     // 0x71009a6688

    // `name` with the animation prefix of the window's kind (0x71009a5af8).
    std::string getAnimName(const char* name);
    // Shows the scroll bar when the list has more items than rows (0x71009aac2c).
    void updateScrollAnim();
    // The title shown with the next window (0x71009a68e4).
    void setArgTitle(const char* title);
    void setSelectable(s32 index, bool selectable, bool sameMode);  // 0x71009a7e10
    // Loads the cursor layout, then the window of the kind the work holds (0x71009a6124).
    void build();
    // Loads the window layout of kind `kind` (0x71009a64e0).
    void buildWindow(s32 kind);

    s32 m_Price;
    u8 pad_64[0xa50 - 0x64];
    SelectWork* m_Work;
    s32 m_EraseRequest;  // 0xa58: set by ItemSelectIndex_Erase, cleared once the item is gone
    u8 pad_a5c[0xa60 - 0xa5c];
    s32 m_EraseIndex;  // 0xa60: the item to erase
    u8 pad_a64[0xa68 - 0xa64];
    s32 m_Arg;
    u8 pad_a6c[0xa70 - 0xa6c];
    std::string m_ArgTitle;  // 0xa70: setArgTitle's title
    SceneNode* m_Node;     // 0xa88: "SelectWindow"
    Layer m_Layer;         // 0xa90
    Layer m_WindowLayer;   // 0xbf0: the window buildWindow sets up (Wdw_Select_Item_Key, ...)
    s32 m_BuildStep;       // 0xd50: cleared with m_Prepared when the window's kind changes
};

}  // namespace hud
}  // namespace ui
