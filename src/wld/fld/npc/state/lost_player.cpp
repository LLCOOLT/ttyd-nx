// An NPC's LostPlayer state (wld::fld::npc::state::LostPlayer).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

LostPlayer::LostPlayer(const char* name, s32 id) : State(name, id) {}

void LostPlayer::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_Chasing = false;
    npc->m_FindManually = false;
    npc->resumeActionsIfHeld();
}

void LostPlayer::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_RETURN, false);
    npc->runAction(ACTION_TYPE_RETURN);
}

void LostPlayer::postCollision(Npc* npc) {
    u32 flags = npc->m_DrawFlags;
    if (flags & chr::DRAW_FLAG_DRAWN) {
        npc->m_FallSpeed = 0.0f;
    }
    if ((npc->m_ReactionFlags & flags) && npc->startReaction(flags, nullptr)) {
        as::Context* lost = npc->m_ActionScripts.m_Funcs[ACTION_TYPE_LOST].m_Context.get();
        if (lost != nullptr && lost->m_State == as::Context::STATE_RUNNING) {
            lost->m_PauseCount++;
        }
    }
}

void LostPlayer::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_LOST);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
