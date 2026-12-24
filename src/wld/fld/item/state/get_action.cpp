// A field item's GetAction state (wld::fld::item::state::GetAction).

#include "as/string.h"
#include "sys/system.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

GetAction::GetAction(const char* name, s32 id) : ItemState(name, id) {}

void GetAction::enter(Item* item) {}

void GetAction::update(Item* item) {}

/**
 * Waits for the get event. An item that was not taken then goes back to the field; the notice for it is given only
 * while nothing holds the field.
 */
void GetAction::postCollision(Item* item) {
    if (item->m_GetEventName.empty()) {
        return;
    }
    as::Context* event = item->m_GetEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    if (item->m_ItemGetFlagTaken) {
        item->m_ItemGetFlagTaken = false;
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_ITEMGET;
    }
    if (!item->m_GetItem) {
        // The get event is over and the item was not taken (the pouch is full).
        if (IsFieldClockRunning() && sys::GetActiveSystemFlags() == 0) {
            item->m_TypeHandler->playGetSE(item->m_Data, false, 0, 0);
        }
        item->m_TypeHandler->onGetFailed(item);
        return;
    }
    SetCollected(as::string(item->m_Data->id));
}

/** A taken item counts as found. */
void GetAction::exit(Item* item) {
    if (item->m_GetItem) {
        SetCollected(as::string(item->m_Data->id));
    }
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
