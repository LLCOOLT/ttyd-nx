// An NPC's Talkable state (wld::fld::npc::state::Talkable).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talkable::Talkable(const char* name, s32 id) : State(name, id) {}

void Talkable::exit(Npc* npc) {
    npc->m_StatusFlags &= ~NPC_STATUS_TALKABLE;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
