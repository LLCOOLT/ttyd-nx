// An NPC's ExitByDashAttack state (wld::fld::npc::state::ExitByDashAttack).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ExitByDashAttack::ExitByDashAttack(const char* name, s32 id)
    : Exit(name, id, ACTION_TYPE_EXIT_BY_DASH_ATTACK) {}

void ExitByDashAttack::postCollision(Npc* npc) {}

void ExitByDashAttack::exit(Npc* npc) {}

/** A dash defeated the NPC: it can no longer be hit and runs its script. */
void ExitByDashAttack::enter(Npc* npc) {
    npc->m_HitShape->m_Enabled = false;
    npc->setCheckToHitMap(false);
    npc->m_StatusFlags |= chr::STATUS_NO_TOUCH;
    npc->m_Dispos.setDefeat(true);
    npc->runAction(ACTION_TYPE_EXIT_BY_DASH_ATTACK, ACTION_RUN_CTRL_DEFAULT);
}

/** After the script the NPC is removed, or goes back to normal if it can't be defeated. */
void ExitByDashAttack::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    NpcStateId next;
    if (npc->m_Undead) {
        npc->m_StatusFlags &= ~(chr::STATUS_EXIT | chr::STATUS_NO_TOUCH);
        m_Locked = false;
        next = NPC_STATE_NORMAL;
    } else {
        npc->m_ModelLoads.m_Model->m_Visible = false;
        next = NPC_STATE_ZOMBIE;
    }
    npc->changeState(next, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
