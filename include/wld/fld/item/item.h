#pragma once

// An item on the field (RTTI wld::fld::item::Item, derived from wld::item::ItemBase, a
// character; constructor 0x7100457428). Only what the natives use is mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace item {

class Item;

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

    u8 pad_f20[0xf30 - 0xf20];
    void* m_Dispos;         // 0xf30: the map's placement of the item, null for a dropped one
    u8 pad_f38[0xf40 - 0xf38];
    u32 m_ItemFlags;        // 0xf40 (item::SetItemFlgs, ITEM_FLG_*)
    u8 pad_f44[0xf46 - 0xf44];
    // The item took the ITEMGET system flag out of the ignored ones; it puts it back once its get
    // event is over.
    bool m_ItemGetFlagTaken;  // 0xf46
    u8 pad_f47[0xf94 - 0xf47];
    s32 m_VanishState;      // 0xf94 (item::DisableVanish)
    bool m_VanishActive;    // 0xf98
    u8 pad_f99[0xf9c - 0xf99];
    Timer m_VanishTimer;    // 0xf9c
    BlinkSpan m_Blink;      // 0xfa4
    Timer m_BlinkTimer;     // 0xfac
    s32 m_VanishFlag;       // 0xfb4
    u8 pad_fb8[0xfbc - 0xfb8];
    bool m_GetItem;         // 0xfbc (item::IsGetItem)
    u8 pad_fbd[0xfc4 - 0xfbd];
    f32 m_VanishFrames;     // 0xfc4 (item::SetVanishMsec)
    u8 pad_fc8[0x1028 - 0xfc8];
    as::ContextHandle m_GetEvent;  // 0x1028: the script run when the item is got
    u8 pad_1040[0x1089 - 0x1040];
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

// The script type item::Handle (0x20 bytes; RTTI wld::fld::item::ItemHandle). Its vtable is defined
// outside the natives.
}  // namespace item
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Item>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::item::Item>;

namespace wld {
namespace fld {
namespace item {

class ItemHandle : public Handle<Item> {
public:
    ItemHandle() {}
    explicit ItemHandle(Item* item) : Handle<Item>(item) {}
    ItemHandle(const ItemHandle& h) : Handle<Item>(h.get()) {}
    explicit ItemHandle(const chr::ChrHandle& h) : Handle<Item>(chr::DynamicCast<Item>(h.get())) {}
    virtual ~ItemHandle();
    ItemHandle& operator=(const ItemHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x7100557784).
    chr::ChrHandle toChrHandle() const;
};

// The item called `name` (0x71003f8180).
ItemHandle GetHandle(const char* name, ItemHandle owner);
// The item called `name`, or null (0x71003f8340; GetHandle inlines it).
Item* Find(const char* name);

}  // namespace item
}  // namespace fld
}  // namespace wld
