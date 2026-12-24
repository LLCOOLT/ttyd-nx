// An NPC's DisposPrepare state (wld::fld::npc::state::DisposPrepare).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

DisposPrepare::DisposPrepare(const char* name, s32 id) : NpcState(name, id) {}

void DisposPrepare::enter(Npc* npc) {}

void DisposPrepare::exit(Npc* npc) {}

/** Runs the init script and waits for it in the next state. */
void DisposPrepare::update(Npc* npc) {
    npc->runAction(ACTION_TYPE_INIT, npc->m_ActionRunCtrl);
    npc->m_InitActionRun = true;
    npc->changeState(NPC_STATE_PREPARE, true);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
