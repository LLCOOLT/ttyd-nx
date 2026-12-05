// A battle map object's Idle state (wld::btl::mobj::state::Idle).

#include "wld/btl/mobj/state.h"

namespace wld {
namespace btl {
namespace mobj {
namespace state {

Idle::Idle(const char* name, s32 id) : MobjState(name, id) {}

void Idle::enter(Mobj* mobj) {}

void Idle::update(Mobj* mobj) {}

void Idle::postCollision(Mobj* mobj) {}

void Idle::exit(Mobj* mobj) {}

Idle::~Idle() {}


}  // namespace state
}  // namespace mobj
}  // namespace btl
}  // namespace wld
