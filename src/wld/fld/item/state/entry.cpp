// A field item's Entry state (wld::fld::item::state::Entry).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Entry::Entry(const char* name, s32 id) : State(name, id) {}

void Entry::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
