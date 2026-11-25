// An NPC's Return state (wld::fld::npc::state::Return).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Return::Return(const char* name, s32 id) : State(name, id) {}

void Return::enter(Npc* npc) {
    npc->m_FallSpeed = 0.0f;
    npc->m_ForceReturn = false;
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(true);
    }
    npc->m_ChaseWaitFrames = 0;
}

void Return::exit(Npc* npc) {
    npc->m_ForceReturn = false;
    npc->endAction(ACTION_TYPE_RETURN);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
