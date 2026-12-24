// A field item's Fall state (wld::fld::item::state::Fall).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

#include "sys/system.h"

#include <cstring>

namespace wld {
namespace fld {
namespace item {
namespace state {

Fall::Fall(const char* name, s32 id) : ItemState(name, id), m_Time(0.0f) {}

/** The item falls on; one that falls more than 10000 is removed. */
void Fall::update(Item* item) {
    if ((sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0) {
        return;
    }
    item->moveForward();
    f32 y = item->m_Position.get_y();
    if (item->m_FallStartY - y > 10000.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

/** The item no longer looks for water. */
void Fall::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

/** Shows the item and lets it fall, looking for water. */
void Fall::enter(Item* item) {
    item->show();
    item->setBoundJump();
    const chr::JumpData* data = item->m_Jump.data;
    std::memcpy(item->m_Jump.params, data->fallParams, sizeof(item->m_Jump.params));
    item->m_Jump.step = 0;
    item->m_FallStartY = item->m_Position.get_y();
    item->m_Jump.falling = true;
    item->setCheckMapWaterSurface(true);
    item->m_StatusFlags = (item->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | chr::STATUS_FALL;
    m_Time = 0.0f;
}

/** In water the item sinks, on the floor it rests or bounces. An item that is to be taken in the fall is taken. */
void Fall::postCollision(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    m_Time += item->m_Owner->m_Clock->m_Frames;
    if (CheckWaterFall(item)) {
        return;
    }
    if ((item->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0) {
        // A short fall lands at once; a longer one bounds.
        ItemStateId next;
        if (m_Time > 2.0f) {
            PlayBoundSE(item);
            next = ITEM_STATE_BOUND;
        } else {
            next = ITEM_STATE_WAIT;
        }
        item->m_StateManager->change(next);
    }
    CheckCeiling(item);
    if (item->m_GetItem) {
        item->getItem(true, true);
    }
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
