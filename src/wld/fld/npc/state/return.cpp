// An NPC's Return state (wld::fld::npc::state::Return).

#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/constants.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Return::Return(const char* name, s32 id) : NpcState(name, id) {}

/** The enemy goes back to its place. */
void Return::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_ForceReturn = false;
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
    npc->m_ChaseWaitFrames = 0;
}

/** Back to normal once the script is over. */
void Return::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_NORMAL, false);
}

/** Ends the script of the way back. */
void Return::exit(Npc* npc) {
    npc->m_ForceReturn = false;
    npc->endAction(ACTION_TYPE_RETURN);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

/** Whether the NPC is in its own chase area. */
static inline bool IsInTraceArea(const Npc* npc) {
    return IsInsideArea(npc->m_TraceArea, npc);
}

/**
 * On its way back the NPC can be hit or talked to, waits for Mario to get out of the way, and may see him
 * again.
 */
void Return::postCollision(Npc* npc) {
    if (npc->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
    }
    player::Player* mario = player::GetMario();
    u32 hitPlaces = npc->m_HitPlaceFlags;
    if ((npc->m_ReactionFlags & hitPlaces) != 0) {
        if (npc->access(hitPlaces, nullptr)) {
            return;
        }
    } else if (npc->m_Access != nullptr && npc->m_Access->offered && npc->m_Access->offeredSeen &&
               npc->m_Access->accessType == ACCESS_TYPE_TALK) {
        npc->changeState(NPC_STATE_TALKABLE, false);
    } else if (IsBlocked(npc, mario)) {
        npc->changeState(NPC_STATE_BLOCK, false);
    }
    if (npc->m_FallSpeed != 0.0f || npc->m_StateLocked) {
        return;
    }
    for (u32 i = 0; i < npc->m_ActionScripts.m_Num; i++) {
        as::Context* ctx = npc->m_ActionScripts.m_Funcs[i].m_Context.get();
        if (ctx != nullptr && ctx->m_State == as::Context::STATE_RUNNING) {
            if (ctx->m_PauseCount != 0 || (ctx->m_RunCtrl & ctx->m_FrameRunCtrl) != 0 ||
                (ctx->m_HeldRunCtrl & ctx->m_RunCtrl) != 0 || (ctx->m_Flags & 0xf) != 0) {
                return;
            }
        }
    }
    if (npc->m_Dispos.npcId == nullptr) {
        return;
    }
    // The NPC that stays in its trace area while the player is found waits out the chase, then
    // goes after the player.
    if (IsFindPlayer(npc, mario) && IsInTraceArea(npc)) {
        npc->m_ChaseWaitFrames = npc->m_ChaseWaitFrames > 0 ? npc->m_ChaseWaitFrames - 1 : 0;
        if (npc->m_ChaseWaitFrames <= 0) {
            npc->changeState(NPC_STATE_FIND_PLAYER, false);
            npc->runAction(ACTION_TYPE_FIND, npc->m_ActionRunCtrl);
        }
    } else {
        npc->m_ChaseWaitFrames = 0;
    }
    auto* manager = gfx::g_Manager;
    f32 radius = npc->m_HitWidth;
    math::Vec3 pos;
    gfx::CopyInfluencerPos(pos, npc->m_Position);
    auto* renderer = manager->m_GobjManager->m_Manager->m_Renderer;
    if (gfx::GrassDrawObj* grass = renderer->find<gfx::GrassDrawObj>("Grass")) {
        grass->addInfluencer(AsFloat3(pos), radius, 1);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
