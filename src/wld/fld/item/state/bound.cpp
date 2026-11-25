// A field item's Bound state (wld::fld::item::state::Bound).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Bound::Bound(const char* name, s32 id) : State(name, id) {}

void Bound::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
