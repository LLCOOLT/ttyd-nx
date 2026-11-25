// A field item's Wait state (wld::fld::item::state::Wait).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Wait::Wait(const char* name, s32 id) : State(name, id) {}

void Wait::postCollision(Item* item) {}

void Wait::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
