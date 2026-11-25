// An NPC's Normal state (wld::fld::npc::state::Normal).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Normal::Normal(const char* name, s32 id) : State(name, id) {}

void Normal::exit(Npc* npc) {
    npc->m_UrouroMoving = false;
    npc->m_FootstepSEVolume = 1.0f;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
