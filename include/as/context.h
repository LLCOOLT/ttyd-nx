#pragma once

// One running script thread (RTTI class as::Context, derived from as::HandlePtr): an AngelScript
// context and the game's state around it. as::Manager allocates them from a pool of 0xa70-byte
// slots and constructs them with 0x71002fee3c. The AngelScript context's custom pointer points
// back here (as::Manager::getCurrentContext).
//
// A native that cannot finish at once (it waits for a window, a fade, ...) tells AngelScript
// through the context's custom int, which the game's asCContext reads after the call
// (as_context.cpp, asBC_CALLSYS): NATIVE_WAIT calls the native again on the next resume,
// NATIVE_DONE continues the script. While it waits, the native can leave a function in
// m_AbortHandler, which the manager runs if the script is stopped before the native finishes.

#include <functional>

#include "angelscript.h"
#include "as/manager.h"
#include "as/variable.h"
#include "types.h"

namespace as {

// What a native reports through asIScriptContext::SetCustomInt.
enum NativeResult {
    NATIVE_WAIT = 0,     // not finished: call it again when the context resumes
    NATIVE_DONE = 1,     // finished: continue the script
    NATIVE_SUSPEND = 2,  // finished: suspend the context after the call
    NATIVE_ABORT = 3,    // finished: abort the script
};

// A pointer that a handle table can invalidate: the slot index is kept at 0x8 (0x2000 for none).
class HandlePtr {
public:
    virtual ~HandlePtr();

    u32 m_HandleIndex;
};

class Context : public HandlePtr {
public:
    virtual ~Context();

    // The context the calling thread is executing (null outside a script).
    static Context* current() { return g_Manager->getCurrentContext(); }
    // The same without null checks, for a native that knows it runs in a script.
    static Context* running() { return g_Manager->getRunningContext(); }

    // True on the first call of a native, false when it is called again after NATIVE_WAIT
    // (asCContext sets the custom flag when a system call finishes).
    bool isFirstCall() { return m_ScriptContext->GetCustomFlag(); }


    // Ends the native call: the script continues after it, and nothing is left to run on abort.
    void done() {
        m_ScriptContext->SetCustomInt(NATIVE_DONE);
        m_AbortHandler = nullptr;
    }

    // The native is not finished: AngelScript calls it again when the context resumes.
    void wait() { m_ScriptContext->SetCustomInt(NATIVE_WAIT); }

    Manager* m_Manager;
    asIScriptContext* m_ScriptContext;
    u8 pad_20[0x4d8 - 0x20];
    // The work variable of the native being called: a native that waits keeps its state here
    // between NATIVE_WAIT calls (a frame count, a pointer to what it waits for).
    Variable m_NativeWork;
    u8 pad_500[0xa30 - 0x500];
    std::function<void()> m_AbortHandler;
    u8 pad_a60[0xa70 - 0xa60];
};

}  // namespace as
