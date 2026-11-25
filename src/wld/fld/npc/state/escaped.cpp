// An NPC's Escaped state (wld::fld::npc::state::Escaped).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Escaped::Escaped(const char* name, s32 id) : State(name, id) {}

void Escaped::postCollision(Npc* npc) {}

void Escaped::enter(Npc* npc) {
    npc->m_StatusFlags |= NPC_STATUS_ESCAPED;
    npc->runAction(ACTION_TYPE_ESCAPED, ACTION_STOP_DEFAULT);
}

void Escaped::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_ESCAPED);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
