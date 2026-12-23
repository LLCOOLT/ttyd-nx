// A field item's Wait state (wld::fld::item::state::Wait).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Wait::Wait(const char* name, s32 id) : State(name, id) {}

void Wait::postCollision(Item* item) {}

void Wait::exit(Item* item) {}

// 0x71005572ac
void Wait::enter(Item* item) {
    StartVanish(item);
    item->show();
    // An item that does not check for a fall stays where it lies.
    if (!item->m_CheckWaitFall) {
        if (item->m_GroundInfo->isResolved) {
            item->m_ItemFlags |= ITEM_FLAG_ON_GROUND;
        }
        item->m_StatusFlags |= chr::STATUS_NO_HIT_MAP;
    }
}

// 0x7100557374
void Wait::update(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    u32 hit = item->m_DrawFlags;
    u32 reaction = item->m_ReactionFlags;
    item->m_Vanish.update(item);
    // FAKE: branch weights: main lays the blocked return out as the fall-through and treats the
    // fall below as cold (Item::changeState tail-called, not inlined).
    if (__builtin_expect_with_probability((hit & reaction & ITEM_TOUCH_BLOCK_MASK) != 0, 1, 0.8)) {
        return;
    }
    if (IsTouchedByMarioUnblocked(item)) {
        if (CanGetNow(item)) {
            GetByTouch(item);
        }
    } else if (item->m_CheckWaitFall && __builtin_expect((item->m_DrawFlags & ITEM_HIT_FLOOR) == 0, 0)) {  // Kept (possibly original): branch hint.
        item->changeState(ITEM_STATE_FALL);
    }
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
