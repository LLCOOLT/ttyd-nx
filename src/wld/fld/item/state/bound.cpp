// A field item's Bound state (wld::fld::item::state::Bound).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

#include "sys/system.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Bound::Bound(const char* name, s32 id) : State(name, id) {}

void Bound::update(Item* item) {
    if ((sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0) {
        return;
    }
    item->moveForward();
    f32 y = item->m_Position.get_y();
    if (item->m_FallStartY - y > 10000.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

void Bound::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

// 0x7100555824
void Bound::enter(Item* item) {
    f32 speed = item->m_Jump.params[0];
    item->setBoundJump();
    // Once the bound has slowed to half the speed it came with, it gets the jump's extra push.
    if (-speed < item->m_Jump.params[0] * 0.5f && !item->m_Jump.started) {
        f32 next = item->m_Jump.params[0] + item->m_Jump.data->boundAdd;
        item->m_Jump.started = true;
        if (next < 0.0f) {
            next = 0.0f;
        }
        item->m_Jump.params[0] = next;
    }
    item->m_FallStartY = item->m_Position.get_y();
    item->setCheckMapWaterSurface(true);
}

// 0x710055591c
void Bound::postCollision(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    if (CheckWaterFall(item)) {
        return;
    }
    if ((item->m_DrawFlags & ITEM_HIT_FLOOR) != 0) {
        PlayBoundSE(item);
        item->m_MoveSpeed = 0.0f;
        item->m_StateManager->change(ITEM_STATE_WAIT);
    }
    CheckCeiling(item);
    if (IsTouchedByMario(item) && CanGetNow(item)) {
        GetByTouch(item);
    }
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
