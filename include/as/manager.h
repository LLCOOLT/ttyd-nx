#pragma once

// The game's script manager (RTTI class as::Manager): it owns the AngelScript engine, the
// compiled scripts and the as::Context objects that run them. One is created at start-up
// (0x71002f3700), which also installs as::ProxyAS as the AngelScript proxy (as::g_Proxy).
//
// Every thread that runs scripts has an index (as::IProxy::GetThreadIndex). For each thread the
// manager keeps the AngelScript context it is executing, and a stack of the contexts it was
// executing before a nested call (0x71002f8e00 pushes and pops it).

#include "angelscript.h"
#include "as_proxy.h"
#include <functional>

#include "as/fast_alloc.h"
#include "nn/os/os_Mutex.h"
#include "types.h"

namespace math {
class Vec3;
}

namespace as {

class Context;
class ContextHandle;
class Executer;
class string;
class MemoryStream;
class Variable;
class Script;
class ScriptHandle;

// The game's own pointer to the proxy (0x710251c828): the context lookups read it, while
// AngelScript and the tick natives read AngelScript's as::g_Proxy (0x71024f9d60). Both point to
// the same as::ProxyAS.
extern IProxy* g_ProxyAS;

class Manager;
// The manager in use (0x710251c8f8).
extern Manager* g_Manager;

const s32 THREAD_COUNT = 32;
const s32 EXECUTER_COUNT = 3;
// The heap the manager allocates its threads and their stacks from.
const s32 SCRIPT_HEAP = 4;
// The number of context lists (createContext's `priority`).
const s32 PRIORITY_COUNT = 32;
const s32 CONTEXT_STACK_DEPTH = 16;

class Manager {
public:
    virtual ~Manager();

    // Stops the build threads and frees the scripts and contexts (0x71002f41d0). Not
    // decompiled yet.
    void finalize();

    // AngelScript's configuration groups, used once no script is being built (0x71002f6814,
    // 0x71002f68e0, 0x71002f69a4).
    void beginConfigGroup(const char* name);
    void endConfigGroup();
    void removeConfigGroup(const char* name);

    // Waits until no script is being built on the build threads.
    void waitForBuilds();

    // Runs a context until it waits or ends, then calls `onReturn` with it if it returned
    // (0x71002f5dcc). Unless `immediate`, a paused, held or suspended context does not run;
    // `checkSkip` applies the skip counter. -1 once the context has ended, else 0.
    s32 executeContext(Context* context, bool immediate,
                       const std::function<void(Context*)>& onReturn, bool checkSkip);
    // Runs the context `handle` names if it is running, then the contexts that took over from
    // one that ended (0x71002fd674); the other forms also read the function's return value.
    void executeContext(const ContextHandle& handle);
    void executeContext(const ContextHandle& handle, s32* result);
    void executeContext(const ContextHandle& handle, s32** result);
    void executeContext(const ContextHandle& handle, u32* result);
    void executeContext(const ContextHandle& handle, u32** result);
    void executeContext(const ContextHandle& handle, f32* result);
    void executeContext(const ContextHandle& handle, f32** result);
    void executeContext(const ContextHandle& handle, bool* result);
    void executeContext(const ContextHandle& handle, bool** result);
    void executeContext(const ContextHandle& handle, math::Vec3* result);
    void executeContext(const ContextHandle& handle, math::Vec3** result);
    void executeContext(const ContextHandle& handle, string* result);
    void executeContext(const ContextHandle& handle, string** result);
    // Runs the contexts flagged FLAG_INHERITED (0x71002fd674). Not decompiled yet.
    void executeInherited();

    // Stops a running context (0x71002fc1d0), it and the contexts it started (0x71002fce80),
    // or only the contexts it started (0x71002fd1bc). `runExit` lets the context's exit
    // function run if it has one. Stopping a context also stops the contexts it started with
    // run_brother, and hands the ones it started with run to its own parent.
    void stopContext(const ContextHandle& handle, bool runExit);
    // Runs the function exit() set for `context` (0x71002fc60c). Not decompiled yet.
    void runExitFunction(Context* context);
    void stopContextTree(const ContextHandle& handle, bool runExit);
    void stopChildren(const ContextHandle& handle, bool runExit);
    // Stops every context that runs a function of `script` (0x71002fcbdc), and those of every
    // script, or of every script that is not m_Persistent (0x71002fcd38).
    void stopScript(const ScriptHandle& script, bool runExit);
    void stopScripts(bool all);
    // The running context named `name` (0x71002fa070).
    ContextHandle findContext(const char* name);

    // The function `decl` of `script`, looked up first in `caller` (the script of the context
    // that asks) when it is given (0x71002fa194). Not decompiled yet.
    asIScriptFunction* findFunction(Script* script, const char* decl, Script* caller, bool global);
    // The loaded script named `name` (0x71002f7cf4). Not decompiled yet.
    ScriptHandle findScript(const char* name);
    // The loaded script whose file is `path` (0x71002f7e2c).
    ScriptHandle findScriptByPath(const char* path);
    // Starts a context running `decl` of `script` (named `name`) in list `priority`, with run
    // control `runCtrl` and CREATE_* flags (0x71002fb52c). Not decompiled yet.
    // Lets the script's functions be found from every other script, or not (0x71002f98b4). Not
    // decompiled yet.
    void setGlobalSearch(Script* script, bool global);
    // The same after marking every script to be visited (0x71002f7dcc).
    void setGlobalSearch(const ScriptHandle& script, bool global);
    ContextHandle createContext(const char* name, const ScriptHandle& script, const char* decl,
                                s32 priority, s32 runCtrl, u32 flags);
    // The same for the script function `func` (its declaration `decl`) (0x71002fbc34). Not
    // decompiled yet.
    ContextHandle createContext(const char* name, const ScriptHandle& script, const char* decl,
                                asIScriptFunction* func, s32 priority, s32 runCtrl, u32 flags);
    // One frame of the scripts: runs every running context (0x71002f642c), then the late ones
    // and the clean-up (0x71002f6638). Not decompiled yet.
    void update();
    void updateEnd();

    // The context the calling thread is executing, or null outside a script. The AngelScript
    // context's custom pointer holds its as::Context.
    Context* getCurrentContext() {
        if (g_ProxyAS == nullptr) {
            return nullptr;
        }
        // FAKE: the index is used zero-extended (uxtw), so the game's IProxy::GetThreadIndex
        // probably returns an unsigned int; lib/angelscript's as_proxy.h declares int.
        u32 thread = g_ProxyAS->GetThreadIndex();
        asIScriptContext* context = m_CurrentContexts[thread];
        if (context == nullptr) {
            return nullptr;
        }
        return static_cast<Context*>(context->GetCustomPointer());
    }

    // Makes `context` the calling thread's current context, keeping the one it replaces, and
    // goes back to that one.
    static void pushContext(Context* context);
    static void popContext() {
        // FAKE: as in getCurrentContext.
        u32 thread = g_ProxyAS->GetThreadIndex();
        g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]] = nullptr;
        g_Manager->m_ContextDepths[thread]--;
        g_Manager->m_CurrentContexts[thread] =
            g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]];
    }

    // The same without the null checks: only valid while the thread runs a script.
    Context* getRunningContext() {
        // FAKE: as in getCurrentContext.
        u32 thread = g_ProxyAS->GetThreadIndex();
        return static_cast<Context*>(m_CurrentContexts[thread]->GetCustomPointer());
    }

    u8 pad_8[0x10 - 0x8];
    // The loaded scripts (linked by Script::m_Next).
    Script* m_Scripts;
    // The running contexts of each priority (linked by Context::m_Next).
    Context* m_ContextLists[PRIORITY_COUNT];
    u8 pad_118[0x120 - 0x118];
    asIScriptContext* m_ContextStacks[THREAD_COUNT][CONTEXT_STACK_DEPTH];
    asIScriptContext* m_CurrentContexts[THREAD_COUNT];
    s32 m_ContextDepths[THREAD_COUNT];
    u8 pad_12a0[0x12a4 - 0x12a0];
    // The run control value of the current frame (contexts copy it in update_run_ctrl).
    s32 m_FrameRunCtrl;
    u8 pad_12a8[0x12b9 - 0x12a8];
    // Whether a script is being built, and whether scripts are built on their own thread.
    bool m_Building;
    bool m_ThreadBuild;
    u8 pad_12bb[0x12bd - 0x12bb];
    // Set while a script's imported functions are bound: no context runs meanwhile.
    bool m_ExecuteBlocked;
    u8 pad_12be[0x12c0 - 0x12be];
    // The lock of the script list, of the engine's module calls, of AngelScript (taken through
    // as::ProxyAS::Lock), and one that nothing in main takes. All four are recursive.
    nn::os::Mutex m_ScriptMutex;
    nn::os::Mutex m_EngineMutex;
    nn::os::Mutex m_ProxyMutex;
    nn::os::Mutex m_UnusedMutex;
    u8 pad_1340[0x1348 - 0x1340];
    // The threads that run contexts, one per core.
    Executer* m_Executers[EXECUTER_COUNT];
    // The pools the scripts, contexts and variables are allocated from.
    FastAlloc<MemoryStream, 0> m_StreamAlloc;
    FastAlloc<Script, 0> m_ScriptAlloc;
    FastAlloc<Context, 0> m_ContextAlloc;
    FastAlloc<Variable, 0> m_VariableAlloc;
    u8 pad_1480[0x1490 - 0x1480];
};

// The number of manager updates (0x710251c86c), which set_skip_counter's counter counts. Defined
// with the update (0x71002f5794), not decompiled yet; hidden, as main reaches it directly.
extern __attribute__((visibility("hidden"))) u32 g_UpdateCount;
// Set while a manager exists (0x710251c8f0).
extern bool g_ManagerExists;

}  // namespace as
