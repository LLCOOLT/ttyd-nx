#pragma once

// A compiled script file (RTTI class as::Script, derived from as::HandlePtr; constructed by
// 0x71002fdf24). Contexts that run one of its functions refer to it through a ScriptHandle.

#include "as/handle.h"
#include "as/variable.h"
#include "types.h"

namespace as {

// The number of shared work variables of a script (the script's slw).
const s32 SHARED_WORK_COUNT = 16;

class Script : public HandlePtr {
public:
    virtual ~Script();

    u8 pad_10[0x148 - 0x10];
    // The work variables every thread of the script shares (the script's slw).
    Variable m_SharedWork[SHARED_WORK_COUNT];
};

}  // namespace as
