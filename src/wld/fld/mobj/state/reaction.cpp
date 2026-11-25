// A map object's Reaction state (wld::fld::mobj::state::Reaction).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Reaction::Reaction(const char* name, s32 id) : State(name, id) {}

void Reaction::postCollision(Mobj* mobj) {}

void Reaction::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
