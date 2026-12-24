// An NPC's Exit state (wld::fld::npc::state::Exit).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Exit::Exit(const char* name, s32 id, s32 actionType) : NpcState(name, id), m_ActionType(actionType) {}

void Exit::postCollision(Npc* npc) {}

/** Marks the NPC as defeated, runs the script of its end and takes it from its parent. */
void Exit::enter(Npc* npc) {
    if (!npc->m_DeleteOnDefeat) {
        return;
    }
    if (!npc->m_Undead && !npc->m_IsChild) {
        npc->m_Dispos.setDefeat(true);
    }
    npc->m_StatusFlags |= chr::STATUS_EXIT | chr::STATUS_NO_TOUCH;
    npc->runAction(m_ActionType, ACTION_RUN_CTRL_DEFAULT);
    if (npc->m_Parent != nullptr) {
        npc->m_Parent->removeChild(npc);
    }
    npc->m_HitShape->m_Enabled = false;
    npc->setCheckToHitMap(false);
}

/** After the script the NPC is removed, or goes back to its event or to normal if it stays in the field. */
void Exit::update(Npc* npc) {
    if (npc->m_DeleteOnDefeat && npc->m_ActionScripts.isBusy()) {
        return;
    }
    NpcStateId next;
    if (!npc->m_DeleteOnDefeat || npc->m_Undead) {
        npc->m_StatusFlags &= ~(chr::STATUS_EXIT | chr::STATUS_NO_TOUCH);
        if (npc->m_PrevStateId == NPC_STATE_EVENT) {
            next = NPC_STATE_EVENT;
        } else {
            m_Locked = false;
            next = NPC_STATE_NORMAL;
        }
    } else {
        npc->m_ModelLoads.m_Model->m_Visible = false;
        next = NPC_STATE_ZOMBIE;
    }
    npc->changeState(next, false);
}

/** Ends the script of the state. */
void Exit::exit(Npc* npc) {
    npc->endAction(m_ActionType);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
