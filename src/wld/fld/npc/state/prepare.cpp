// An NPC's Prepare state (wld::fld::npc::state::Prepare).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Prepare::Prepare(const char* name, s32 id) : NpcState(name, id) {}

void Prepare::enter(Npc* npc) {}

void Prepare::postCollision(Npc* npc) {}

void Prepare::exit(Npc* npc) {}

/** Once the init script is over, picks the state the NPC starts in: gone, waiting for its entry, or normal. */
void Prepare::update(Npc* npc) {
    // The init action still runs (isBusy for the first action alone).
    chr::ScriptFunc* init = &npc->m_ActionScripts.m_Funcs[ACTION_TYPE_INIT];
    if (init->m_Started) {
        as::Context* context = init->m_Context.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            return;
        }
    }
    if (npc->m_ActionScripts.m_Last == init) {
        return;
    }
    npc->m_StateReady = true;
    NpcStateId next;
    if (npc->m_Dispos.isDefeated()) {
        next = NPC_STATE_DEAD;
    } else {
        next = npc->isPreEntry() ? NPC_STATE_ENTRY_WAIT : NPC_STATE_NORMAL;
    }
    npc->changeState(next, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
