#pragma once

// An item on the field (RTTI wld::fld::item::Item, derived from wld::item::ItemBase, a
// character; constructor 0x7100457428). Only what the natives use is mapped.

#include <string>

#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace item {

class Item;
struct ItemData;

// The ids the ItemStateManager constructor stores each state at.
enum ItemStateId {
    ITEM_STATE_ENTRY_WAIT = 0,
    ITEM_STATE_WAIT_ORDER = 1,
    ITEM_STATE_ENTRY = 2,
    ITEM_STATE_BOUND = 3,
    ITEM_STATE_ESCAPE_BOUND = 4,
    ITEM_STATE_FALL = 5,
    ITEM_STATE_RISE = 6,
    ITEM_STATE_WATER_FALL = 7,
    ITEM_STATE_WAIT = 8,
    ITEM_STATE_REACTION = 9,
    ITEM_STATE_AROUND_REACTION = 10,
    ITEM_STATE_GET_ACTION = 11,
    ITEM_STATE_GET_QUICK = 12,
    ITEM_STATE_NO_TOUCH_GET_QUICK = 13,
    ITEM_STATE_PAUSE = 14,
    ITEM_STATE_ZOMBIE = 15,
    ITEM_STATE_OUT_SIDE_CONTROL = 16,
    ITEM_STATE_NUM = 17,
};
// A field item's state machine (RTTI wld::fld::item::ItemStateManager).
class ItemStateManager : public base::StateManager<Item, ItemStateId> {
public:
    explicit ItemStateManager(Item* item);  // 0x710055a6c8
    ~ItemStateManager() override;

    Item* m_Item;  // 0x40
};

// The bit of Item::m_ItemFlags that Display sets and Undisplay clears.
const u32 ITEM_FLAG_DISPLAY = 0x40;

class Item : public chr::Chr {
public:
    // A frame counter and the frame it runs to.
    struct Timer {
        s32 elapsed;
        s32 limit;
    };
    // The frame the item starts to blink at and the interval of its blinks.
    struct BlinkSpan {
        s32 start;
        s32 interval;
    };

    // Its node has wld::item::ItemBase's between it and Chr's.
    static const chr::ChrType* GetStaticType();

    void getItemManual();  // 0x7100459c70
    // Plays the effect and sound of getting the item (0x7100459ac8).
    void playGetEffect(bool useEffect, bool useSe);
    // Runs the get function of the map object the item came from (0x71004591d0).
    void runGetFuncForMobj();
    // Moves the item one frame along its direction at its speed (0x7100459e3c; the update of the
    // Bound, Fall and WaterFall states).
    void moveForward();
    // Sets the jump of a coin coming out (jump data "coin_entry", or "coin_entry_moon" on the moon
    // map "moo"; 0x7100459d48, Entry::enter).
    void setEntryJump();

    ItemStateManager* m_StateManager;  // 0xf20
    const ItemData* m_Data;            // 0xf28
    void* m_Dispos;         // 0xf30: the map's placement of the item, null for a dropped one
    u8 pad_f38[0xf40 - 0xf38];
    u32 m_ItemFlags;        // 0xf40 (item::SetItemFlgs, ITEM_FLG_*)
    bool m_EntryStarted;    // 0xf44: set by Entry::enter
    u8 pad_f45[0xf46 - 0xf45];
    // The item took the ITEMGET system flag out of the ignored ones; it puts it back once its get
    // event is over.
    bool m_ItemGetFlagTaken;  // 0xf46
    // Set by Entry::enter: the Entry state does not move the item while it is set.
    bool m_EntryStopped;  // 0xf47
    u8 pad_f48[0xf74 - 0xf48];
    // The height the item started its fall or bound at (Fall::enter, Bound::enter); it is removed
    // once it falls 10000 below it.
    f32 m_FallStartY;  // 0xf74
    u8 pad_f78[0xf94 - 0xf78];
    s32 m_VanishState;      // 0xf94 (item::DisableVanish)
    bool m_VanishActive;    // 0xf98
    u8 pad_f99[0xf9c - 0xf99];
    Timer m_VanishTimer;    // 0xf9c
    BlinkSpan m_Blink;      // 0xfa4
    Timer m_BlinkTimer;     // 0xfac
    s32 m_VanishFlag;       // 0xfb4
    s32 m_GetEventType;     // 0xfb8: 1 once item::SetItemGetEvent names an event
    bool m_GetItem;         // 0xfbc (item::IsGetItem)
    u8 pad_fbd[0xfc0 - 0xfbd];
    s32 m_NoGetCounter;     // 0xfc0: frames the item cannot be got for (item::SetNoGetCounter)
    f32 m_VanishFrames;     // 0xfc4 (item::SetVanishMsec)
    std::string m_GetFlag;  // 0xfc8: the flag item::SetItemGetFlag sets
    std::string m_GetEventName;    // 0xfe0 (item::SetItemGetEvent, GetItemGetEvent)
    std::string m_GetFunc;         // 0xff8 (item::SetItemGetFunc)
    std::string m_BoundSE;         // 0x1010 (item::SetBoundSE)
    as::ContextHandle m_GetEvent;  // 0x1028: the script run when the item is got
    u8 pad_1040[0x1070 - 0x1040];
    std::string m_GettableEffect;  // 0x1070 (item::SetGettableEffect)
    bool m_FirstInvisible;         // 0x1088 (item::IsFirstInvisible)
    bool m_CheckWaitFall;   // 0x1089 (item::SetCheckWaitFall)
};

}  // namespace item
}  // namespace fld

namespace chr {
// Out of line (0x7100510550): three levels of the type tree are not inlined.
template <>
fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr);
}  // namespace chr

namespace fld {
namespace item {

// The script type item::Handle: wld/fld/handles.h. Its constructors:
inline ItemHandle::ItemHandle(Item* item) : Handle<Item>(item) {}
inline ItemHandle::ItemHandle(const ItemHandle& h) : Handle<Item>(h.get()) {}
inline ItemHandle::ItemHandle(const chr::ChrHandle& h) : Handle<Item>(chr::DynamicCast<Item>(h.get())) {}

// The item called `name` (0x71003f8180).
ItemHandle GetHandle(const char* name, ItemHandle owner);
// The item called `name`, or null (0x71003f8340; GetHandle inlines it).
Item* Find(const char* name);

}  // namespace item
}  // namespace fld
}  // namespace wld
