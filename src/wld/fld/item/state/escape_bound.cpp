// A field item's EscapeBound state (wld::fld::item::state::EscapeBound).

#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

EscapeBound::EscapeBound(const char* name, s32 id) : ItemState(name, id) {}

void EscapeBound::exit(Item* item) {}

/** The item bounces away and starts to vanish. */
void EscapeBound::enter(Item* item) {
    StartVanish(item);
    item->show();
    f32 speed = item->m_Jump.params[0];
    item->setEscapeJump();
    if (-speed < item->m_Jump.params[0] * 0.5f && !item->m_Jump.started) {
        f32 next = item->m_Jump.params[0] + item->m_Jump.data->boundAdd;
        item->m_Jump.started = true;
        if (next < 0.0f) {
            next = 0.0f;
        }
        item->m_Jump.params[0] = next;
    }
    item->m_FallStartY = item->m_Position.get_y();
    item->m_StatusFlags = (item->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | chr::STATUS_FALL;
}

/** The item flies on; one that falls more than 10000 is removed. */
void EscapeBound::update(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    item->moveEscapeBound();
    f32 y = item->m_Position.get_y();
    f32 startY = item->m_FallStartY;
    if (startY - y > 10000.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

/** The item blinks and vanishes in time, bounces on the floor, turns away from Mario at a wall, and can be got. */
void EscapeBound::postCollision(Item* item) {
    if (IsSystemStopped(item)) {
        return;
    }
    item->m_Vanish.update(item);
    if ((item->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0) {
        PlayBoundSE(item);
        item->setEscapeJump();
    }
    if ((item->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONWALL) != 0) {
        item->setDirAwayFromPlayer();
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
