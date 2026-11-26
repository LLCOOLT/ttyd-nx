#pragma once

// A battle item (RTTI wld::btl::item::Item, a wld::item::ItemBase; that class is not mapped, so the item derives from the character here) and its state machine (RTTI
// wld::btl::item::ItemStateManager). Only what the state machine uses is mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"

namespace wld {
namespace btl {
namespace item {

class Item;

// The ids the ItemStateManager constructor stores each state at.
enum ItemStateId {
    ITEM_STATE_IDLE = 0,
    ITEM_STATE_INIT = 1,
    ITEM_STATE_MAIN = 2,
    ITEM_STATE_FALL = 3,
    ITEM_STATE_GET = 4,
    ITEM_STATE_BOUND = 5,
    ITEM_STATE_NUM = 6,
};

// The state machine of a battle item (RTTI wld::btl::item::ItemStateManager, 0x48 bytes).
class ItemStateManager : public base::StateManager<Item, ItemStateId> {
public:
    explicit ItemStateManager(Item* owner);  // 0x710079d4b0
    ~ItemStateManager() override;  // 0x710079d824 (deleting)

    Item* m_Item;  // 0x40: the owner again
};

class Item : public chr::Chr {
public:
    virtual ~Item();
};

}  // namespace item
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/item/item.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
extern template class wld::base::StateManager<wld::btl::item::Item, wld::btl::item::ItemStateId>;
