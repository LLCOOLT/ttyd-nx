// An NPC's Event state (wld::fld::npc::state::Event).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Event::Event(const char* name, s32 id) : NpcState(name, id) {}

void Event::exit(Npc* npc) {}

/** The NPC stands still. */
void Event::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
}

/** The NPC falls if nothing holds it. */
void Event::update(Npc* npc) {
    npc->updateFreeFall();
}

/** On the floor it no longer falls. */
void Event::postCollision(Npc* npc) {
    if (npc->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
