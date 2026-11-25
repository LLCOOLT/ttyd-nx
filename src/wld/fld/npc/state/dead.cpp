// An NPC's Dead state (wld::fld::npc::state::Dead).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Dead::Dead(const char* name, s32 id) : State(name, id) {}

void Dead::postCollision(Npc* npc) {}

void Dead::exit(Npc* npc) {}

void Dead::update(Npc* npc) {
    npc->hide();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
