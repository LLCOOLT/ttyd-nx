// A map object's Pause state (wld::fld::mobj::state::Pause).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Pause::Pause(const char* name, s32 id) : MobjState(name, id) {}

void Pause::enter(Mobj* mobj) {}

void Pause::update(Mobj* mobj) {}

void Pause::postCollision(Mobj* mobj) {}

void Pause::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
