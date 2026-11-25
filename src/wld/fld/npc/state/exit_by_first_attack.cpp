// An NPC's ExitByFirstAttack state (wld::fld::npc::state::ExitByFirstAttack).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ExitByFirstAttack::ExitByFirstAttack(const char* name, s32 id) : State(name, id) {}

void ExitByFirstAttack::postCollision(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
