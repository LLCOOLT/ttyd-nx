// An NPC's Exit state (wld::fld::npc::state::Exit).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Exit::Exit(const char* name, s32 id, s32 actionType) : State(name, id), m_ActionType(actionType) {}

void Exit::postCollision(Npc* npc) {}

void Exit::enter(Npc* npc) {
    if (!npc->m_DeleteOnDefeat) {
        return;
    }
    if (!npc->m_Undead && !npc->m_IsChild) {
        npc->m_StateManager.setDefeat(true);
    }
    npc->m_StatusFlags |= NPC_STATUS_DRAW | NPC_STATUS_ESCAPED;
    npc->runAction(m_ActionType, ACTION_STOP_DEFAULT);
    if (npc->m_Parent != nullptr) {
        npc->m_Parent->removeChild(npc);
    }
    npc->m_HitShape->m_Enabled = false;
    npc->setCheckToHitMap(false);
}

void Exit::update(Npc* npc) {
    if (npc->m_DeleteOnDefeat && npc->m_ActionScripts.isBusy()) {
        return;
    }
    NpcStateId next;
    if (!npc->m_DeleteOnDefeat || npc->m_Undead) {
        npc->m_StatusFlags &= ~(NPC_STATUS_DRAW | NPC_STATUS_ESCAPED);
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

void Exit::exit(Npc* npc) {
    npc->endAction(m_ActionType);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
