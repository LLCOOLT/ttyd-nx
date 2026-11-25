// A field item's GetAction state (wld::fld::item::state::GetAction).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

GetAction::GetAction(const char* name, s32 id) : State(name, id) {}

void GetAction::enter(Item* item) {}

void GetAction::update(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
