// An NPC's ExitByDashAttack state (wld::fld::npc::state::ExitByDashAttack).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ExitByDashAttack::ExitByDashAttack(const char* name, s32 id) : State(name, id) {}

void ExitByDashAttack::postCollision(Npc* npc) {}

void ExitByDashAttack::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
