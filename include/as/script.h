#pragma once

// A compiled script file (RTTI class as::Script, derived from as::HandlePtr; constructed by
// 0x71002fdf24). Contexts that run one of its functions refer to it through a ScriptHandle.

#include "angelscript.h"
#include "as/handle.h"
#include "as/variable.h"
#include "types.h"

namespace as {

// The number of shared work variables of a script (the script's slw).
const s32 SHARED_WORK_COUNT = 16;

class Script : public HandlePtr {
public:
    virtual ~Script();

    u8 pad_10[0x28 - 0x10];
    asIScriptModule* m_Module;
    // The next script of as::Manager's list.
    Script* m_Next;
    char m_Name[0x145 - 0x38];
    // Set by global_search_on/off for every script.
    bool m_SearchChanged;
    u8 pad_146[0x148 - 0x146];
    // The work variables every thread of the script shares (the script's slw).
    Variable m_SharedWork[SHARED_WORK_COUNT];
};

}  // namespace as
