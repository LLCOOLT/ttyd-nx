// An NPC's Encount state (wld::fld::npc::state::Encount).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Encount::Encount(const char* name, s32 id) : NpcState(name, id) {}

void Encount::update(Npc* npc) {}

void Encount::postCollision(Npc* npc) {}

void Encount::exit(Npc* npc) {}

/** Runs the script for the start of a battle. */
void Encount::enter(Npc* npc) {
    npc->runAction(ACTION_TYPE_ENCOUNT, npc->m_ActionRunCtrl);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
