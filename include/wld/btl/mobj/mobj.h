#pragma once

// A battle map object (RTTI wld::btl::mobj::Mobj, a wld::mobj::MobjBase) and its state machine
// (RTTI wld::btl::mobj::MobjStateManager). Only what the state machine uses is mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace btl {
namespace mobj {

class Mobj;

// The ids the MobjStateManager constructor stores each state at.
enum MobjStateId {
    MOBJ_STATE_IDLE = 0,
    MOBJ_STATE_INIT = 1,
    MOBJ_STATE_MAIN = 2,
    MOBJ_STATE_NUM = 3,
};

// A battle map object's state machine (RTTI wld::btl::mobj::MobjStateManager, 0x48 bytes).
class MobjStateManager : public base::StateManager<Mobj, MobjStateId> {
public:
    explicit MobjStateManager(Mobj* mobj);  // 0x71007a0364
    ~MobjStateManager() override;          // 0x71007a0584 (deleting)

    Mobj* m_Mobj;  // 0x40: the owner again
};

class Mobj : public wld::mobj::MobjBase {
public:
    virtual ~Mobj();
};

}  // namespace mobj
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/mobj/mobj.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
extern template class wld::base::StateManager<wld::btl::mobj::Mobj, wld::btl::mobj::MobjStateId>;
