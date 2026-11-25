// An NPC's Talkable state (wld::fld::npc::state::Talkable).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talkable::Talkable(const char* name, s32 id) : State(name, id) {}

void Talkable::enter(Npc* npc) {
    npc->pauseMainAction();
    if (npc->m_PauseMainByTalkable) {
        npc->stopActionsForTalk();
    } else {
        npc->m_ActionScripts.stop(npc->m_ActionStopMode);
    }
    npc->m_StatusFlags |= NPC_STATUS_TALKABLE;
    m_Locked = true;
    npc->changeAnime(npc->m_AnimeOnTalk.c_str(), 0.0f, 0, false, false);
    npc->m_TalkablePhase = 0;
}

void Talkable::exit(Npc* npc) {
    npc->m_StatusFlags &= ~NPC_STATUS_TALKABLE;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
