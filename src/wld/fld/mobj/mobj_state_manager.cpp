// A map object's state machine (wld::fld::mobj::MobjStateManager).

#include <memory>

#include "wld/fld/mobj/state.h"

// Kept (possibly original): instantiated here, the file that has the code in the game.
template class wld::base::StateManager<wld::fld::mobj::Mobj, wld::fld::mobj::MobjStateId>;

namespace wld {
namespace fld {
namespace mobj {

MobjStateManager::MobjStateManager(Mobj* mobj) : StateManager(mobj, MOBJ_STATE_NUM) {
    m_States[MOBJ_STATE_PREPARE] = std::make_unique<state::Prepare>("Prepare", MOBJ_STATE_PREPARE);
    m_States[MOBJ_STATE_WAIT] = std::make_unique<state::Wait>("Wait", MOBJ_STATE_WAIT);
    m_States[MOBJ_STATE_REACTION] = std::make_unique<state::Reaction>("Reaction", MOBJ_STATE_REACTION);
    m_States[MOBJ_STATE_PAUSE] = std::make_unique<state::Pause>("Pause", MOBJ_STATE_PAUSE);
    m_States[MOBJ_STATE_ZOMBIE] = std::make_unique<state::Zombie>("Zombie", MOBJ_STATE_ZOMBIE);
    m_States[MOBJ_STATE_OUT_SIDE_CONTROL] = std::make_unique<state::OutSideControl>("OutSideControl", MOBJ_STATE_OUT_SIDE_CONTROL);
    change(MOBJ_STATE_WAIT);
}

MobjStateManager::~MobjStateManager() {}

}  // namespace mobj
}  // namespace fld
}  // namespace wld
