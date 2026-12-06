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

// 0x7100555174
bool KeyItemAction::isGettable(const ItemData* data, s32* unused) {
    return true;
}

// 0x710055517c
bool KeyItemAction::canGet(const ItemData* data, Item* item) {
    SetCollected(as::string(data->id));
    pouch::g_PouchData->getItem(data->id);
    if (item != nullptr && item->m_GetEventName.empty()) {
        item->runGetEvent("item_get_event", false);
    }
    return true;
}

// 0x7100555218
bool KeyItemAction::isHeld(const ItemData* data) {
    return pouch::g_PouchData->checkItem(data->model) != 0;
}

// 0x7100555244
void KeyItemAction::onEntry(Item* item) {
    ItemStateId id;
    if (item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        id = ITEM_STATE_NO_TOUCH_GET_QUICK;
    } else {
        id = item->m_EntryKind == 1 ? ITEM_STATE_WAIT : ITEM_STATE_ENTRY;
    }
    item->m_StateManager->change(id);
}

// 0x71005552f0
void KeyItemAction::startGet(Item* item) {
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

// 0x710055538c
void KeyItemAction::onGetFailed(Item* item) {}

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
