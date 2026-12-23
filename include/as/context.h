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
#include "wld/fld/handles.h"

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
// The numbers of a context's work variables after m_NativeWork2 and after m_TimerWork.
const s32 NATIVE_WORK_COUNT = 13;
const s32 TIMER_WORK_COUNT = 8;

class Context : public HandlePtr {
public:
    // A context of `manager` with nothing to run yet (0x71002fee3c).
    explicit Context(Manager* manager);
    virtual ~Context();

    // Names the context and gives it its AngelScript context and its list (0x71003bbae8).
    void initialize(const char* name, asIScriptContext* scriptContext, s32 priority);

    // Releases the AngelScript context and what the work variables own, before the context is
    // destroyed (0x71003bbc54).
    void finalize();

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
        // Two bits that hold a running context (they come from createContext's flags; what
        // sets them is not known yet).
        FLAG_HOLD = 0x3,
        FLAG_SUSPENDED = 0x4,  // never runs while set
        FLAG_STEP = 0x8,       // runs only once FLAG_STEP_ONCE is set, which the run clears
        FLAG_STEP_ONCE = 0x10,
        FLAG_EXECUTED = 0x20,  // ran this frame (the manager's update clears it)
        FLAG_LATE = 0x40,      // runs in the manager's updateEnd instead of its update
        FLAG_STOP_RESET = 0x80,  // cleared when the context is stopped (what sets it is not known)
        FLAG_EXIT = 0x100,          // the exit function runs when the context is stopped
        FLAG_MULTI_THREAD = 0x200,  // enable_multi_thread
        FLAG_LINE_DEBUG = 0x400,    // enable_line_debug
        FLAG_CHILD = 0x1000,           // started by run() or post_run() from another context
        FLAG_FIXED_RUN_CTRL = 0x2000,  // fixed_run_ctrl: run_ctrl changes nothing
        FLAG_EXECUTING = 0x800,        // inside asIScriptContext::Execute
        FLAG_INHERITED = 0x4000,       // took over its parent's characters and work
    };

    // What the context is doing (the script's wait() and busy() test STATE_RUNNING).
    enum State {
        STATE_NONE = 0,
        STATE_RUNNING = 1,
        STATE_ENDED = 2,  // the function returned, was aborted or raised an exception
    };

    Manager* m_Manager;
    asIScriptContext* m_ScriptContext;
    // The module the context runs a function of; its custom pointer is the as::Script.
    asIScriptModule* m_Module;
    // The script function the context runs.
    asIScriptFunction* m_Function;
    // The manager list the context is kept in (as::Manager::createContext).
    s32 m_Priority;
    s32 m_State;
    // The script the context runs: its shared work variables are the script's slw.
    ScriptHandle m_Script;
    // The name the context was created with (as::Manager::createContext, findContext).
    char m_Name[0xd0 - 0x50];
    // The declaration of the function the context runs.
    char m_FunctionDecl[0x150 - 0xd0];
    // The function exit() set to run when the context is stopped, and its argument.
    char m_ExitFunc[0x1d0 - 0x150];
    Variable m_ExitArg;
    Variable m_LocalWork[LOCAL_WORK_COUNT];
    // Bytes the context's exit function gets a copy of (as::Manager::runExitFunction); what
    // they hold is not known.
    u8 m_ExitData[0x4d8 - 0x478];
    // The work variable of the native being called: a native that waits keeps its state here
    // between NATIVE_WAIT calls (a frame count, a pointer to what it waits for).
    Variable m_NativeWork;
    // A second work variable of the native being called (the chr FlyPos natives set it to
    // whether _FlyPos goes on to the next move at once).
    Variable m_NativeWork2;
    // More work variables of the native being called.
    Variable m_NativeWorks[NATIVE_WORK_COUNT];
    // The time left of start_timer, in milliseconds.
    Variable m_TimerWork;
    // The work variables after the timer's.
    Variable m_TimerWorks[TIMER_WORK_COUNT];
    // Nested pause requests (the script's pause() and resume()).
    s32 m_PauseCount;
    // Run control bits that hold the context while the frame's run control has them too (the
    // battle code sets and clears them).
    s32 m_HeldRunCtrl;
    // The run control value of the frame (update_run_ctrl copies as::Manager's) and the one the
    // script set (run_ctrl).
    s32 m_FrameRunCtrl;
    s32 m_RunCtrl;
    // The tick the last execution started at, and how many ticks it took.
    s64 m_ExecuteTick;
    s64 m_ExecuteTicks;
    // set_skip_counter's values.
    u32 m_SkipCounter;
    u32 m_SkipMask;
    // The timer the context's frame waits run on; null for the base timer.
    sys::time::Timer* m_Timer;
    // FLAG_* bits.
    u16 m_Flags;
    u8 pad_8ca[0x8d0 - 0x8ca];
    wld::fld::gmap::GmapHandle m_Gmap;                // 0x8d0
    wld::fld::player::PlayerHandle m_Player;          // 0x8f0
    // The characters the script belongs to (npc::GetHandle, party::GetHandle, mobj::GetHandle and
    // item::GetHandle search among their names).
    wld::fld::npc::NpcHandle m_Npc;                // 0x910
    wld::fld::party::PartyHandle m_Party;          // 0x930
    wld::fld::mobj::MobjHandle m_Mobj;             // 0x950
    wld::fld::item::ItemHandle m_Item;             // 0x970
    // What a context passes on to the contexts it starts (run, post_run, run_brother).
    // The battle unit the script runs for (read by the battle natives); passed on with the rest.
    s32 m_BattleUnitId;
    Variable m_InheritWork[2];
    u64 m_InheritData;
    // The context that started this one with run_brother: stopping it stops this one too.
    ContextHandle m_Brother;
    // The context that started this one (run), cleared by clear_parent().
    ContextHandle m_Parent;
    // The next context of the manager's list for m_Priority.
    Context* m_Next;
    u8 pad_a28[0xa30 - 0xa28];
    std::function<void()> m_AbortHandler;
    // An object the context owns, destroyed and given back to the pool (as::PoolFree) with it.
    class Owned {
    public:
        virtual ~Owned() {}
    };
    // FIXME: RTTI names the owned object's class as::Context::WorkMemoryBase (the chr natives'
    // VerticalJumpParam derives from it); Owned is kept for the code that uses it.
    typedef Owned WorkMemoryBase;
    Owned* m_Owned;
    u8 pad_a68[0xa70 - 0xa68];
};
static_assert(sizeof(Context) == 0xa70, "Context layout");
static_assert(offsetof(Context, m_Gmap) == 0x8d0, "Context layout");
static_assert(offsetof(Context, m_Item) == 0x970, "Context layout");

// Whether `context` is registered in the handle table and runs. main has no copy out of line: its
// caller unit::IsRunningEvent inlines it at link time.
bool IsRunningContext(const Context* context);

// Defined here: it reads the context's AngelScript context.
inline void Manager::pushContext(Context* context) {
    // FAKE: the thread's index is taken as unsigned, so that it is zero-extended as in main.
    u32 thread = g_ProxyAS->GetThreadIndex();
    g_Manager->m_ContextDepths[thread]++;
    if (context == nullptr) {
        g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]] = nullptr;
        // FAKE: stored as a void*, a store of another type than the other arm's, so the two
        // stores of the current context are not merged into one after the arms (main keeps
        // one in each arm: createContext, executeContext).
        *reinterpret_cast<void**>(&g_Manager->m_CurrentContexts[thread]) = nullptr;
    } else {
        // FAKE: the member and the slot are named before the value is read. The context's
        // AngelScript context is then loaded after the slot address, as in main (stopContext),
        // and the two arms do not start with the same instruction, so the slot address is
        // not computed above the null test (createContext).
        asIScriptContext** source = &context->m_ScriptContext;
        asIScriptContext*& slot =
            g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]];
        slot = *source;
        // Named before the read (C++17 evaluates RHS first), so g_Manager dies on `dst`
        // before the slot value is loaded into x9 (executeContext, createContext).
        asIScriptContext** src =
            &g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]];
        asIScriptContext** dst = &g_Manager->m_CurrentContexts[thread];
        *dst = *src;
    }
}

}  // namespace as
