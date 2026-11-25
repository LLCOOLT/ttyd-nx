// An NPC's Exit state (wld::fld::npc::state::Exit).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Exit::Exit(const char* name, s32 id) : State(name, id) {}

void Exit::postCollision(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
