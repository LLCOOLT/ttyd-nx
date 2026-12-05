// The Idle state of a battle unit's model (wld::btl::unit::state::Idle).

#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace unit {
namespace state {

Idle::Idle(const char* name, s32 id) : ModelState(name, id) {}

void Idle::enter(Model* model) {}

void Idle::update(Model* model) {}

void Idle::postCollision(Model* model) {}

void Idle::exit(Model* model) {}

Idle::~Idle() {}

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
