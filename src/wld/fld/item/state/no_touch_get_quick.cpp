// A field item's NoTouchGetQuick state (wld::fld::item::state::NoTouchGetQuick).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

NoTouchGetQuick::NoTouchGetQuick(const char* name, s32 id) : State(name, id) {}

void NoTouchGetQuick::postCollision(Item* item) {}

void NoTouchGetQuick::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
