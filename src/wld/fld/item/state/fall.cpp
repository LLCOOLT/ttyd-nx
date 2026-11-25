// A field item's Fall state (wld::fld::item::state::Fall).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Time(0.0f) {}

void Fall::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
