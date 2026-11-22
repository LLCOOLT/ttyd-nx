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
// The most scripts one script imports.
const s32 MAX_IMPORTS = 96;

class Script : public HandlePtr {
public:
    virtual ~Script();

    u8 pad_10[0x28 - 0x10];
    asIScriptModule* m_Module;
    // The next script of as::Manager's list.
    Script* m_Next;
    char m_Name[0x138 - 0x38];
    // Positive once the script is built: the build wait (as::Manager::waitForBuilds) waits while
    // a script has 0 or less, and findScript skips a negative one.
    s32 m_BuildState;
    u8 pad_13c[0x144 - 0x13c];
    // Whether the script's functions can be found from every other script.
    bool m_GlobalSearch;
    // Set for every script before as::Manager::setGlobalSearch walks the imports, cleared on the
    // way.
    bool m_SearchChanged;
    u8 pad_146[0x148 - 0x146];
    // The work variables every thread of the script shares (the script's slw).
    Variable m_SharedWork[SHARED_WORK_COUNT];
    // The scripts this one imports, by name and once loaded.
    s32 m_ImportCount;
    char m_ImportNames[MAX_IMPORTS][0x80];
    ScriptHandle m_Imports[MAX_IMPORTS];
};

}  // namespace as
