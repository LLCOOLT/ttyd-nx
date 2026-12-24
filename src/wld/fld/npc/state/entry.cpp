// An NPC's Entry state (wld::fld::npc::state::Entry).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Entry::Entry(const char* name, s32 id) : NpcState(name, id) {}

/** An NPC that asks for it is stopped by the map while it enters. */
void Entry::enter(Npc* npc) {
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
}

/** The NPC can be hit while it enters. */
void Entry::postCollision(Npc* npc) {
    u32 flags = npc->m_HitPlaceFlags;
    if (npc->m_ReactionFlags & flags) {
        npc->access(flags, nullptr);
    }
}

/** Ends the entry and its map test. */
void Entry::exit(Npc* npc) {
    if (npc->m_ActionWork.m_ActionType == ACTION_TYPE_ENTRY) {
        npc->m_ActionWork.m_ActionType = ACTION_TYPE_NONE;
    }
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

/** Goes to normal at once; the entry script runs on. */
void Entry::update(Npc* npc) {
    npc->changeState(NPC_STATE_NORMAL, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
