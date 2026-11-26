// An NPC's EventWait state (wld::fld::npc::state::EventWait).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

EventWait::EventWait(const char* name, s32 id) : State(name, id), m_Count(0) {}

void EventWait::exit(Npc* npc) {}

void EventWait::enter(Npc* npc) {
    npc->m_ActionScripts.run(ACTION_TYPE_MAIN, 1);
    npc->m_FallSpeed = 0.0f;
    m_Count = 0;
}

void EventWait::update(Npc* npc) {
    npc->updateFreeFall();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
