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

// 0x71005553b8
bool PouchAction::isGettable(const ItemData* data, s32* unused) {
    return pouch::g_PouchData->canGetItem(data->id);
}

// 0x71005553cc
bool PouchAction::canGet(const ItemData* data, Item* item) {
    bool got = pouch::g_PouchData->getItem(data->id);
    SetCollected(as::string(data->id));
    if (item != nullptr) {
        // The notice plays the sound instead of the item.
        item->m_ItemFlags &= ~ITEM_FLAG_GET_SE;
        if (item->m_GetEventName.empty()) {
            item->runGetEvent("item_get_event", false);
        }
    }
    return got;
}

// 0x7100555480
bool PouchAction::isHeld(const ItemData* data) {
    return pouch::g_PouchData->checkItem(data->id) != 0;
}

// 0x71005556e0
void PouchAction::playGetSE(const ItemData* data, bool got, s32 arg2, s32 arg3) {
    if (data->kind == ITEM_KIND_USE_NORMAL) {
        return;
    }
    ui::hud::Manager* manager = ui::g_Manager;
    ui::hud::NotificationNews* news = new ui::hud::NotificationNews(manager);
    manager->m_Items.push_back(*news);
    news->setMessage(data->labelName, data->id, got);
}

// 0x71005554ac
void PouchAction::onEntry(Item* item) {
    ItemStateId id;
    if (item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        id = ITEM_STATE_NO_TOUCH_GET_QUICK;
    } else {
        id = item->m_EntryKind == 1 ? ITEM_STATE_WAIT : ITEM_STATE_ENTRY;
    }
    item->m_StateManager->change(id);
}

// 0x7100555558
void PouchAction::startGet(Item* item) {
    ItemStateId id;
    if (item->m_GetEventType == 0) {
        id = ITEM_STATE_GET_QUICK;
    } else if (item->m_GetEventType == 1) {
        id = ITEM_STATE_REACTION;
    } else {
        return;
    }
    item->m_StateManager->change(id);
}

// 0x71005555f4
void PouchAction::onGetFailed(Item* item) {
    // The pouch was full: the item enters the field again and plays its own sound next time.
    item->m_ItemFlags |= ITEM_FLAG_GET_SE;
    item->m_GetEventName.assign("");
    bool noWait = (item->m_ItemFlags & ITEM_FLAG_NO_GET_WAIT) != 0;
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
