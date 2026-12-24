#pragma once

// The game's script manager (RTTI class as::Manager): it owns the AngelScript engine, the compiled
// scripts and the as::Context objects that run them. One is created at start-up, which also installs
// as::ProxyAS as the AngelScript proxy (as::g_Proxy).
//
// Every thread that runs scripts has an index (as::IProxy::GetThreadIndex). For each thread the manager
// keeps the AngelScript context it is executing, and a stack of the contexts it was executing before a
// nested call.

#include "angelscript.h"
#include "as_proxy.h"
#include <functional>
#include <string>

#include "as/executer.h"
#include "as/fast_alloc.h"
#include "as/handle.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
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

// The game's own pointer to the proxy: the context lookups read it, while AngelScript and the tick
// natives read AngelScript's as::g_Proxy. Both point to the same as::ProxyAS.
extern IProxy* g_ProxyAS;

class Manager;
// The manager in use.
extern Manager* g_Manager;

const s32 THREAD_COUNT = 32;
const s32 EXECUTER_COUNT = 3;
// The heap the manager allocates its threads and their stacks from.
const s32 SCRIPT_HEAP = 4;
// The number of context lists (createContext's `priority`).
const s32 PRIORITY_COUNT = 32;
const s32 CONTEXT_STACK_DEPTH = 16;

// createContext's `flags`. The names are invented.
const u64 CONTEXT_LATE = 1;         // a late context (Context::FLAG_LATE)
const u64 CONTEXT_MAIN_THREAD = 2;  // stays on the main thread (no Context::FLAG_MULTI_THREAD)

class Manager {
public:
    /** The members cleared, the mutexes and pools made; g_ManagerExists is set. */
    Manager();
    virtual ~Manager();

    /** Makes the manager and its proxy, installs them and initializes the manager. */
    static void create();
    /**
     * Makes the pools and the engine, registers the script API and starts the build thread and the
     * executers.
     */
    void initialize();
    /**
     * The frame's late contexts, run as updateThreaded runs the others, then the clean-up of
     * updateEnd ("g_AS->postMain").
     */
    void postMain();
    /** Loads a precompiled script file and the scripts it imports at once. */
    ScriptHandle loadPrecompiledScript(const char* path, bool persistent, bool globalSearch);
    /**
     * createContext for the method `decl` of the script class `type` in namespace `ns`, run on `object`, and the
     * same for a context that is named `name` as it is (see createNamedContext).
     */
    ContextHandle createMethodContext(const char* name, const ScriptHandle& script, void* object,
                                      const char* ns, const char* type, const char* decl,
                                      s32 priority, s32 runCtrl, u64 flags);
    ContextHandle createNamedMethodContext(const char* name, const ScriptHandle& script, void* object,
                                           const char* ns, const char* type, const char* decl,
                                           s32 priority, s32 runCtrl, u64 flags);
    /**
     * The parts the createContext forms share: newContext sets up `context` for the script `owner`, named `name`
     * (with its address appended when `serial`) in list `priority`, and is false when the script has no module;
     * startContext starts it running `func`, on `object` for a method.
     */
    bool newContext(Context* context, const ContextHandle& handle, const char* name, Script* owner,
                    s32 priority, bool serial);
    ContextHandle startContext(Context* context, const ContextHandle& handle, asIScriptFunction* func,
                               void* object, bool method, s32 runCtrl, u64 flags);
    /** Releases a new script whose file did not load. */
    void freeScript(Script* script);

    /** Stops the build threads and frees the scripts and contexts. */
    void finalize();

    /**
     * AngelScript's configuration groups: what is registered between beginConfigGroup and endConfigGroup can be
     * taken out of the engine again by the group's name. All three wait until no script is being built.
     */
    void beginConfigGroup(const char* name);
    void endConfigGroup();
    void removeConfigGroup(const char* name);

    /** Waits until no script is being built on the build threads. */
    void waitForBuilds();

    /**
     * Runs a context until it waits or ends, then calls `onReturn` with it if it returned. Unless
     * `immediate`, a paused, held or suspended context does not run; `checkSkip` applies the skip
     * counter. -1 once the context has ended, else 0.
     */
    s32 executeContext(Context* context, bool immediate,
                       const std::function<void(Context*)>& onReturn, bool checkSkip);
    /**
     * Runs the context `handle` names if it is running, then the contexts that took over from one
     * that ended; the other forms also read the function's return value.
     */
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
    /** Runs the contexts flagged FLAG_INHERITED. */
    void executeInherited();

    /**
     * Stops a running context. `runExit` lets the context's exit function run if it has one. The contexts it
     * started with run_brother stop too; those it started with run go on, with its own parent as theirs.
     */
    void stopContext(const ContextHandle& handle, bool runExit);
    /** Runs the function exit() set for `context`. */
    void runExitFunction(Context* context);
    /** Stops a context and those it started. */
    void stopContextTree(const ContextHandle& handle, bool runExit);
    /** Stops the contexts that a context started, but not the context itself. */
    void stopChildren(const ContextHandle& handle, bool runExit);
    /** Stops every context that runs a function of `script`. */
    void stopScript(const ScriptHandle& script, bool runExit);
    /** Stops the contexts of every script, those of the persistent scripts only with `all`. */
    void stopScripts(bool all);
    /** The running context named `name`. */
    ContextHandle findContext(const char* name);

    /**
     * The function `decl` of `script`, looked up first in `caller` (the script of the context that
     * asks) when it is given.
     */
    asIScriptFunction* findFunction(Script* script, const char* decl, Script* caller, bool global);
    /** The function `decl` of the script `script` names. */
    asIScriptFunction* findFunction(const ScriptHandle& script, const char* decl);
    /** The method `decl` of the class `type` in namespace `ns` of `script`. */
    asIScriptFunction* findMethod(Script* script, const char* ns, const char* type, const char* decl);
    /** The same in the script `script` names. */
    asIScriptFunction* findMethod(const ScriptHandle& script, const char* ns, const char* type,
                                  const char* decl);
    /**
     * The module of `script` (or of the scripts it can see) that declares the class `type` of
     * namespace `ns` with the method `decl`, or null (src/as/context.cpp). The name is invented.
     */
    asIScriptModule* findClassModule(Script* script, const char* ns, const char* type,
                                     const char* decl);
    /** The loaded script named `name`. */
    ScriptHandle findScript(const char* name);
    /** The loaded script whose file is `path`. */
    ScriptHandle findScriptByPath(const char* path);
    /**
     * Lets the functions of `script` and of the scripts it imports be found from every other script, or not
     * (m_GlobalSearch). Only the scripts still marked with m_SearchChanged are visited.
     */
    void setGlobalSearch(Script* script, bool global);
    /** The same for the script `script` names, after marking every script. */
    void setGlobalSearch(const ScriptHandle& script, bool global);
    /**
     * Starts a context running the function `decl` of `script` in the list `priority`, named `name` with its address
     * appended. `runCtrl` says which run control bits hold it (AS_RUNCTRL_* in src/as/variable_api.cpp;
     * wld::fld::RUN_CTRL_SYSTEM is never set in a frame's value, so nothing holds the context). `flags` are
     * CONTEXT_LATE and CONTEXT_MAIN_THREAD.
     */
    ContextHandle createContext(const char* name, const ScriptHandle& script, const char* decl,
                                s32 priority, s32 runCtrl, u64 flags);
    /** The same for the script function `func` (its declaration `decl`). */
    ContextHandle createContext(const char* name, const ScriptHandle& script, const char* decl,
                                asIScriptFunction* func, s32 priority, s32 runCtrl, u64 flags);
    /**
     * The same as the first form, but the context is named `name` as it is (its address is not appended), and
     * nothing is made when a context of that name runs already.
     */
    ContextHandle createNamedContext(const char* name, const ScriptHandle& script, const char* decl,
                                     s32 priority, s32 runCtrl, u64 flags);
    /** One frame of the scripts on the calling thread: runs every running context but the late ones. */
    void update();
    /** Runs the late contexts of the frame, then frees the ended contexts and the scripts nothing uses. */
    void updateEnd();
    /** The same as update, with the contexts flagged FLAG_MULTI_THREAD handed to the executer threads. */
    void updateThreaded();
    /** Loads the script's file and the scripts it imports; false while one is still loading. */
    bool loadScript(const ScriptHandle& script);
    /** loadScript for the frame updates. */
    // FAKE: the handle is passed by value only because that gives it a place of its own on the stack.
    bool load(ScriptHandle script) { return loadScript(script); }
    /**
     * Builds a loaded script's module and binds its imports; false if it is not ready, or left for a
     * later frame. `force` builds it whatever the frame's count is.
     */
    bool buildScript(const ScriptHandle& script, bool force);
    /** The first step of buildScript: makes the script's module from its source or byte code. */
    bool compileScript(Script* script);
    /** The second step: connects the functions the script imports; false when one of them is missing. */
    bool bindScript(Script* script);
    /** Drops one use of the script; the last one stops its contexts. */
    void releaseScript(const ScriptHandle& script);
    /**
     * The script of the precompiled file `path`, loaded on the loading thread if it is not yet; `persistent` and
     * `globalSearch` are the new script's m_Persistent and m_GlobalSearch.
     */
    ScriptHandle loadScriptFile(const char* path, bool persistent, bool globalSearch);
    /**
     * The script of the file `path`: a ".bin" file is precompiled code (loadScriptFile), any other a source
     * script. openScriptNow loads the file before it returns.
     */
    ScriptHandle openScript(const char* path, bool persistent, bool globalSearch);
    ScriptHandle openScriptNow(const char* path, bool persistent, bool globalSearch);
    /** Frees an ended context, after the contexts it started; false if it is not in its list. */
    bool destroyContext(Context* context);
    /** Unloads a script nothing uses any more. */
    void destroyScript(Script* script);
    /** Releases and unloads every script. */
    void destroyScripts();

    /** Hands the context to an executer thread that runs nothing; false if all three are busy. */
    bool dispatch(Context* context);
    /** Whether an executer thread still runs a context. */
    bool isExecuting() {
        for (s32 i = 0; i < EXECUTER_COUNT; i++) {
            if (m_Executers[i]->m_Context != nullptr) {
                return true;
            }
        }
        return false;
    }

    /**
     * The context the calling thread is executing, or null outside a script. The AngelScript
     * context's custom pointer holds its as::Context.
     */
    // FAKE: always_inline: the original has a copy at every use.
    __attribute__((always_inline)) Context* getCurrentContext() {
        if (g_ProxyAS == nullptr) {
            return nullptr;
        }
        // FAKE: the index is taken as unsigned, here and below. Guess: the game's IProxy::GetThreadIndex returns
        // an unsigned int; lib/angelscript's as_proxy.h declares int.
        u32 thread = g_ProxyAS->GetThreadIndex();
        asIScriptContext* context = m_CurrentContexts[thread];
        if (context == nullptr) {
            return nullptr;
        }
        return static_cast<Context*>(context->GetCustomPointer());
    }

    /**
     * Makes `context` the calling thread's current context, keeping the one it replaces, and
     * goes back to that one.
     */
    static void pushContext(Context* context);
    static void popContext() {
        // FAKE: the index is taken as unsigned (see getCurrentContext).
        u32 thread = g_ProxyAS->GetThreadIndex();
        g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]] = nullptr;
        g_Manager->m_ContextDepths[thread]--;
        asIScriptContext*& top =
            g_Manager->m_ContextStacks[thread][g_Manager->m_ContextDepths[thread]];
        asIScriptContext*& current = g_Manager->m_CurrentContexts[thread];
        current = top;
    }

    /** The same without the null checks: only valid while the thread runs a script. */
    Context* getRunningContext() {
        // FAKE: the index is taken as unsigned (see getCurrentContext).
        u32 thread = g_ProxyAS->GetThreadIndex();
        return static_cast<Context*>(m_CurrentContexts[thread]->GetCustomPointer());
    }

    // Set once initialize has run.
    bool m_Initialized;
    // While set, a deferred script is reported as built without building it.
    bool m_BuildSuspended;
    u8 pad_a[0x10 - 0xa];
    // The loaded scripts (linked by Script::m_Next).
    Script* m_Scripts;
    // The running contexts of each priority (linked by Context::m_Next).
    Context* m_ContextLists[PRIORITY_COUNT];
    // The numbers of scripts and contexts, counted at the start of a frame.
    s32 m_ScriptCount;
    s32 m_ContextCount;
    asIScriptContext* m_ContextStacks[THREAD_COUNT][CONTEXT_STACK_DEPTH];
    asIScriptContext* m_CurrentContexts[THREAD_COUNT];
    s32 m_ContextDepths[THREAD_COUNT];
    // Only cleared.
    bool reserved_12a0;
    u8 pad_12a1[0x12a4 - 0x12a1];
    // The run control value of the current frame (contexts copy it in update_run_ctrl).
    s32 m_FrameRunCtrl;
    // The build thread ("AS_Build") and its stack; m_BuildExit ends it.
    nn::os::ThreadType* m_BuildThread;
    void* m_BuildStack;
    volatile bool m_BuildExit;
    // Whether a script is being built, and whether scripts are built on their own thread.
    volatile bool m_Building;
    volatile bool m_ThreadBuild;
    // Requests to turn m_ThreadBuild on and off, applied by updateThreaded once no script is
    // being built.
    volatile bool m_ThreadBuildOn;
    bool m_ThreadBuildOff;
    // Set while a script's imported functions are bound: no context runs meanwhile.
    volatile bool m_ExecuteBlocked;
    u8 pad_12be[0x12c0 - 0x12be];
    // The locks of the script list, of the engine's module calls, of AngelScript (taken through
    // as::ProxyAS::Lock), and one that nothing takes. All four are recursive.
    nn::os::Mutex m_ScriptMutex;
    nn::os::Mutex m_EngineMutex;
    nn::os::Mutex m_ProxyMutex;
    nn::os::Mutex m_UnusedMutex;
    // Picks the flag of the garbage collection updateThreaded runs: a full cycle, or one step.
    bool m_FullGarbageCollect;
    u8 pad_1341[0x1348 - 0x1341];
    // The threads that run contexts, one per core.
    Executer* m_Executers[EXECUTER_COUNT];
    // The pools the scripts, contexts and variables are allocated from.
    FastAlloc<MemoryStream, 0> m_StreamAlloc;
    FastAlloc<Script, 0> m_ScriptAlloc;
    FastAlloc<Context, 0> m_ContextAlloc;
    FastAlloc<Variable, 0> m_VariableAlloc;
    // The time spent compiling scripts and binding their imports, in the unit of
    // IProxy::GetMilliSeconds (compileScript).
    s32 m_CompileTime;
    s32 m_BindTime;
    // The time spent discarding modules, in the unit of IProxy::GetMilliSeconds.
    s32 m_DiscardTime;
    u8 pad_148c[0x1490 - 0x148c];
};

inline bool Manager::dispatch(Context* context) {
    for (s32 i = EXECUTER_COUNT - 1; i >= 0; i--) {
        if (m_Executers[i]->m_Context == nullptr) {
            m_Executers[i]->m_Context = context;
            m_Executers[i]->m_Event.Signal();
            return true;
        }
    }
    return false;
}

// The number of manager updates, which set_skip_counter's counter counts.
// Kept (possibly original): hidden visibility, here and below: other files reach it directly.
extern __attribute__((visibility("hidden"))) volatile u32 g_UpdateCount;
// The number of scripts built since the frame started: the build stops at two a frame.
// Kept (possibly original): hidden visibility.
extern __attribute__((visibility("hidden"))) s32 g_FrameBuildCount;
// Set while a manager exists.
extern bool g_ManagerExists;
// The manager as start-up keeps it (Manager::create sets it with g_Manager).
extern Manager* g_Instance;

/**
 * The name of the script file `path`: the file name without its directory and extension, or "dummy" when
 * nothing is left.
 */
std::string GetScriptName(const char* path);

}  // namespace as
