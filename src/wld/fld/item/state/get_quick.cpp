// A field item's GetQuick state (wld::fld::item::state::GetQuick).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

GetQuick::GetQuick(const char* name, s32 id) : State(name, id) {}

void GetQuick::postCollision(Item* item) {}

void GetQuick::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
