// A field item's Rise state (wld::fld::item::state::Rise).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Rise::Rise(const char* name, s32 id) : ItemState(name, id) {}

void Rise::enter(Item* item) {}

void Rise::update(Item* item) {}

void Rise::postCollision(Item* item) {}

void Rise::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
