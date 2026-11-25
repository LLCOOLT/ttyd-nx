// A field item's EntryWait state (wld::fld::item::state::EntryWait).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

EntryWait::EntryWait(const char* name, s32 id) : State(name, id) {}

void EntryWait::postCollision(Item* item) {}

void EntryWait::exit(Item* item) {}

void EntryWait::enter(Item* item) {
    item->hide();
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
