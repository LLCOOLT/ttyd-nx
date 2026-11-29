// An NPC's Return state (wld::fld::npc::state::Return).

#include "wld/fld/npc/state.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Return::Return(const char* name, s32 id) : State(name, id) {}

void Return::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_ForceReturn = false;
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
    npc->m_ChaseWaitFrames = 0;
}

void Return::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_NORMAL, false);
}

void Return::exit(Npc* npc) {
    npc->m_ForceReturn = false;
    npc->endAction(ACTION_TYPE_RETURN);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

// 0x7100547f24
void Return::postCollision(Npc* npc) {
    if (npc->m_DrawFlags & 0x80) {
        npc->m_FallSpeed = 0.0f;
    }
    player::Player* mario = player::GetMario();
    u32 drawFlags = npc->m_DrawFlags;
    if ((npc->m_ReactionFlags & drawFlags) != 0 && npc->startReaction(drawFlags, nullptr)) {
        return;
    }
    if (IsBlocked(npc, mario)) {
        npc->pushActionPrev();
        npc->changeState(NPC_STATE_BLOCK, false);
        return;
    }
    if (npc->m_IsEnemy && mario->isEnableEncount() && IsFindPlayer(npc, mario)) {
        npc->changeState(NPC_STATE_FIND_PLAYER, false);
        npc->runAction(ACTION_TYPE_FIND, npc->m_ActionStopMode);
        return;
    }
    // TODO: about 0.5 KB: counts m_ChaseWaitFrames down while the NPC walks back to its
    // dispos position, then goes back to Normal (running ACTION_TYPE_MAIN) once it is there.
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
