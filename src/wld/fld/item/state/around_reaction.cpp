// A field item's AroundReaction state (wld::fld::item::state::AroundReaction).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

AroundReaction::AroundReaction(const char* name, s32 id) : ItemState(name, id) {}

void AroundReaction::enter(Item* item) {}

void AroundReaction::update(Item* item) {}

void AroundReaction::postCollision(Item* item) {}

void AroundReaction::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
