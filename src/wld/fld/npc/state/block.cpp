// An NPC's Block state (wld::fld::npc::state::Block).

#include "wld/fld/npc/state.h"
#include "wld/fld/constants.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Block::Block(const char* name, s32 id) : NpcState(name, id) {}

void Block::update(Npc* npc) {}

/** Stops the main script while Mario is in the way. */
void Block::enter(Npc* npc) {
    npc->pauseMainAction();
    npc->m_ActionScripts.stop(npc->m_ActionRunCtrl);
}

/**
 * Whether the NPC's access has been offered for a talk, this frame and the one before.
 */
static inline bool IsTalkAccess(const chr::Access* access) {
    return access != nullptr && access->offered && access->offeredSeen &&
           access->accessType == ACCESS_TYPE_TALK;
}

/** Reacts to a hit, starts a talk, or goes back to normal once Mario is out of the way. */
void Block::postCollision(Npc* npc) {
    player::Player* mario = player::GetMario();
    u32 reaction = npc->m_HitPlaceFlags & npc->m_ReactionFlags;
    if (reaction != 0) {
        m_Locked = false;
        npc->access(reaction, nullptr);
        return;
    }
    if (IsTalkAccess(npc->m_Access)) {
        if (npc->m_PrevAnime.empty()) {
            npc->m_PrevAnime = npc->m_ModelLoads.m_AnimeNames[0].c_str();
            npc->m_PrevMotion = npc->getMotionName();
            npc->m_PrevDir = npc->m_Dir;
        }
        npc->changeState(NPC_STATE_TALKABLE, false);
        return;
    }
    if (IsBlocked(npc, mario)) {
        return;
    }
    npc->popActionPrev(true, true, true, true);
    npc->changeState(NPC_STATE_NORMAL, false);
}

/** The main script goes on. */
void Block::exit(Npc* npc) {
    npc->resumeMainAction();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
