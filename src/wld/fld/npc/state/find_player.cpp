// An NPC's FindPlayer state (wld::fld::npc::state::FindPlayer).

#include "wld/fld/npc/state.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/manager.h"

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

// 0x7100546458
void FindPlayer::postCollision(Npc* npc) {
    if (npc->m_DrawFlags & 0x80) {
        npc->m_FallSpeed = 0.0f;
    }
    player::Player* mario = player::GetMario();
    u32 drawFlags = npc->m_DrawFlags;
    if ((npc->m_ReactionFlags & drawFlags) != 0 && npc->startReaction(drawFlags, nullptr)) {
        // TODO: pauses the reaction's context (m_ActionScripts.m_Funcs[ACTION_TYPE_LOST]).
        return;
    }
    if (npc->m_StateLocked) {
        npc->m_ChaseWaitFrames = npc->m_ChaseWaitFrames - 1 < 0 ? 0 : npc->m_ChaseWaitFrames - 1;
    }
    // TODO: the busy test of the running actions (paused, waiting or flagged contexts) and of the
    // prowl route (0x1110) is not followed here.
    if (IsInsideArea(npc->m_TraceArea, npc)) {
        if (mario->isEnableEncount()) {
            if (!IsLostPlayer(npc, mario)) {
                npc->m_ChaseWaitFrames = 30;
            } else {
                s32 frames = npc->m_ChaseWaitFrames - 1;
                npc->m_ChaseWaitFrames = frames < 0 ? 0 : frames;
                if (npc->m_ChaseWaitFrames < 1) {
                    npc->changeState(NPC_STATE_LOST_PLAYER, false);
                    npc->runAction(ACTION_TYPE_LOST, npc->m_ActionStopMode);
                }
            }
        } else {
            npc->changeState(NPC_STATE_RETURN, false);
            npc->runAction(ACTION_TYPE_RETURN, npc->m_ActionStopMode);
        }
        npc->m_ChaseEnded = true;
    } else {
        npc->changeState(NPC_STATE_RETURN, false);
        npc->runAction(ACTION_TYPE_RETURN, npc->m_ActionStopMode);
    }
    // TODO: plays the "Grass" footstep effect of the field's effect set at the NPC's position
    // (0x710037a13c) when the effect set has one.
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
