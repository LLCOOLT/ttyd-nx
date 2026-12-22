#pragma once

// A compiled script file (RTTI class as::Script, derived from as::HandlePtr; constructed by
// 0x71002fdf24). Contexts that run one of its functions refer to it through a ScriptHandle.

#include "angelscript.h"
#include "as/file.h"
#include "as/handle.h"
#include "as/memory_stream.h"
#include "as/variable.h"
#include "types.h"

namespace as {

class Manager;

// The number of shared work variables of a script (the script's slw).
const s32 SHARED_WORK_COUNT = 16;
// The most scripts one script imports.
const s32 MAX_IMPORTS = 96;

class Script : public HandlePtr {
public:
    // A script of `manager` with nothing loaded (0x71002fdf24).
    explicit Script(Manager* manager);
    virtual ~Script();

    // Whether the script's file and the scripts it imports are loaded (0x7100208108).
    bool isLoaded();
    // Releases what the script holds before it is destroyed (0x710020797c).
    void finalize();

    // The manager the script belongs to.
    Manager* m_Manager;
    // The source file the script is built from.
    File* m_File;
    // The stream that reads the file's byte code.
    MemoryStream* m_Stream;
    asIScriptModule* m_Module;
    // The next script of as::Manager's list.
    Script* m_Next;
    char m_Name[0x80];
    // The path the script was loaded from.
    char m_Path[0x80];
    // Positive once the script is built: the build wait (as::Manager::waitForBuilds) waits while
    // a script has 0 or less, and findScript skips a negative one.
    s32 m_BuildState;
    // Built from a file with the script header (ScriptFileHeader).
    bool m_FromFile;
    // Set once the file and the imported scripts are loaded.
    bool m_Loaded;
    // Set once the script has a module in the engine.
    bool m_Built;
    // Set while as::Manager::compileScript works on it, so that imports that import it back
    // are not compiled again.
    bool m_Compiling;
    // Built at most two a frame (as::Manager::buildScript).
    bool m_Deferred;
    // Set once the imported functions are bound.
    bool m_Bound;
    // Only cleared, by the constructor and the script loaders.
    bool m_Unk142;
    // Loaded to stay: stopScripts(false) leaves its contexts running.
    bool m_Persistent;
    // Whether the script's functions can be found from every other script.
    bool m_GlobalSearch;
    // Set for every script before as::Manager::setGlobalSearch walks the imports, cleared on the
    // way.
    bool m_SearchChanged;
    // Built from precompiled bytecode (the file starts with the bytecode header), so there is
    // no source to show for an error.
    bool m_Precompiled;
    u8 pad_147[0x148 - 0x147];
    // The work variables every thread of the script shares (the script's slw).
    Variable m_SharedWork[SHARED_WORK_COUNT];
    // The scripts this one imports, by name and once loaded.
    s32 m_ImportCount;
    char m_ImportNames[MAX_IMPORTS][0x80];
    ScriptHandle m_Imports[MAX_IMPORTS];
    u8 pad_3cd0[0x3cd4 - 0x3cd0];
    // The time compiling the script took and binding its imports (as::Manager::compileScript).
    s32 m_CompileTime;
    s32 m_BindTime;
    u8 pad_3cdc[0x3ce0 - 0x3cdc];
};

// The start of a script file: the offset and size of the byte code, and the names of the
// scripts it imports.
struct ScriptFileHeader {
    char magic[4];
    u8 codeOffset[4];
    s32 codeSize;
    s32 importCount;
    char importNames[1][0x80];
};

}  // namespace as
