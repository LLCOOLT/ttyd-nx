// An NPC's Damage state (wld::fld::npc::state::Damage).

#include "as/variable.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Damage::Damage(const char* name, s32 id) : State(name, id) {}

void Damage::postCollision(Npc* npc) {}

void Damage::exit(Npc* npc) {}

// 0x7100544c88
void Damage::enter(Npc* npc) {
    npc->m_ActionScripts.run(2, 1);
    npc->m_DamageEventStarted = true;
    // TODO: 0x9cc = 1; m_DamageEvent takes the context handle at m_ActionScripts + 0x128 (the
    // context the run started; unmapped), and the character handle at 0x9e8 (unmapped) the
    // handle at 0x258 (the character that hit the NPC; unmapped).
}

void Damage::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    // Private work 3 holds what the NPC has left after the hit.
    npc->changeState(npc->m_Works[3]->getInt() < 1 ? NPC_STATE_EXIT : NPC_STATE_NORMAL, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
