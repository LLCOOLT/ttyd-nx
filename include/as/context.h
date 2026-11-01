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
#include "sys/time/manager.h"
#include "types.h"
#include "util/handle.h"

namespace wld {
namespace fld {
namespace gmap {
class Gmap;
}
namespace npc {
class Npc;
}
namespace party {
class Party;
}
namespace player {
class Player;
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

    // Ends the native call and the script thread with it (the *_end natives of inline blocks).
    void abort() {
        m_ScriptContext->SetCustomInt(NATIVE_ABORT);
        m_AbortHandler = nullptr;
    }

    // Ends the native call with `result` (NATIVE_DONE, NATIVE_SUSPEND or NATIVE_ABORT).
    void end(NativeResult result) {
        m_ScriptContext->SetCustomInt(result);
        m_AbortHandler = nullptr;
    }

    // The native is not finished: AngelScript calls it again when the context resumes.
    void wait() { m_ScriptContext->SetCustomInt(NATIVE_WAIT); }

    enum Flag {
        FLAG_EXIT = 0x100,          // the exit function runs when the context is stopped
        FLAG_MULTI_THREAD = 0x200,  // enable_multi_thread
        FLAG_LINE_DEBUG = 0x400,    // enable_line_debug
        FLAG_CHILD = 0x1000,           // started by run() or post_run() from another context
        FLAG_FIXED_RUN_CTRL = 0x2000,  // fixed_run_ctrl: run_ctrl changes nothing
        FLAG_INHERITED = 0x4000,       // took over its parent's characters and work
    };

    // What the context is doing (the script's wait() and busy() test STATE_RUNNING).
    enum State {
        STATE_NONE = 0,
        STATE_RUNNING = 1,
    };

    Manager* m_Manager;
    asIScriptContext* m_ScriptContext;
    // The module the context runs a function of; its custom pointer is the as::Script.
    asIScriptModule* m_Module;
    u8 pad_28[0x30 - 0x28];
    // The manager list the context is kept in (as::Manager::createContext).
    s32 m_Priority;
    s32 m_State;
    // The script the context runs: its shared work variables are the script's slw.
    ScriptHandle m_Script;
    u8 pad_50[0x150 - 0x50];
    // The function exit() set to run when the context is stopped, and its argument.
    char m_ExitFunc[0x1d0 - 0x150];
    Variable m_ExitArg;
    Variable m_LocalWork[LOCAL_WORK_COUNT];
    u8 pad_478[0x4d8 - 0x478];
    // The work variable of the native being called: a native that waits keeps its state here
    // between NATIVE_WAIT calls (a frame count, a pointer to what it waits for).
    Variable m_NativeWork;
    u8 pad_500[0x730 - 0x500];
    // The time left of start_timer, in milliseconds.
    Variable m_TimerWork;
    u8 pad_758[0x898 - 0x758];
    // Nested pause requests (the script's pause() and resume()).
    s32 m_PauseCount;
    u8 pad_89c[0x8a0 - 0x89c];
    // The run control value of the frame (update_run_ctrl copies as::Manager's) and the one the
    // script set (run_ctrl).
    s32 m_FrameRunCtrl;
    s32 m_RunCtrl;
    u8 pad_8a8[0x8b8 - 0x8a8];
    // set_skip_counter's values.
    u32 m_SkipCounter;
    u32 m_SkipMask;
    // The timer the context's frame waits run on; null for the base timer.
    sys::time::Timer* m_Timer;
    // FLAG_* bits.
    u16 m_Flags;
    u8 pad_8ca[0x8d0 - 0x8ca];
    util::Handle<wld::fld::gmap::Gmap> m_Gmap;        // 0x8d0
    util::Handle<wld::fld::player::Player> m_Player;  // 0x8f0
    // The characters the script belongs to (npc::GetHandle, party::GetHandle, mobj::GetHandle and
    // item::GetHandle search among their names; the handles' classes are not known).
    util::Handle<wld::fld::npc::Npc> m_Npc;        // 0x910
    util::Handle<wld::fld::party::Party> m_Party;  // 0x930
    util::Handle<wld::fld::mobj::Mobj> m_Mobj;     // 0x950
    util::Handle<wld::fld::item::Item> m_Item;     // 0x970
    // What a context passes on to the contexts it starts (run, post_run, run_brother).
    // The battle unit the script runs for (read by the battle natives); passed on with the rest.
    s32 m_BattleUnitId;
    Variable m_InheritWork[2];
    u64 m_InheritData;
    u8 pad_9f0[0xa08 - 0x9f0];
    // The context that started this one (run), cleared by clear_parent().
    ContextHandle m_Parent;
    u8 pad_a20[0xa30 - 0xa20];
    std::function<void()> m_AbortHandler;
    u8 pad_a60[0xa70 - 0xa60];
};

}  // namespace as
