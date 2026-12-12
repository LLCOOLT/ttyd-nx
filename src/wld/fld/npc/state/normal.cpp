// An NPC's Normal state (wld::fld::npc::state::Normal).

#include "as/context.h"
#include "snd/snd.h"
#include "sys/system.h"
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
        npc->m_ActionWork.m_ActionType = ACTION_TYPE_MAIN;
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
// What Npc::pushActionPrev keeps, for callers that tested m_PrevAnime themselves.
static inline void SavePrevAction(Npc* npc) {
    npc->m_PrevAnime = npc->m_ModelLoads.m_AnimeNames[0].c_str();
    npc->m_PrevMotion = npc->getMotionName();
    npc->m_PrevDir = npc->m_Dir;
}

void Normal::postCollision(Npc* npc) {
    if (npc->m_DrawFlags & 0x80) {
        npc->m_FallSpeed = 0.0f;
    }
    if (fld::g_Manager->m_StateManager->m_Current->m_Id != STATE_FIELD_MAIN) {
        return;
    }
    player::Player* mario = player::GetMario();
    u32 drawFlags = npc->m_DrawFlags;
    u32 marioFlags = mario->m_StatusFlags;
    // The state a touch, a talk offer, a block or a range action moves the NPC to.
    NpcStateId next;
    if ((npc->m_ReactionFlags & drawFlags) != 0) {
        bool react = npc->m_IsEnemy ? mario->isEnableEncount() : mario->canAct();
        if (react) {
            if (npc->m_PrevAnime.empty()) {
                SavePrevAction(npc);
            }
            if (npc->access(drawFlags, nullptr)) {
                return;
            }
        }
        goto idle;
    } else if (npc->m_Access != nullptr && npc->m_Access->offered &&
               npc->m_Access->offeredSeen && npc->m_Access->balloonSubType == 2) {
        if (npc->m_PrevAnime.empty()) {
            SavePrevAction(npc);
        }
        npc->m_Access->update(mario);
        next = NPC_STATE_TALKABLE;
    } else if (!npc->m_RangeAction) {
        if (!IsBlocked(npc, mario)) {
            goto idle;
        }
        npc->pushActionPrev();
        next = NPC_STATE_BLOCK;
    } else {
        if (!IsAccessedByPlayer(npc, mario)) {
            goto idle;
        }
        if (npc->m_PrevAnime.empty()) {
            SavePrevAction(npc);
        }
        next = NPC_STATE_RANGE_ACTION;
    }
    npc->changeState(next, false);
    return;

idle:
    if (npc->m_FallSpeed != 0.0f || npc->m_StateLocked) {
        return;
    }
    as::Context* ctx = npc->m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (ctx != nullptr && ctx->m_State == as::Context::STATE_RUNNING) {
        if (ctx->m_PauseCount != 0 || (ctx->m_FrameRunCtrl & ctx->m_RunCtrl) != 0 ||
            (ctx->m_HeldRunCtrl & ctx->m_RunCtrl) != 0 || (ctx->m_Flags & 0xf) != 0) {
            return;
        }
    }
    if (npc->m_IsEnemy && sys::GetActiveSystemFlags() != 0) {
        return;
    }
    if (npc->m_Prowl == nullptr) {
        return;
    }
    if (npc->m_ReturnEnabled &&
        (npc->m_ForceReturn || (npc->m_IsEnemy && (marioFlags & 0x40) != 0))) {
        npc->changeState(NPC_STATE_RETURN, false);
        npc->runAction(ACTION_TYPE_RETURN, npc->m_ActionStopMode);
        return;
    }
    if (IsFindPlayer(npc, mario)) {
        npc->m_ChaseWaitFrames = npc->m_ChaseWaitFrames > 0 ? npc->m_ChaseWaitFrames - 1 : 0;
        if (npc->m_ChaseWaitFrames <= 0) {
            npc->changeState(NPC_STATE_FIND_PLAYER, false);
            npc->runAction(ACTION_TYPE_FIND, npc->m_ActionStopMode);
        }
    } else {
        npc->m_ChaseWaitFrames = 0;
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
