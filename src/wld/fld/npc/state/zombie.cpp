// An NPC's Zombie state (wld::fld::npc::state::Zombie).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Zombie::Zombie(const char* name, s32 id) : State(name, id) {}

void Zombie::postCollision(Npc* npc) {}

void Zombie::exit(Npc* npc) {}

void Zombie::enter(Npc* npc) {
    if (!npc->m_IsChild) {
        npc->m_StateManager.setDefeat(true);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
