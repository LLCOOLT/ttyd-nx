// An NPC's Damage state (wld::fld::npc::state::Damage).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Damage::Damage(const char* name, s32 id) : State(name, id) {}

void Damage::postCollision(Npc* npc) {}

void Damage::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
