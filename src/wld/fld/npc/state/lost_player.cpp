// An NPC's LostPlayer state (wld::fld::npc::state::LostPlayer).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

LostPlayer::LostPlayer(const char* name, s32 id) : NpcState(name, id) {}

/** The enemy has lost Mario and stops the chase. */
void LostPlayer::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_Chasing = false;
    npc->m_FindManually = false;
    npc->resumeActionsIfHeld();
}

/** Once the lost script is over, the enemy goes back to its place. */
void LostPlayer::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_RETURN, false);
    npc->runAction(ACTION_TYPE_RETURN);
}

/** Stops falling on the floor; a hit is taken and the lost script waits. */
void LostPlayer::postCollision(Npc* npc) {
    u32 flags = npc->m_HitPlaceFlags;
    if (flags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
    }
    if ((npc->m_ReactionFlags & flags) && npc->access(flags, nullptr)) {
        as::Context* lost = npc->m_ActionScripts.m_Funcs[ACTION_TYPE_LOST].m_Context.get();
        if (lost != nullptr && lost->m_State == as::Context::STATE_RUNNING) {
            lost->m_PauseCount++;
        }
    }
}

/** Ends the lost script. */
void LostPlayer::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_LOST);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
