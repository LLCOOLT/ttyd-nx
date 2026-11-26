// The Main state of a battle item (wld::btl::item::state::Main).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Main::Main(const char* name, s32 id) : ItemState(name, id) {}

void Main::enter(Item* item) {}

void Main::update(Item* item) {}

void Main::postCollision(Item* item) {}

void Main::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
