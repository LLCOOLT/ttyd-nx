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
    // A talk offer, a block or a range action changes the state and then still goes through the
    // idle checks below (main jumps from the inlined changeState into them). Each path keeps the
    // previous action with Npc::pushActionPrev; the back end inlines it except under the block,
    // which reads as a cold call site because IsTalkOffered is still a call (a plain 50% branch)
    // when the inliner weighs it. The range test comes before the block test so that the block
    // path, not the range one, ends right before the state change: otherwise the range path's
    // `next = RANGE_ACTION` falls through into it and is tail-merged with its other copy.
    if ((npc->m_ReactionFlags & drawFlags) != 0) {
        bool react = npc->m_IsEnemy ? mario->isEnableEncount() : mario->canAct();
        if (react) {
            npc->pushActionPrev();
            if (npc->access(drawFlags, nullptr)) {
                return;
            }
        }
    } else if (IsTalkOffered(npc)) {
        npc->pushActionPrev();
        if (npc->m_Access != nullptr) {
            npc->m_Access->update(mario);
        }
        npc->changeState(NPC_STATE_TALKABLE, false);
    } else if (npc->m_RangeAction) {
        if (IsAccessedByPlayer(npc, mario)) {
            npc->pushActionPrev();
            npc->changeState(NPC_STATE_RANGE_ACTION, false);
        }
    } else if (IsBlocked(npc, mario)) {
        npc->pushActionPrev();
        npc->changeState(NPC_STATE_BLOCK, false);
    }

    if (npc->m_FallSpeed != 0.0f || npc->m_StateLocked) {
        return;
    }
    as::Context* ctx = npc->m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (ctx != nullptr && ctx->m_State == as::Context::STATE_RUNNING) {
        if (ctx->m_PauseCount != 0 || (ctx->m_RunCtrl & ctx->m_FrameRunCtrl) != 0 ||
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
