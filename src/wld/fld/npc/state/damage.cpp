// An NPC's Damage state (wld::fld::npc::state::Damage).

#include "as/variable.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Damage::Damage(const char* name, s32 id) : State(name, id) {}

void Damage::postCollision(Npc* npc) {}

void Damage::exit(Npc* npc) {}

void Damage::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    // Private work 3 holds what the NPC has left after the hit.
    npc->changeState(npc->m_Works[3]->getInt() < 1 ? NPC_STATE_EXIT : NPC_STATE_NORMAL, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
