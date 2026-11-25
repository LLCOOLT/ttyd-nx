// An NPC's Talking state (wld::fld::npc::state::Talking).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talking::Talking(const char* name, s32 id) : State(name, id) {}

void Talking::postCollision(Npc* npc) {}

void Talking::exit(Npc* npc) {
    if (npc->m_TalkCanceled) {
        npc->m_TalkCanceled = false;
        return;
    }
    npc->endAction(ACTION_TYPE_TALK);
    npc->resumeMainAction();
    npc->m_StatusFlags &= ~NPC_STATUS_TALKING;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
