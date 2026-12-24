// A field item's EntryWait state (wld::fld::item::state::EntryWait).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

EntryWait::EntryWait(const char* name, s32 id) : ItemState(name, id) {}

void EntryWait::postCollision(Item* item) {}

void EntryWait::exit(Item* item) {}

/** Hides the item until its wait is over. */
void EntryWait::enter(Item* item) {
    item->hide();
}

/** Counts the wait down, then shows the item and starts it. */
void EntryWait::update(Item* item) {
    if (IsFieldClockRunning() && item->m_EntryWaitFrames != 0) {
        item->m_EntryWaitFrames--;
    }
    if (item->m_EntryWaitFrames != 0) {
        return;
    }
    item->show();
    item->m_TypeHandler->onEntry(item);
    // An item used at once without a get event is got without its reaction.
    if (item->m_GetEventName.empty() && item->m_Data->getEvent == nullptr &&
        item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        item->m_GetEventType = GET_EVENT_NONE;
        // FAKE: keeps the two assignments of m_GetEventType apart.
        FAKE_BARRIER();
        return;
    }
    item->m_GetEventType = GET_EVENT_RUN;
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
