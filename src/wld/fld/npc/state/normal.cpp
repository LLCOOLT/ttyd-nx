// An NPC's Normal state (wld::fld::npc::state::Normal).

#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Normal::Normal(const char* name, s32 id) : State(name, id) {}

void Normal::enter(Npc* npc) {
    npc->m_ExitReason = 0;
    if (!npc->keepMainAction() && npc->m_StateReady) {
        npc->m_ActionType = ACTION_TYPE_MAIN;
        npc->m_ActionScripts.run(ACTION_TYPE_MAIN, npc->m_ActionStopMode);
    }
    npc->m_FallSpeed = 0.0f;
    npc->m_FoundReturn = false;
    npc->m_ChaseWaitFrames = 0;
}

void Normal::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_UrouroMoving) {
        player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            npc->m_FootstepSEVolume = mario->m_StopWait->isStop() ? snd::SND_VOLUME_UROURO_FOOTSTEP : 1.0f;
        }
    }
}

void Normal::exit(Npc* npc) {
    npc->m_UrouroMoving = false;
    npc->m_FootstepSEVolume = 1.0f;
}

// 0x7100546d30
void Normal::postCollision(Npc* npc) {
    if (npc->m_DrawFlags & 0x80) {
        npc->m_FallSpeed = 0.0f;
    }
    player::Player* mario = player::GetMario();
    u32 drawFlags = npc->m_DrawFlags;
    if ((npc->m_ReactionFlags & drawFlags) != 0) {
        bool react = npc->m_IsEnemy ? mario->isEnableEncount() : mario->canAct();
        if (react) {
            if (npc->m_PrevAnime.empty()) {
                npc->pushActionPrev();
            }
            if (npc->startReaction(drawFlags, nullptr)) {
                return;
            }
        }
    } else if (npc->m_Access != nullptr && (npc->m_Access->flags_c & 0xff) != 0 &&
               (npc->m_Access->flags_c >> 8) != 0 && npc->m_Access->balloonSubType == 2) {
        if (npc->m_PrevAnime.empty()) {
            npc->pushActionPrev();
        }
        npc->m_Access->update();
        npc->changeState(NPC_STATE_TALKABLE, false);
        return;
    } else if (!npc->m_RangeAction) {
        if (IsBlocked(npc, mario)) {
            npc->pushActionPrev();
            npc->changeState(NPC_STATE_BLOCK, false);
            return;
        }
    } else if (IsAccessedByPlayer(npc, mario)) {
        if (npc->m_PrevAnime.empty()) {
            npc->pushActionPrev();
        }
        npc->changeState(NPC_STATE_RANGE_ACTION, false);
        return;
    }
    // TODO: about 0.6 KB. On the ground and not locked, with the main action not paused or
    // waiting, and (for an enemy) the field's encounter flags clear and a prowl route set
    // (0x1110): an enemy that IsFindPlayer finds the player goes to FindPlayer (running
    // ACTION_TYPE_FIND); otherwise the prowl/trace move of the main action is updated.
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
