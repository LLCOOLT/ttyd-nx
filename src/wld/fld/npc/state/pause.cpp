// An NPC's Pause state (wld::fld::npc::state::Pause).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Pause::Pause(const char* name, s32 id) : NpcState(name, id) {}

void Pause::update(Npc* npc) {}

void Pause::postCollision(Npc* npc) {}

void Pause::enter(Npc* npc) {
    npc->pauseMainAction();
}

void Pause::exit(Npc* npc) {
    npc->resumeMainAction();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
