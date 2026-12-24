// A field item's Zombie state (wld::fld::item::state::Zombie).

#include "sys/system.h"
#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Zombie::Zombie(const char* name, s32 id) : ItemState(name, id) {}

void Zombie::enter(Item* item) {}

void Zombie::postCollision(Item* item) {}

void Zombie::exit(Item* item) {}

/** Waits for the get event, lets the player go and has the item removed. */
void Zombie::update(Item* item) {
    as::Context* event = item->m_GetEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    if (item->m_ItemGetFlagTaken) {
        item->m_ItemGetFlagTaken = false;
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_ITEMGET;
    }
    item->m_StatusFlags |= chr::STATUS_REMOVABLE;
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
