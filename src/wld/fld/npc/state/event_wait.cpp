// An NPC's EventWait state (wld::fld::npc::state::EventWait).

#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

EventWait::EventWait(const char* name, s32 id) : NpcState(name, id), m_Count(0) {}

void EventWait::exit(Npc* npc) {}

/** Runs the main script while the event waits. */
void EventWait::enter(Npc* npc) {
    npc->m_ActionScripts.run(ACTION_TYPE_MAIN, ACTION_RUN_CTRL_LEVEL1);
    npc->m_FallSpeed = 0.0f;
    m_Count = 0;
}

/** The NPC falls if nothing holds it. */
void EventWait::update(Npc* npc) {
    npc->updateFreeFall();
}

/** Once Mario can move freely again, goes back to what the NPC did before. */
void EventWait::postCollision(Npc* npc) {
    if (npc->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
    }
    if (npc->m_EventWaitKeep) {
        return;
    }
    if (!player::GetMario()->isFreeMove()) {
        m_Count = 0;
        return;
    }
    if (m_Count++ > 0) {
        npc->popActionPrev(true, true, true, true);
        npc->changeState(NPC_STATE_NORMAL, false);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
