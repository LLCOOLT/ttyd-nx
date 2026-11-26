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

void Return::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_StateLocked || npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->changeState(NPC_STATE_NORMAL, false);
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
