// An NPC's FindPlayer state (wld::fld::npc::state::FindPlayer).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

FindPlayer::FindPlayer(const char* name, s32 id) : State(name, id) {}

void FindPlayer::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_FoundReturn = true;
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
    npc->resumeActionsIfHeld();
    npc->m_ChaseEnded = false;
    npc->m_Chasing = true;
    npc->m_ChaseWaitFrames = 30;
}

void FindPlayer::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_RETURN, false);
    npc->runAction(ACTION_TYPE_RETURN);
}

void FindPlayer::exit(Npc* npc) {
    npc->m_FindManually = false;
    npc->m_TraceRecord = false;
    npc->endAction(ACTION_TYPE_FIND);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
