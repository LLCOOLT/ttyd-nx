// An NPC's FindPlayer state (wld::fld::npc::state::FindPlayer).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

FindPlayer::FindPlayer(const char* name, s32 id) : State(name, id) {}

void FindPlayer::exit(Npc* npc) {
    npc->m_FindManually = false;
    npc->m_TraceRecord = false;
    npc->endAction(ACTION_TYPE_FIND);
    if (npc->m_EntryHitMap) {
        npc->setCheckToHitMap(false);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
