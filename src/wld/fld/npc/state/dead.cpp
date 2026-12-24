// An NPC's Dead state (wld::fld::npc::state::Dead).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Dead::Dead(const char* name, s32 id) : NpcState(name, id) {}

void Dead::postCollision(Npc* npc) {}

void Dead::exit(Npc* npc) {}

/** A defeated NPC has no animation. */
void Dead::enter(Npc* npc) {
    if (!npc->m_ModelLoads.m_AnimeNames[0].empty()) {
        npc->m_ModelLoads.m_AnimeNames[0] = "";
        npc->m_ModelLoads.m_Model->destroyAnime(0);
    }
}

/** Keeps the defeated NPC hidden. */
void Dead::update(Npc* npc) {
    npc->hide();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
