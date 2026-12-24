// An NPC's Reaction state (wld::fld::npc::state::Reaction).

#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Reaction::Reaction(const char* name, s32 id) : State(name, id) {}

/** Starts the reaction to a hit, or goes back when Mario can't fight or act. */
void Reaction::enter(Npc* npc) {
    player::Player* mario = player::GetMario();
    if (npc->m_IsEnemy) {
        if (!mario->isEnableEncount()) {
            npc->changeState(static_cast<NpcStateId>(npc->m_PrevStateId), false);
            if (g_Manager->m_ReactionNpc == npc) {
                g_Manager->m_ReactionNpc = nullptr;
            }
            return;
        }
    } else {
        if (!mario->canAct()) {
            npc->changeState(static_cast<NpcStateId>(npc->m_PrevStateId), false);
            if (g_Manager->m_ReactionNpc == npc) {
                g_Manager->m_ReactionNpc = nullptr;
            }
            return;
        }
    }
    npc->pauseMainAction();
    npc->runAction(ACTION_TYPE_REACTION, 0x10);
    if (npc->m_Access != nullptr) {
        npc->m_Access->state = -1;
    }
}

/** After the reaction goes back to the talk, the range action or normal. */
void Reaction::update(Npc* npc) {
    if (npc->m_ActionScripts.isRunning(ACTION_TYPE_REACTION)) {
        return;
    }
    player::Player* mario = player::GetMario();
    if (!npc->m_RangeAction) {
        if (npc->m_PrevStateId == NPC_STATE_TALKABLE && (npc->m_HitCheckFlags & chr::CHECK_FLG_PLAYER_ACCESS) != 0) {
            npc->changeState(NPC_STATE_TALKABLE, false);
            npc->resumeMainAction();
            return;
        }
    } else if (npc->m_PrevStateId == NPC_STATE_RANGE_ACTION && IsAccessedByPlayer(npc, mario)) {
        npc->changeState(NPC_STATE_RANGE_ACTION, false);
        return;
    }
    npc->changeState(NPC_STATE_NORMAL, false);
}

void Reaction::postCollision(Npc* npc) {
    player::Player* mario = player::GetMario();
    if (npc->m_IsEnemy || npc->m_StateLocked || !mario->canAct()) {
        return;
    }
    u32 hitPlaces = npc->m_HitPlaceFlags;
    u32 reactionFlags = npc->m_ReactionFlags;
    // A hammer swing (the player's state 0x20) early in its count does not make a reaction.
    bool hammerStart = false;
    if ((hitPlaces & collision::hit::HIT_PLACE_FLAG_HAMMER) != 0) {
        base::StateManager<player::Player, player::PlayerStateId>* manager = mario->m_StateManager.get();
        base::State<player::Player>* current = manager->m_Current;
        if (current != nullptr && current->m_Id == 0x20) {
            if (static_cast<player::state::HammerKaitenSwing*>(manager->m_States[player::STATE_KAITEN_HAMMER_SWING].get())
                    ->m_Level > 2) {
                return;
            }
            // FAKE: an empty asm with a memory clobber: main reloads the level for the second test
            // (no GVN merge), so the `< 3` is not folded to true.
            FAKE_CLOBBER();
            hammerStart = static_cast<player::state::HammerKaitenSwing*>(manager->m_States[player::STATE_KAITEN_HAMMER_SWING].get())
                              ->m_Level < 3;
        }
    }
    if ((hitPlaces & collision::hit::HIT_PLACE_FLAG_KOOPABREATH) == 0 && (reactionFlags & hitPlaces) != 0 &&
        (hitPlaces & collision::hit::HIT_PLACE_FLAG_KOURAHIT) == 0 &&
        (hitPlaces & collision::hit::HIT_PLACE_FLAG_BLASTHIT) == 0 && !hammerStart) {
        npc->m_ActionWork.m_ActionType = ACTION_TYPE_REACTION;
        npc->m_ActionScripts.run(ACTION_TYPE_REACTION, npc->m_ActionStopMode);
        npc->changeState(NPC_STATE_REACTION, false);
    }
}

void Reaction::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_REACTION);
    if (npc->m_Access != nullptr) {
        npc->m_Access->state = 0;
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
