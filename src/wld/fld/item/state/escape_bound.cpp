// A field item's EscapeBound state (wld::fld::item::state::EscapeBound).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

EscapeBound::EscapeBound(const char* name, s32 id) : State(name, id) {}

void EscapeBound::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
