// An NPC's Talkable state (wld::fld::npc::state::Talkable).

#include <cmath>

#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "math/angle.h"
#include "wld/cam/manager.h"
#include "wld/fld/constants.h"
#include "wld/system.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

// Npc::m_TalkablePhase. While Mario does one of the things of TALKABLE_ACTION_MASK the NPC stays talkable.
static const s32 TALKABLE_PHASE_WAIT = 0;
static const s32 TALKABLE_PHASE_HOLD = 1;
static const s32 TALKABLE_PHASE_RECHECK = 2;  // Mario is done; the NPC looks whether he is still in reach
static const u32 TALKABLE_ACTION_MASK = player::ACTION_HAMMER | player::ACTION_OTOTO | player::ACTION_MENU;

Talkable::Talkable(const char* name, s32 id) : NpcState(name, id) {}

/** Mario can talk to the NPC: it stops and plays its talk animation. */
void Talkable::enter(Npc* npc) {
    npc->pauseMainAction();
    if (npc->m_PauseMainByTalkable) {
        npc->stopActionsForTalk();
    } else {
        npc->m_ActionScripts.stop(npc->m_ActionRunCtrl);
    }
    npc->m_StatusFlags |= chr::STATUS_TALKABLE;
    m_Locked = true;
    npc->changeAnime(npc->m_AnimeOnTalk.c_str(), 0, 0.0f, false, false);
    npc->m_TalkablePhase = TALKABLE_PHASE_WAIT;
}

/** The NPC turns to Mario, unless its direction is fixed. */
void Talkable::update(Npc* npc) {
    if (npc->m_TalkStarted) {
        return;
    }
    player::Player* mario = player::GetMario();
    if (!npc->m_FixDirOnTalk) {
        f32 dir;
        if (npc->m_Direction.m_PeraType == chr::PeraType_3D) {
            math::Vec3 from = npc->m_Position;
            math::Vec3 to = mario->m_Position;
            dir = math::AngleABf(from, to);
        } else {
            // Face the side of the camera the player stands on.
            math::Vec3 eye = cam::GetCamera()->m_View->m_Eye;
            f32 npcAngle;
            {
                math::Vec3 from = npc->m_Position;
                npcAngle = math::AngleABf(from, eye);
            }
            f32 marioAngle;
            {
                math::Vec3 from = mario->m_Position;
                marioAngle = math::AngleABf(from, eye);
            }
            npcAngle = std::fmod(std::fmod(npcAngle, 360.0f) + 360.0f, 360.0f) + 0.0f;
            marioAngle = std::fmod(std::fmod(marioAngle, 360.0f) + 360.0f, 360.0f) + 0.0f;
            if (std::fabs(marioAngle - npcAngle) >= 180.0f) {
                if (marioAngle < npcAngle) {
                    marioAngle += 360.0f;
                } else {
                    marioAngle -= 360.0f;
                }
            }
            f32 diff = marioAngle - npcAngle;
            dir = GetCamDir() + (diff < 0.0f ? -90.0f : 90.0f);
        }
        npc->m_Dir = dir;
    }
    switch (npc->m_TalkablePhase) {
    case TALKABLE_PHASE_WAIT:
        if ((mario->m_Flags->action & TALKABLE_ACTION_MASK) != 0) {
            npc->m_TalkablePhase = TALKABLE_PHASE_HOLD;
        }
        break;
    case TALKABLE_PHASE_HOLD:
        if ((mario->m_Flags->action & TALKABLE_ACTION_MASK) == 0) {
            npc->m_TalkablePhase = TALKABLE_PHASE_RECHECK;
        }
        break;
    }
}

/**
 * Whether the NPC can still be talked to: its access offers a talk, or the player touches it
 * from the front, reaches it or hits it with the hammer, and no reaction takes the touch.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline bool IsStillTalkable(Npc* npc) {
    const chr::Access* access = npc->m_Access;
    if (access != nullptr) {
        bool offered = access->offered;
        bool seen = access->offeredSeen;
        bool either = offered || seen;
        s32 accessType = access->accessType;
        if (either && accessType == ACCESS_TYPE_TALK) {
            return true;
        }
    }
    u32 touch = npc->m_HitPlaceFlags & (collision::hit::HIT_PLACE_FLAG_FRONT |
                                        collision::hit::HIT_PLACE_FLAG_ACCESS_RANGE |
                                        collision::hit::HIT_PLACE_FLAG_HAMMER);
    return touch != 0 && (npc->m_StatusFlags & chr::STATUS_TALKABLE) != 0 && (npc->m_ReactionFlags & touch) == 0;
}

/** Starts the talk when Mario accesses the NPC, reacts to a hit, or goes back to what it did before. */
void Talkable::postCollision(Npc* npc) {
    if (npc->m_TalkStarted) {
        npc->m_TalkStarted = false;
        return;
    }
    u32 hitPlaces = npc->m_HitPlaceFlags;
    u32 reactionFlags = npc->m_ReactionFlags;
    bool talk = player::g_Manager->m_Param->canAccess(0);
    if ((hitPlaces & collision::hit::HIT_PLACE_FLAG_BUTTON) != 0 && talk) {
        m_Locked = false;
        npc->changeState(NPC_STATE_TALKING, false);
        return;
    }
    u32 reaction = reactionFlags & hitPlaces;
    if (reaction != 0) {
        m_Locked = false;
        npc->access(reaction, nullptr);
        return;
    }
    if (!npc->m_Direction.isPeraEnd()) {
        return;
    }
    if (npc->m_TalkablePhase == TALKABLE_PHASE_WAIT) {
        if (IsStillTalkable(npc)) {
            return;
        }
    } else if (npc->m_TalkablePhase == TALKABLE_PHASE_RECHECK) {
        if (IsStillTalkable(npc)) {
            npc->m_TalkablePhase = TALKABLE_PHASE_WAIT;
            return;
        }
    } else {
        return;
    }
    m_Locked = false;
    npc->popActionPrev(true, !npc->m_FixDirOnTalk, true, true);
    npc->changeState(NPC_STATE_NORMAL, false);
}

/** Mario can no longer talk to the NPC. */
void Talkable::exit(Npc* npc) {
    npc->m_StatusFlags &= ~chr::STATUS_TALKABLE;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
