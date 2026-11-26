// A map object's Reaction state (wld::fld::mobj::state::Reaction).

#include "wld/fld/mobj/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Reaction::Reaction(const char* name, s32 id) : State(name, id) {}

void Reaction::enter(Mobj* mobj) {
    player::Player* mario = player::g_Manager->find("mario");
    if (!mobj->m_ReactionPlayable || mario->canAct()) {
        mobj->runAction();
        return;
    }
    MobjStateId id = static_cast<MobjStateId>(mobj->m_StateId);
    mobj->m_StateManager->change(id);
}

void Reaction::postCollision(Mobj* mobj) {}

void Reaction::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
