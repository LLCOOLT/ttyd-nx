// A map object's Reaction state (wld::fld::mobj::state::Reaction).

#include "as/context.h"
#include "wld/fld/mobj/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Reaction::Reaction(const char* name, s32 id) : MobjState(name, id) {}

/**
 * Runs the reaction. An object with m_ReactionPlayable does so only while Mario can act; otherwise it changes to the
 * state that was asked for last, mostly this one, and the next update goes back to Wait.
 */
void Reaction::enter(Mobj* mobj) {
    player::Player* mario = player::g_Manager->find("mario");
    if (!mobj->m_ReactionPlayable || mario->canAct()) {
        mobj->runAction();
        return;
    }
    MobjStateId id = static_cast<MobjStateId>(mobj->m_StateId);
    mobj->m_StateManager->change(id);
}

/** Back to Wait once the reaction's script is done (or at once on request). */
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
    as::Context* action = mobj->m_ActionContext.get();
    if (action != nullptr && action->m_State == as::Context::STATE_RUNNING && !mobj->m_ReactionPermitted) {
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
