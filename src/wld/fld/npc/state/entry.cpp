// An NPC's Entry state (wld::fld::npc::state::Entry).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Entry::Entry(const char* name, s32 id) : State(name, id) {}

void Entry::enter(Npc* npc) {
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
}

void Entry::postCollision(Npc* npc) {
    u32 flags = npc->m_DrawFlags;
    if (npc->m_ReactionFlags & flags) {
        npc->access(flags, nullptr);
    }
}

void Entry::exit(Npc* npc) {
    if (npc->m_ActionWork.m_ActionType == ACTION_TYPE_ENTRY) {
        npc->m_ActionWork.m_ActionType = ACTION_TYPE_NONE;
    }
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

void Entry::update(Npc* npc) {
    npc->changeState(NPC_STATE_NORMAL, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
