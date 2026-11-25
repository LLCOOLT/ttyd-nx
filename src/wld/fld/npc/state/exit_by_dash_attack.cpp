// An NPC's ExitByDashAttack state (wld::fld::npc::state::ExitByDashAttack).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ExitByDashAttack::ExitByDashAttack(const char* name, s32 id)
    : Exit(name, id, ACTION_TYPE_EXIT_BY_DASH_ATTACK) {}

void ExitByDashAttack::postCollision(Npc* npc) {}

void ExitByDashAttack::exit(Npc* npc) {}

void ExitByDashAttack::enter(Npc* npc) {
    npc->m_HitShape->enabled = false;
    npc->setCheckToHitMap(false);
    npc->m_StatusFlags |= NPC_STATUS_ESCAPED;
    npc->m_StateManager.setDefeat(true);
    npc->runAction(ACTION_TYPE_EXIT_BY_DASH_ATTACK, ACTION_STOP_DEFAULT);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
