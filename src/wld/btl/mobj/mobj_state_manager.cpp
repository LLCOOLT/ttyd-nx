// A battle map object's state machine (wld::btl::mobj::MobjStateManager).

#include <memory>

#include "wld/btl/mobj/state.h"

namespace wld {
namespace btl {
namespace mobj {

MobjStateManager::MobjStateManager(Mobj* mobj) : StateManager(mobj, MOBJ_STATE_NUM), m_Mobj(mobj) {
    m_States[MOBJ_STATE_IDLE] = std::make_unique<state::Idle>("Idle", MOBJ_STATE_IDLE);
    m_States[MOBJ_STATE_INIT] = std::make_unique<state::Init>("Init", MOBJ_STATE_INIT);
    m_States[MOBJ_STATE_MAIN] = std::make_unique<state::Main>("Main", MOBJ_STATE_MAIN);
    change(MOBJ_STATE_IDLE);
}

MobjStateManager::~MobjStateManager() {}

}  // namespace mobj
}  // namespace btl
}  // namespace wld
