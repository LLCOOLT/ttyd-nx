// An NPC's Fall state (wld::fld::npc::state::Fall).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Angle(0.0f) {}

void Fall::enter(Npc* npc) {}

void Fall::postCollision(Npc* npc) {}

void Fall::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
