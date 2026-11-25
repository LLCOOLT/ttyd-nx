// An NPC's Block state (wld::fld::npc::state::Block).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Block::Block(const char* name, s32 id) : State(name, id) {}

void Block::update(Npc* npc) {}

void Block::enter(Npc* npc) {
    npc->pauseMainAction();
    npc->m_ActionScripts.stop(npc->m_ActionStopMode);
}

void Block::exit(Npc* npc) {
    npc->resumeMainAction();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
