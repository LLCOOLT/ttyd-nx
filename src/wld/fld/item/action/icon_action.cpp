// The type of the field items used at once (wld::fld::item::action::IconAction).

#include <string>

#include "wld/fld/handles.h"
#include "wld/fld/item/action.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace action {

// 0x7100554e6c
bool IconAction::isGettable(const ItemData* data, s32* unused) {
    return true;
}

// 0x7100554e74
bool IconAction::canGet(const ItemData* data, Item* item) {
    if (item != nullptr) {
        UseItem(ItemHandle(item), std::string(data->id));
        item->runGetFuncForMobj();
    }
    return item != nullptr;
}

// 0x7100554ff0
void IconAction::onEntry(Item* item) {
    ItemStateId id;
    if (item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        id = ITEM_STATE_NO_TOUCH_GET_QUICK;
    } else {
        id = item->m_EntryKind == 1 ? ITEM_STATE_WAIT : ITEM_STATE_ENTRY;
    }
    item->m_StateManager->change(id);
}

// 0x710055509c
void IconAction::startGet(Item* item) {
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

// 0x7100555138
void IconAction::onGetFailed(Item* item) {}

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
