// A field item's Zombie state (wld::fld::item::state::Zombie).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Zombie::Zombie(const char* name, s32 id) : State(name, id) {}

void Zombie::enter(Item* item) {}

void Zombie::postCollision(Item* item) {}

void Zombie::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
