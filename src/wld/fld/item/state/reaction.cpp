// A field item's Reaction state (wld::fld::item::state::Reaction).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Reaction::Reaction(const char* name, s32 id) : State(name, id) {}

void Reaction::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
