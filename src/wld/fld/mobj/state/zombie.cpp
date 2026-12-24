// A map object's Zombie state (wld::fld::mobj::state::Zombie).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Zombie::Zombie(const char* name, s32 id) : MobjState(name, id) {}

void Zombie::enter(Mobj* mobj) {}

void Zombie::postCollision(Mobj* mobj) {}

void Zombie::exit(Mobj* mobj) {}

/** Once the reaction's script is over, removes the object, or turns it into the kind that follows it. */
void Zombie::update(Mobj* mobj) {
    as::Context* context = mobj->m_ActionContext.get();
    if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
        if (mobj->m_NextData == nullptr) {
            mobj->m_StatusFlags |= chr::STATUS_REMOVABLE;
            return;
        }
        mobj->m_ReactionFlags = 0;
        mobj->m_Data = mobj->m_NextData;
        mobj->m_NextData = nullptr;
    }
}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
