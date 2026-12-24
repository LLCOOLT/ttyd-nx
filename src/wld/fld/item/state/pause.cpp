// A field item's Pause state (wld::fld::item::state::Pause).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Pause::Pause(const char* name, s32 id) : ItemState(name, id) {}

void Pause::enter(Item* item) {}

void Pause::update(Item* item) {}

void Pause::postCollision(Item* item) {}

void Pause::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
