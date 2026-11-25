// An NPC's Prepare state (wld::fld::npc::state::Prepare).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Prepare::Prepare(const char* name, s32 id) : State(name, id) {}

void Prepare::enter(Npc* npc) {}

void Prepare::postCollision(Npc* npc) {}

void Prepare::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
