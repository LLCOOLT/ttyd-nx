// An NPC's Escaped state (wld::fld::npc::state::Escaped).

#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Escaped::Escaped(const char* name, s32 id) : NpcState(name, id) {}

void Escaped::postCollision(Npc* npc) {}

/** Runs the script for a battle Mario ran away from. */
void Escaped::enter(Npc* npc) {
    npc->m_StatusFlags |= chr::STATUS_NO_TOUCH;
    npc->runAction(ACTION_TYPE_ESCAPED, ACTION_RUN_CTRL_DEFAULT);
}

/** After the script the NPC is removed if it is set to, else it goes back to its event or to normal. */
void Escaped::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    NpcStateId next;
    if (npc->m_DeleteOnEscaped && g_Manager->m_DeleteEscaped) {
        npc->m_ModelLoads.m_Model->m_Visible = false;
        next = NPC_STATE_ZOMBIE;
    } else {
        npc->m_StatusFlags &= ~(chr::STATUS_NO_TOUCH | chr::STATUS_EXIT);
        if (npc->m_PrevStateId == NPC_STATE_EVENT) {
            next = NPC_STATE_EVENT;
        } else {
            next = NPC_STATE_NORMAL;
            m_Locked = false;
        }
    }
    npc->changeState(next, false);
}

/** Ends the escape script. */
void Escaped::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_ESCAPED);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
