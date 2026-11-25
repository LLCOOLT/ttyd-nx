// An NPC's Reaction state (wld::fld::npc::state::Reaction).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Reaction::Reaction(const char* name, s32 id) : State(name, id) {}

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
