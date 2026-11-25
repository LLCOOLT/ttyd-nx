// An NPC's ReactionWind state (wld::fld::npc::state::ReactionWind).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ReactionWind::ReactionWind(const char* name, s32 id) : State(name, id) {}

void ReactionWind::enter(Npc* npc) {}

void ReactionWind::update(Npc* npc) {}

void ReactionWind::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
