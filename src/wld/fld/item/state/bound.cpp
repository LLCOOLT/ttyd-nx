// A field item's Bound state (wld::fld::item::state::Bound).

#include "wld/fld/item/state.h"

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

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
