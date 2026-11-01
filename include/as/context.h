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
#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"
#include "as/variable.h"
#include "types.h"
#include "util/handle.h"

namespace wld {
namespace fld {
namespace npc {
class Npc;
}
namespace party {
class Party;
}
namespace mobj {
class Mobj;
}
namespace item {
class Item;
}
}  // namespace fld
}  // namespace wld

namespace as {

// What a native reports through asIScriptContext::SetCustomInt.
enum NativeResult {
    NATIVE_WAIT = 0,     // not finished: call it again when the context resumes
    NATIVE_DONE = 1,     // finished: continue the script
    NATIVE_SUSPEND = 2,  // finished: suspend the context after the call
    NATIVE_ABORT = 3,    // finished: abort the script
};

// The number of local work variables of a context (the script's lw), and of the shared ones of
// a script (slw).
const s32 LOCAL_WORK_COUNT = 16;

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

    // What the context is doing (the script's wait() and busy() test STATE_RUNNING).
    enum State {
        STATE_NONE = 0,
        STATE_RUNNING = 1,
    };

    Manager* m_Manager;
    asIScriptContext* m_ScriptContext;
    u8 pad_20[0x34 - 0x20];
    s32 m_State;
    // The script the context runs: its shared work variables are the script's slw.
    ScriptHandle m_Script;
    u8 pad_50[0x1f8 - 0x50];
    Variable m_LocalWork[LOCAL_WORK_COUNT];
    u8 pad_478[0x4d8 - 0x478];
    // The work variable of the native being called: a native that waits keeps its state here
    // between NATIVE_WAIT calls (a frame count, a pointer to what it waits for).
    Variable m_NativeWork;
    u8 pad_500[0x898 - 0x500];
    // Nested pause requests (the script's pause() and resume()).
    s32 m_PauseCount;
    u8 pad_89c[0x910 - 0x89c];
    // The characters the script belongs to (npc::GetHandle, party::GetHandle, mobj::GetHandle and
    // item::GetHandle search among their names; the handles' classes are not known).
    util::Handle<wld::fld::npc::Npc> m_Npc;        // 0x910
    util::Handle<wld::fld::party::Party> m_Party;  // 0x930
    util::Handle<wld::fld::mobj::Mobj> m_Mobj;     // 0x950
    util::Handle<wld::fld::item::Item> m_Item;     // 0x970
    u8 pad_990[0xa08 - 0x990];
    // The context that started this one (run), cleared by clear_parent().
    ContextHandle m_Parent;
    u8 pad_a20[0xa30 - 0xa20];
    std::function<void()> m_AbortHandler;
    u8 pad_a60[0xa70 - 0xa60];
};

}  // namespace as
