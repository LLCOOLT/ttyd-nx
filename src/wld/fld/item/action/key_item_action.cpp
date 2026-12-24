// The type of the field's important things (wld::fld::item::action::KeyItemAction).

#include "as/string.h"
#include "pouch/pouch.h"
#include "wld/fld/item/action.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace action {

bool KeyItemAction::isGettable(const ItemData* data, s32* unused) {
    return true;
}

/**
 * Puts the key item in the pouch, marks it as found and starts the common get event unless the item has its
 * own.
 */
bool KeyItemAction::canGet(const ItemData* data, Item* item) {
    SetCollected(as::string(data->id));
    pouch::g_PouchData->getItem(data->id);
    if (item != nullptr && item->m_GetEventName.empty()) {
        item->runGetEvent("item_get_event", false);
    }
    return true;
}

/** Whether the pouch has the key item. */
bool KeyItemAction::isHeld(const ItemData* data) {
    return pouch::g_PouchData->checkItem(data->model) != 0;
}

/** Starts the item: got at once, waiting in its place, or coming out of its block. */
void KeyItemAction::onEntry(Item* item) {
    ItemStateId id;
    if (item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        id = ITEM_STATE_NO_TOUCH_GET_QUICK;
    } else {
        id = item->m_FromType == FROM_TYPE_STAY ? ITEM_STATE_WAIT : ITEM_STATE_ENTRY;
    }
    item->m_StateManager->change(id);
}

/** Starts the get: the quick one or the one with a reaction, by the item's event type. */
void KeyItemAction::startGet(Item* item) {
    ItemStateId id;
    if (item->m_GetEventType == GET_EVENT_NONE) {
        id = ITEM_STATE_GET_QUICK;
    } else if (item->m_GetEventType == GET_EVENT_RUN) {
        id = ITEM_STATE_REACTION;
    } else {
        return;
    }
    item->m_StateManager->change(id);
}

void KeyItemAction::onGetFailed(Item* item) {}

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
