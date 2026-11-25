// An NPC's Talking state (wld::fld::npc::state::Talking).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talking::Talking(const char* name, s32 id) : State(name, id) {}

void Talking::postCollision(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
