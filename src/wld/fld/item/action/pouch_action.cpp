// The type of the field's items and badges (wld::fld::item::action::PouchAction).

#include "as/string.h"
#include "pouch/pouch.h"
#include "ui/hud/notification.h"
#include "ui/manager.h"
#include "wld/fld/item/action.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace action {

// The frames a pouch item that was not got waits before it can be got again.
const s32 NO_GET_FRAMES = 60;

/** Whether the pouch has room for the item. */
bool PouchAction::isGettable(const ItemData* data, s32* unused) {
    return pouch::g_PouchData->canGetItem(data->id);
}

/** Puts the item in the pouch and marks it as found. False when there was no room. */
bool PouchAction::canGet(const ItemData* data, Item* item) {
    bool got = pouch::g_PouchData->getItem(data->id);
    SetCollected(as::string(data->id));
    if (item != nullptr) {
        // The notice plays the sound instead of the item.
        item->m_ItemFlags &= ~ITEM_FLG_DISP_UI;
        if (item->m_GetEventName.empty()) {
            item->runGetEvent("item_get_event", false);
        }
    }
    return got;
}

/** Whether the pouch has the item. */
bool PouchAction::isHeld(const ItemData* data) {
    return pouch::g_PouchData->checkItem(data->id) != 0;
}

/** Shows the notice of what was got (`got`) or did not fit; it plays the sound. */
void PouchAction::playGetSE(const ItemData* data, bool got, s32, s32) {
    if (data->kind == ITEM_KIND_USE_NORMAL) {
        return;
    }
    ui::hud::Manager* manager = ui::g_Manager;
    ui::hud::NotificationNews* news = new ui::hud::NotificationNews(manager);
    manager->m_Items.push_back(*news);
    news->setMessage(data->labelName, data->id, got);
}

/** Starts the item: got at once, waiting in its place, or coming out of its block. */
void PouchAction::onEntry(Item* item) {
    ItemStateId id;
    if (item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        id = ITEM_STATE_NO_TOUCH_GET_QUICK;
    } else {
        id = item->m_FromType == FROM_TYPE_STAY ? ITEM_STATE_WAIT : ITEM_STATE_ENTRY;
    }
    item->m_StateManager->change(id);
}

/** Starts the get: the quick one or the one with a reaction, by the item's event type. */
void PouchAction::startGet(Item* item) {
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

/** The pouch was full: a placed item goes back into the field, a dropped one starts to vanish. */
void PouchAction::onGetFailed(Item* item) {
    // The pouch was full: the item enters the field again and plays its own sound next time.
    item->m_ItemFlags |= ITEM_FLG_DISP_UI;
    item->m_GetEventName.assign("");
    bool noWait = (item->m_ItemFlags & ITEM_FLG_NO_GET_COUNTER_ZERO) != 0;
    if (noWait) {
        item->m_StatusFlags &= ~ITEM_STATUS_NO_TOUCH;
    } else {
        item->m_StatusFlags |= ITEM_STATUS_NO_TOUCH;
    }
    item->m_NoGetCounter = noWait ? 0 : NO_GET_FRAMES;
    if (item->m_Dispos == nullptr) {
        StartVanish(item);
    }
    item->m_MoveSpeed = 0.0f;
    onEntry(item);
}

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
