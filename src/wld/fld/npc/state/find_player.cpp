// An NPC's FindPlayer state (wld::fld::npc::state::FindPlayer).

#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

FindPlayer::FindPlayer(const char* name, s32 id) : NpcState(name, id) {}

/** The enemy has seen Mario and starts the chase. */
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

/** Once the find script is over, the enemy goes back to its place. */
void FindPlayer::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_RETURN, false);
    npc->runAction(ACTION_TYPE_RETURN);
}

/** Ends the find script and the chase's records. */
void FindPlayer::exit(Npc* npc) {
    npc->m_FindManually = false;
    npc->m_TraceRecord = false;
    npc->endAction(ACTION_TYPE_FIND);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

/** Whether the NPC is in its own chase area. */
static inline bool IsInTraceArea(const Npc* npc) {
    return IsInsideArea(npc->m_TraceArea, npc);
}

/** The enemy can be hit, starts a battle at a touch, and gives up when it loses Mario. */
void FindPlayer::postCollision(Npc* npc) {
    if (npc->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
    }
    player::Player* mario = player::GetMario();
    u32 hitPlaces = npc->m_HitPlaceFlags;
    if ((npc->m_ReactionFlags & hitPlaces) != 0 && npc->access(hitPlaces, nullptr)) {
        as::Context* find = npc->m_ActionScripts.m_Funcs[ACTION_TYPE_FIND].m_Context.get();
        if (find != nullptr && find->m_State == as::Context::STATE_RUNNING) {
            find->m_PauseCount++;
        }
        return;
    }
    if (npc->m_FallSpeed != 0.0f) {
        return;
    }
    if (npc->m_StateLocked) {
        npc->m_ChaseWaitFrames = npc->m_ChaseWaitFrames - 1 < 0 ? 0 : npc->m_ChaseWaitFrames - 1;
        return;
    }
    for (u32 i = 0; i < npc->m_ActionScripts.m_Num; i++) {
        as::Context* ctx = npc->m_ActionScripts.m_Funcs[i].m_Context.get();
        if (ctx != nullptr && ctx->m_State == as::Context::STATE_RUNNING) {
            if (ctx->m_PauseCount != 0 || IsHeld(ctx)) {
                return;
            }
        }
    }
    if (npc->m_Dispos.npcId == nullptr) {
        return;
    }
    if (IsInTraceArea(npc)) {
        if (!mario->isEnableEncount()) {
            npc->changeState(NPC_STATE_RETURN, false);
            npc->runAction(ACTION_TYPE_RETURN, npc->m_ActionRunCtrl);
        } else if (IsLostPlayer(npc, mario)) {
            s32 frames = npc->m_ChaseWaitFrames - 1;
            npc->m_ChaseWaitFrames = frames < 0 ? 0 : frames;
            if (npc->m_ChaseWaitFrames < 1) {
                npc->changeState(NPC_STATE_LOST_PLAYER, false);
                npc->runAction(ACTION_TYPE_LOST, npc->m_ActionRunCtrl);
            }
        } else {
            npc->m_ChaseWaitFrames = 30;
        }
        npc->m_ChaseEnded = true;
    } else {
        npc->changeState(NPC_STATE_RETURN, false);
        npc->runAction(ACTION_TYPE_RETURN, npc->m_ActionRunCtrl);
    }
    gfx::Manager* gfx = gfx::g_Manager;
    f32 radius = npc->m_HitWidth;
    math::Vec3 pos;
    gfx::CopyInfluencerPos(pos, npc->m_Position);
    if (gfx::GrassDrawObj* grass = gfx->m_GobjManager->m_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
        grass->addInfluencer(AsFloat3(pos), radius, 1);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
