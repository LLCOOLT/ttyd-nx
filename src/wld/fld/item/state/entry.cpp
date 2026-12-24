// A field item's Entry state (wld::fld::item::state::Entry).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

#include "sys/system.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Entry::Entry(const char* name, s32 id) : ItemState(name, id) {}

/** The item appears and jumps out of its block. */
void Entry::enter(Item* item) {
    item->show();
    item->m_EntryStarted = true;
    item->m_EntryStopped = true;
    item->setEntryJump();
    item->setCheckMapWaterSurface(true);
}

/** The item flies on; one that falls more than 10000 is removed. */
void Entry::update(Item* item) {
    if ((sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0 || item->m_EntryStopped) {
        return;
    }
    item->moveForward();
    f32 y = item->m_Position.get_y();
    if (item->m_FallStartY - y > 10000.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

/** The item no longer looks for water. */
void Entry::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

/** The item can be got as soon as Mario touches it. In water it sinks, on the floor it starts to bounce. */
void Entry::postCollision(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    if (IsTouchedByMario(item)) {
        if (CanGetNow(item)) {
            GetByTouch(item);
        }
        return;
    }
    if (!item->m_EntryStopped) {
        if (CheckWaterFall(item)) {
            return;
        }
        if ((item->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0) {
            PlayBoundSE(item);
            item->m_StateManager->change(ITEM_STATE_BOUND);
        }
    }
    CheckCeiling(item);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
