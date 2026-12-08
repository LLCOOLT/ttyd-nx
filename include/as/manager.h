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
    // The members cleared, the mutexes and pools made; g_ManagerExists is set (0x71002f468c).
    Manager();
    virtual ~Manager();

    // Makes the manager and its proxy, installs them and initializes the manager (0x71002f3700).
    static void create();
    // Makes the pools and the engine, registers the script API and starts the build thread and
    // the executers (0x71002f37bc).
    void initialize();
    // The frame's late contexts, run as updateThreaded runs the others, then the clean-up of
    // updateEnd ("g_AS->postMain", 0x71002f619c).
    void postMain();
    // Loads a precompiled script file and the scripts it imports at once (0x71002f71ac).
    ScriptHandle loadPrecompiledScript(const char* path, bool persistent, bool globalSearch);
    // createContext for the method `decl` of the class `type` in namespace `ns` (0x71002fae1c),
    // and the same that first looks for a context named `name` (0x71002fa434). `object` is
    // passed on but not read here.
    ContextHandle createMethodContext(const char* name, const ScriptHandle& script, void* object,
                                      const char* ns, const char* type, const char* decl,
                                      s32 priority, s32 runCtrl, u32 flags);
    ContextHandle createNamedMethodContext(const char* name, const ScriptHandle& script, void* object,
                                           const char* ns, const char* type, const char* decl,
                                           s32 priority, s32 runCtrl, u32 flags);
    // The parts every createContext form shares (inline): a context of `owner` named `name`
    // (with its address appended when `serial`) in list `priority`, null when the script has no
    // module; and the start of `context` running `func`, on `object` for a method.
    Context* newContext(const char* name, Script* owner, s32 priority, bool serial);
    ContextHandle startContext(Context* context, asIScriptFunction* func, void* object, bool method,
                               s32 runCtrl, u32 flags);
    // The parts the script loaders share (inline): a script already loaded for `path`, a new
    // one with its file, its entry in the list, and its release when its file did not load.
    bool useLoadedScript(const char* name, const char* path, bool globalSearch, ScriptHandle* result);
    Script* newScript(const char* name, const char* path, bool persistent);
    void addScript(Script* script, bool globalSearch);
    void freeScript(Script* script);
    // The same search as findMethod (0x71002fd368; run's lookup).
    asIScriptFunction* findImportedMethod(Script* script, const char* ns, const char* type,
                                          const char* decl);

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
    // The function `decl` of the script `script` names (inline: include/wld/fld/find_function.h).
    asIScriptFunction* findFunction(const ScriptHandle& script, const char* decl);
    // The method `decl` of the class `type` in namespace `ns` of `script` (0x71002fab70). Not
    // decompiled yet.
    asIScriptFunction* findMethod(Script* script, const char* ns, const char* type, const char* decl);
    // The same in the script `script` names (inline: include/wld/fld/find_function.h).
    asIScriptFunction* findMethod(const ScriptHandle& script, const char* ns, const char* type,
                                  const char* decl);
    // The module of `script` (or of the scripts it can see) that declares the class `type` of
    // namespace `ns` with the method `decl`, or null (0x71002fd368). Not decompiled yet; the
    // name is invented.
    asIScriptModule* findClassModule(Script* script, const char* ns, const char* type,
                                     const char* decl);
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
                                s32 priority, s32 runCtrl, u64 flags);
    // The same for the script function `func` (its declaration `decl`) (0x71002fbc34). Not
    // decompiled yet.
    ContextHandle createContext(const char* name, const ScriptHandle& script, const char* decl,
                                asIScriptFunction* func, s32 priority, s32 runCtrl, u32 flags);
    // The same for the method `decl` of the class `type` (namespace `ns`), called on `object`
    // (0x71002fae1c). Not decompiled yet; the name is invented.
    ContextHandle createMethodContext(const char* name, const ScriptHandle& script, void* object,
                                      const char* ns, const char* type, const char* decl,
                                      s32 priority, s32 runCtrl, u64 flags);
    // The same as the first form, but the context is named `name` as it is (no serial number is
    // appended) and a context of that name is looked up first (0x71002f9978). Not decompiled yet.
    ContextHandle createNamedContext(const char* name, const ScriptHandle& script, const char* decl,
                                     s32 priority, s32 runCtrl, u32 flags);
    // One frame of the scripts: runs every running context (0x71002f642c), then the late ones
    // and the clean-up (0x71002f6638). Not decompiled yet.
    void update();
    void updateEnd();
    // The same frame with the contexts flagged FLAG_MULTI_THREAD handed to the executer threads
    // (0x71002f5794).
    void updateThreaded();
    // Loads the script's file and the scripts it imports; false while one is still loading
    // (0x71002f5af8).
    bool loadScript(const ScriptHandle& script);
    // FAKE: the same with the handle passed by value. The frame updates build their handle in
    // a stack slot of its own, which they do not share with their later temporaries: an
    // argument passed by value is the temporary clang gives no lifetime (docs/FAKES.md).
    bool load(ScriptHandle script) { return loadScript(script); }
    // Builds a loaded script's module and binds its imports; false if it is not ready, or left
    // for a later frame (0x71002f8c90). `force` builds it whatever the frame's count is.
    bool buildScript(const ScriptHandle& script, bool force);
    // The two steps of buildScript (0x71002f8e00, 0x71002f938c).
    bool compileScript(Script* script);
    bool bindScript(Script* script);
    // Drops one use of the script; the last one stops its contexts (0x71002f9508).
    void releaseScript(const ScriptHandle& script);
    // The script of the file `path`, loaded if it is not yet; `persistent` and `globalSearch`
    // are the new script's m_Persistent and m_GlobalSearch (0x71002f85c8).
    ScriptHandle loadScriptFile(const char* path, bool persistent, bool globalSearch);
    // The script named `path`: a ".bin" path goes to loadScriptFile, any other is looked up by
    // name first (0x71002f7f04; not decompiled yet). openScriptNow (0x71002f6a70) loads the file
    // before it returns.
    ScriptHandle openScript(const char* path, bool persistent, bool globalSearch);
    ScriptHandle openScriptNow(const char* path, bool persistent, bool globalSearch);
    // Frees an ended context, after the contexts it started; false if it is not in its list
    // (0x71002f5028).
    bool destroyContext(Context* context);
    // Unloads a script nothing uses any more (0x71002f550c).
    void destroyScript(Script* script);
    // Releases and unloads every script (0x71002f9648, not decompiled yet).
    void destroyScripts();

    // Hands the context to an executer thread that runs nothing; false if all three are busy.
    bool dispatch(Context* context);
    // Whether an executer thread still runs a context.
    bool isExecuting() {
        for (s32 i = 0; i < EXECUTER_COUNT; i++) {
            if (m_Executers[i]->m_Context != nullptr) {
                return true;
            }
        }
        return false;
    }

    // The context the calling thread is executing, or null outside a script. The AngelScript
    // context's custom pointer holds its as::Context.
    // FAKE: always_inline (docs/FAKES.md). main inlines it into Context::current() everywhere; a
    // unit with a few cold current() calls makes clang defer that inlining (its inline cost
    // "increases the cost of inlining current in other contexts"), and the natives lose the null
    // tests of the lookup.
    __attribute__((always_inline)) Context* getCurrentContext() {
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
    bool m_Unk12a0;
    u8 pad_12a1[0x12a4 - 0x12a1];
    // The run control value of the current frame (contexts copy it in update_run_ctrl).
    s32 m_FrameRunCtrl;
    // The build thread ("AS_Build") and its stack; m_BuildExit ends it.
    nn::os::ThreadType* m_BuildThread;
    void* m_BuildStack;
    volatile bool m_BuildExit;
    // Whether a script is being built, and whether scripts are built on their own thread.
    // Volatile: main reads it again for each test (updateEnd), as a flag the build thread sets.
    volatile bool m_Building;
    volatile bool m_ThreadBuild;
    // Requests to turn m_ThreadBuild on and off, applied by updateThreaded once no script is
    // being built.
    volatile bool m_ThreadBuildOn;
    bool m_ThreadBuildOff;
    // Set while a script's imported functions are bound: no context runs meanwhile.
    volatile bool m_ExecuteBlocked;
    u8 pad_12be[0x12c0 - 0x12be];
    // The lock of the script list, of the engine's module calls, of AngelScript (taken through
    // as::ProxyAS::Lock), and one that nothing in main takes. All four are recursive.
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

// The number of manager updates (0x710251c86c), which set_skip_counter's counter counts. Defined
// with the update (0x71002f5794), not decompiled yet; hidden, as main reaches it directly.
extern __attribute__((visibility("hidden"))) volatile u32 g_UpdateCount;
// The number of scripts built since the frame started (0x710251c868): the build (0x71002f8c90)
// stops at two a frame.
extern __attribute__((visibility("hidden"))) s32 g_FrameBuildCount;
// Set while a manager exists (0x710251c8f0).
extern bool g_ManagerExists;
// The manager as start-up keeps it (0x710251c860; Manager::create sets it with g_Manager).
extern Manager* g_Instance;

// The name of the script file `path`: the file name without its directory and extension, or
// "dummy" when nothing is left (0x71002f7a90).
std::string GetScriptName(const char* path);

}  // namespace as
