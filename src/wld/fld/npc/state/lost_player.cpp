// An NPC's LostPlayer state (wld::fld::npc::state::LostPlayer).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

LostPlayer::LostPlayer(const char* name, s32 id) : State(name, id) {}

void LostPlayer::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_LOST);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
