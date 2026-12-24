// An NPC's EntryWait state (wld::fld::npc::state::EntryWait).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

EntryWait::EntryWait(const char* name, s32 id) : NpcState(name, id) {}

void EntryWait::enter(Npc* npc) {}

void EntryWait::postCollision(Npc* npc) {}

void EntryWait::exit(Npc* npc) {}

/** Lets the NPC enter and runs its entry script. */
void EntryWait::update(Npc* npc) {
    npc->changeState(NPC_STATE_ENTRY, false);
    npc->runAction(ACTION_TYPE_ENTRY);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
