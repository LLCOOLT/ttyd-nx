// A field item's WaterFall state (wld::fld::item::state::WaterFall).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

WaterFall::WaterFall(const char* name, s32 id) : State(name, id), m_StartY(0.0f) {}

void WaterFall::postCollision(Item* item) {}

void WaterFall::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
