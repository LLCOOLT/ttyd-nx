// An NPC's Draw state (wld::fld::npc::state::Draw).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Draw::Draw(const char* name, s32 id) : State(name, id) {}

void Draw::postCollision(Npc* npc) {}

void Draw::enter(Npc* npc) {
    npc->m_StatusFlags &= ~NPC_STATUS_DRAW;
    npc->runAction(ACTION_TYPE_DRAW, npc->m_ActionStopMode);
}

void Draw::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_DRAW);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
