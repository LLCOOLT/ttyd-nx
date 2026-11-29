// A field item's Fall state (wld::fld::item::state::Fall).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

#include "sys/system.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Time(0.0f) {}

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

void Fall::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

// 0x71005565d0
void Fall::enter(Item* item) {
    item->show();
    item->setBoundJump();
    const f32* params = item->m_JumpData->fallParams;
    item->m_JumpFrame = 0;
    item->m_FallStartY = item->m_Position.get_y();
    item->m_JumpParams[0] = params[0];
    item->m_JumpParams[1] = params[1];
    item->m_JumpParams[2] = params[2];
    item->m_JumpParams[3] = params[3];
    item->m_Culled = true;
    item->setCheckMapWaterSurface(true);
    item->m_StatusFlags = (item->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | chr::STATUS_FALL;
    m_Time = 0.0f;
}

// 0x71005566d0
void Fall::postCollision(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    m_Time += item->m_Owner->m_Clock->m_Frames;
    if (CheckWaterFall(item)) {
        return;
    }
    if ((item->m_DrawFlags & ITEM_HIT_FLOOR) != 0) {
        // A short fall lands at once; a longer one bounds.
        ItemStateId next;
        if (m_Time <= 2.0f) {
            next = ITEM_STATE_WAIT;
        } else {
            PlayBoundSE(item);
            next = ITEM_STATE_BOUND;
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
