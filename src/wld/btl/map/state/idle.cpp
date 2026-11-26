// The Idle state of the battle map (wld::btl::map::state::Idle).

#include "wld/btl/map/state.h"

namespace wld {
namespace btl {
namespace map {
namespace state {

Idle::Idle(const char* name, s32 id) : MapState(name, id) {}

void Idle::enter(Map* map) {}

void Idle::update(Map* map) {}

void Idle::postCollision(Map* map) {}

void Idle::exit(Map* map) {}

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
