// A field item's OutSideControl state (wld::fld::item::state::OutSideControl).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

OutSideControl::OutSideControl(const char* name, s32 id) : ItemState(name, id) {}

void OutSideControl::enter(Item* item) {}

void OutSideControl::update(Item* item) {}

void OutSideControl::postCollision(Item* item) {}

void OutSideControl::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
