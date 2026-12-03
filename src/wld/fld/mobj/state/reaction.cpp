// A map object's Reaction state (wld::fld::mobj::state::Reaction).

#include "as/context.h"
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

// Back to Wait once the end script is done (or at once on request).
// 0x7100568534
void Reaction::update(Mobj* mobj) {
    if (mobj->m_ReactionEndRequest) {
        mobj->m_ReactionHitPlace = -1;
        as::Context* main = mobj->m_MainContext.get();
        if (main != nullptr && main->m_State == as::Context::STATE_RUNNING && main->m_PauseCount != 0) {
            main->m_PauseCount--;
        }
        mobj->m_ReactionPermitted = true;
        mobj->changeState(MOBJ_STATE_WAIT);
        mobj->m_ReactionEndRequest = false;
        return;
    }
    as::Context* end = mobj->m_EndContext.get();
    if (end != nullptr && end->m_State == as::Context::STATE_RUNNING && !mobj->m_ReactionPermitted) {
        return;
    }
    mobj->m_ReactionHitPlace = -1;
    as::Context* main = mobj->m_MainContext.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING && main->m_PauseCount != 0) {
        main->m_PauseCount--;
    }
    mobj->m_ReactionPermitted = true;
    mobj->changeState(MOBJ_STATE_WAIT);
}

void Reaction::postCollision(Mobj* mobj) {}

void Reaction::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
