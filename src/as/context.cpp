// The script manager (as::Manager), its handle table entries (as::HandlePtr) and its globals.

#include "as/context.h"

#include "../add_on/scriptany/scriptany.h"
#include "../add_on/scriptarray/scriptarray.h"
#include "../add_on/scriptstdstring/scriptstdstring.h"
#include "../add_on/weakref/weakref.h"

#include <stdio.h>
#include <string.h>
#include <string>

#include "as/executer.h"
#include "as/file.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/memory.h"
#include "as/memory_stream.h"
#include "as/proxy.h"
#include "as/register.h"
#include "as/script_builder.h"
#include "as/script.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/os/os_ThreadLocalStorage.h"

namespace as {

IProxy* g_ProxyAS;

namespace {
/** A variable holding the int 0. */
Variable s_ZeroVariable(0);
}  // namespace

// FAKE: Variable::reset is defined in this file, the first of the link that emits Variable's
// destructors: their copies of this file are the ones the link keeps, and the deleting destructor only
// matches when reset() is inlined at compile time. The destructors of Script, Context and HandlePtr are
// in context_work.cpp, where reset() is a call at compile time.
void Variable::reset() {
    clear();
}

Manager* g_Manager;
bool g_ManagerExists;
s32 g_FrameBuildCount;
volatile u32 g_UpdateCount;

/**
 * The engine's message callback, which executeContext also calls for an exception. A message
 * about a script with source that a script runs reads the source; nothing uses it in the
 * release build.
 */
static void MessageCallback(const asSMessageInfo* msg) {
    if (Context::current() == nullptr) {
        return;
    }
    s32 row = msg->row;
    Script* script = g_Manager->findScript(msg->section).get();
    if (script != nullptr && !script->m_Precompiled && row < 0x4000) {
        script->m_File->getData();
    }
}

Manager::~Manager() {
    finalize();
    g_ManagerExists = false;
}

// FAKE: noinline keeps ThinLTO from importing it into its callers, whose code changes once they can see
// it (search_function); main's callers were not affected.
__attribute__((noinline)) ScriptHandle Manager::findScript(const char* name) {
    if (name != nullptr && name[0] != '\0') {
        m_ScriptMutex.Lock();
        for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                m_ScriptMutex.Unlock();
                return ScriptHandle(script);
            }
        }
        m_ScriptMutex.Unlock();
    }
    return ScriptHandle();
}

/** The loaded script whose file is `path`. */
// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) ScriptHandle Manager::findScriptByPath(const char* path) {
    if (path != nullptr && path[0] != '\0') {
        m_ScriptMutex.Lock();
        for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Path, path) == 0) {
                m_ScriptMutex.Unlock();
                return ScriptHandle(script);
            }
        }
        m_ScriptMutex.Unlock();
    }
    return ScriptHandle();
}

/**
 * Starts a context running `decl` of `script` (named `name`) in list `priority`, with run control
 * `runCtrl` and CREATE_* flags. Lets the script's functions be found from every other script, or not.
 */
void Manager::setGlobalSearch(const ScriptHandle& script, bool global) {
    for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
        other->m_SearchChanged = true;
    }
    // FAKE: keeps the entry's reload one load after the loop, on both ways into it. Without the asm,
    // GVN takes the caller's earlier value when the script list is empty (the inlined copies in the
    // script loaders).
    FAKE_BARRIER_VOLATILE();
    setGlobalSearch(script.get(), global);
}

/**
 * Starts a context running `decl` of `script` (named `name`) in list `priority`, with run control
 * `runCtrl` and CREATE_* flags. Lets the script's functions be found from every other script, or not.
 */
void Manager::setGlobalSearch(Script* script, bool global) {
    if (script == nullptr || !script->m_SearchChanged) {
        return;
    }
    script->m_SearchChanged = false;
    script->m_GlobalSearch = global;
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        setGlobalSearch(script->m_Imports[i].get(), global);
    }
}

/** Waits until no script is being built on the build threads. */
inline void Manager::waitForBuilds() {
    if (m_ThreadBuild) {
        m_ScriptMutex.Lock();
        bool building = false;
        do {
            if (building) {
                m_ScriptMutex.Unlock();
                g_ProxyAS->Sleep(1);
                m_ScriptMutex.Lock();
            }
            building = false;
            for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
                if (script->m_BuildState < 1) {
                    building = true;
                    break;
                }
            }
        } while (building);
        m_ScriptMutex.Unlock();
    }
}

/** AngelScript's configuration groups, used once no script is being built. */
void Manager::beginConfigGroup(const char* name) {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->BeginConfigGroup(name);
    m_EngineMutex.Unlock();
}

/** Ends the group of registrations beginConfigGroup started. */
void Manager::endConfigGroup() {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->EndConfigGroup();
    m_EngineMutex.Unlock();
}

/** Takes the registrations of the group `name` out of the engine again. */
void Manager::removeConfigGroup(const char* name) {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->RemoveConfigGroup(name);
    m_EngineMutex.Unlock();
}

/**
 * Runs a context until it waits or ends, then calls `onReturn` with it if it returned. Unless `immediate`,
 * a paused, held or suspended context does not run; `checkSkip` applies the skip counter. -1 once the
 * context has ended, else 0.
 */
s32 Manager::executeContext(Context* context, bool immediate,
                            const std::function<void(Context*)>& onReturn, bool checkSkip) {
    if (!immediate) {
        if (context->m_State == Context::STATE_RUNNING) {
            if (context->m_PauseCount != 0) {
                return 0;
            }
            if ((context->m_RunCtrl & context->m_FrameRunCtrl) != 0) {
                return 0;
            }
            if ((context->m_RunCtrl & context->m_HeldRunCtrl) != 0) {
                return 0;
            }
            if ((context->m_Flags & Context::FLAG_HOLD) != 0) {
                return 0;
            }
        }
        if ((context->m_Flags & Context::FLAG_SUSPENDED) != 0) {
            return 0;
        }
        if ((context->m_Flags & Context::FLAG_STEP) != 0) {
            if ((context->m_Flags & Context::FLAG_STEP_ONCE) == 0) {
                return 0;
            }
            context->m_Flags &= ~Context::FLAG_STEP_ONCE;
        }
    }
    if (m_ExecuteBlocked) {
        return 0;
    }
    if (checkSkip) {
        if (context->m_SkipMask != 0 &&
            (g_UpdateCount & context->m_SkipMask) != context->m_SkipCounter) {
            return 0;
        }
        context->m_SkipCounter = 0;
        context->m_SkipMask = 0;
    }

    pushContext(context);
    context->m_ExecuteTick = g_ProxyAS->GetTick();
    context->m_ScriptContext->SetCustomInt(NATIVE_DONE);
    context->m_Flags |= Context::FLAG_EXECUTED | Context::FLAG_EXECUTING;
    s32 status = context->m_ScriptContext->Execute();
    context->m_Flags &= ~Context::FLAG_EXECUTING;

    s32 result;
    if (status == asEXECUTION_EXCEPTION) {
        char message[0x100];
        char path[0x100];
        asSMessageInfo info;
        info.type = asMSGTYPE_ERROR;
        const char* section;
        info.row = context->m_ScriptContext->GetExceptionLineNumber(&info.col, &section);
        sprintf(path, "script/%s", section);
        info.section = path;
        sprintf(message, "Exception...%s", context->m_ScriptContext->GetExceptionString());
        info.message = message;
        MessageCallback(&info);
    } else if (status == asEXECUTION_ABORTED) {
    } else if (status == asEXECUTION_FINISHED) {
        if (onReturn) {
            onReturn(context);
        }
    } else {
        result = 0;
        goto end;
    }
    context->m_State = Context::STATE_ENDED;
    context->m_AbortHandler = nullptr;
    result = -1;

end:
    context->m_ExecuteTicks = g_ProxyAS->GetTick() - context->m_ExecuteTick;
    popContext();
    return result;
}

/**
 * One frame of the scripts: runs every running context, then the late ones and the clean-up.
 */
void Manager::update() {
    g_FrameBuildCount = 0;
    m_ScriptMutex.Lock();
    m_ScriptCount = 0;
    for (Script* script = m_Scripts; script != nullptr;) {
        script = script->m_Next;
        m_ScriptCount++;
    }
    m_ScriptMutex.Unlock();

    m_ScriptMutex.Lock();
    for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
        if (!script->isLoaded()) {
            load(ScriptHandle(script));
        }
    }
    m_ScriptMutex.Unlock();

    m_ScriptMutex.Lock();
    m_ContextCount = 0;
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        for (Context* context = m_ContextLists[i]; context != nullptr;) {
            context->m_Flags &= ~Context::FLAG_EXECUTED;
            context = context->m_Next;
            m_ContextCount++;
        }
    }
    m_ScriptMutex.Unlock();

    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if ((context->m_Flags & (Context::FLAG_EXECUTED | Context::FLAG_LATE)) == 0 &&
                context->m_State == Context::STATE_RUNNING) {
                m_ScriptMutex.Unlock();
                context->m_Flags &= ~Context::FLAG_INHERITED;
                executeContext(context, false, std::function<void(Context*)>(), false);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }
}

// FAKE: main hoists the three executer slots in the order [2], [0], [1] (the wait loop's order); the
// inlined dispatch otherwise hoists [1], [0], [2] first. Taking the slots up front in that order fixes
// which register each one gets.
static inline bool DispatchTo(Executer** e0, Executer** e1, Executer** e2, Context* context) {
    Executer** slots[EXECUTER_COUNT] = {e0, e1, e2};
    for (s32 i = EXECUTER_COUNT - 1; i >= 0; i--) {
        if ((*slots[i])->m_Context == nullptr) {
            (*slots[i])->m_Context = context;
            (*slots[i])->m_Event.Signal();
            return true;
        }
    }
    return false;
}
/** Whether any of the three executers runs a context. */
static inline bool IsExecutingIn(Executer** e0, Executer** e1, Executer** e2) {
    return (*e0)->m_Context != nullptr || (*e1)->m_Context != nullptr || (*e2)->m_Context != nullptr;
}
/** The same frame with the contexts flagged FLAG_MULTI_THREAD handed to the executer threads. */
void Manager::updateThreaded() {
    g_FrameBuildCount = 0;
    g_UpdateCount++;
    if (m_ThreadBuildOn) {
        if (m_ThreadBuild) {
            m_ThreadBuildOn = false;
        } else if (!m_Building) {
            m_ThreadBuild = true;
            m_ThreadBuildOn = false;
        }
    }
    if (m_ThreadBuildOff) {
        if (!m_ThreadBuild) {
            m_ThreadBuildOff = false;
        } else if (!m_Building) {
            m_ThreadBuild = false;
            m_ThreadBuildOff = false;
        }
    }
    m_ScriptMutex.Lock();
    m_ScriptCount = 0;
    for (Script* script = m_Scripts; script != nullptr;) {
        script = script->m_Next;
        m_ScriptCount++;
    }
    m_ScriptMutex.Unlock();

    m_ScriptMutex.Lock();
    for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
        if (!script->isLoaded()) {
            load(ScriptHandle(script));
        }
    }
    m_ScriptMutex.Unlock();

    m_ScriptMutex.Lock();
    m_ContextCount = 0;
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        for (Context* context = m_ContextLists[i]; context != nullptr;) {
            context->m_Flags &= ~Context::FLAG_EXECUTED;
            context = context->m_Next;
            m_ContextCount++;
        }
    }
    m_ScriptMutex.Unlock();

    Executer** slot2 = &m_Executers[2];
    Executer** slot0 = &m_Executers[0];
    Executer** slot1 = &m_Executers[1];
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if ((context->m_Flags & (Context::FLAG_EXECUTED | Context::FLAG_LATE)) == 0 &&
                context->m_State == Context::STATE_RUNNING) {
                m_ScriptMutex.Unlock();
                u16 flags = context->m_Flags;
                context->m_Flags = flags & ~Context::FLAG_INHERITED;
                if ((flags & Context::FLAG_MULTI_THREAD) != 0) {
                    // Waits for an executer thread that is free.
                    while (!DispatchTo(slot0, slot1, slot2, context)) {
                        nn::os::YieldThread();
                    }
                } else {
                    executeContext(context, false, std::function<void(Context*)>(), true);
                }
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
        // The next priority starts once the threads are done with this one.
        while (IsExecutingIn(slot0, slot1, slot2)) {
            nn::os::YieldThread();
        }
    }
    m_ScriptMutex.Lock();
    bool full = m_FullGarbageCollect;
    if (full) {
        g_Engine->GarbageCollect(asGC_FULL_CYCLE, 1);
    } else {
        g_Engine->GarbageCollect(asGC_ONE_STEP, 1);
    }
    m_ScriptMutex.Unlock();
}

/** The late pass of the frame: runs the contexts with FLAG_LATE that have not run yet. */
void Manager::updateEnd() {
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if ((context->m_Flags & (Context::FLAG_EXECUTED | Context::FLAG_LATE)) ==
                    Context::FLAG_LATE &&
                context->m_State == Context::STATE_RUNNING) {
                m_ScriptMutex.Unlock();
                context->m_Flags &= ~Context::FLAG_INHERITED;
                executeContext(context, false, std::function<void(Context*)>(), false);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }
    if (!m_Building) {
        for (s32 i = 0; i < PRIORITY_COUNT; i++) {
            m_ScriptMutex.Lock();
            Context** link = &m_ContextLists[i];
            Context* context = *link;
            while (context != nullptr) {
                if (context->m_State == Context::STATE_ENDED &&
                    (context->m_Flags & Context::FLAG_STOP_RESET) == 0 && destroyContext(context)) {
                    context = *link;
                } else {
                    context = context->m_Next;
                }
            }
            m_ScriptMutex.Unlock();
        }
    }
    if (!m_Building) {
        m_ScriptMutex.Lock();
        Script** link = &m_Scripts;
        Script* script = *link;
        while (script != nullptr) {
            if (script->m_BuildState == 0) {
                m_ScriptMutex.Unlock();
                destroyScript(script);
                m_ScriptMutex.Lock();
                script = *link;
            } else {
                script = script->m_Next;
            }
        }
        m_ScriptMutex.Unlock();
    }
}

/** Loads the script's file and the scripts it imports; false while one is still loading. */
bool Manager::loadScript(const ScriptHandle& handle) {
    Script* script = handle.get();
    if (script == nullptr || script->m_Loaded) {
        return true;
    }
    if (script->m_FromFile) {
        if (!script->m_File->isReady()) {
            return false;
        }
        if (script->m_Stream == nullptr) {
            const ScriptFileHeader* header =
                reinterpret_cast<const ScriptFileHeader*>(script->m_File->getData());
            if (header->magic[0] == 'A' && header->magic[1] == 'S' && header->magic[2] == 'F' &&
                header->magic[3] == 1) {
                script->m_Precompiled = true;
            }
            const u8* code = reinterpret_cast<const u8*>(header) + (header->codeOffset[3] << 24) +
                             (header->codeOffset[2] << 16) + (header->codeOffset[1] << 8) +
                             header->codeOffset[0];
            s32 size = header->codeSize;
            script->m_Stream = new (m_StreamAlloc.m_List.alloc()) MemoryStream(code, size);
            script->m_ImportCount = header->importCount;
            for (s32 i = 0; i < script->m_ImportCount; i++) {
                strcpy(script->m_ImportNames[i], header->importNames[i]);
            }
            for (s32 i = 0; i < script->m_ImportCount; i++) {
                char path[0x100];
                sprintf(path, "contents:/%s", script->m_ImportNames[i]);
                script->m_Imports[i] =
                    loadScriptFile(path, script->m_Persistent, script->m_GlobalSearch);
            }
        }
        for (s32 i = 0; i < script->m_ImportCount; i++) {
            if (!loadScript(script->m_Imports[i])) {
                return false;
            }
            if (script->m_GlobalSearch) {
                script->m_Imports[i].operator->()->m_GlobalSearch = true;
            }
        }
    } else {
        if (!script->m_File->isReady()) {
            return false;
        }
    }
    script->m_Loaded = true;
    return true;
}

/**
 * Builds a loaded script's module and binds its imports; false if it is not ready, or left for a later
 * frame. `force` builds it whatever the frame's count is.
 */
bool Manager::buildScript(const ScriptHandle& handle, bool force) {
    Script* script = handle.get();
    if (script == nullptr) {
        return true;
    }
    if (!script->isLoaded()) {
        return false;
    }
    if (script->m_Built) {
        return true;
    }
    if (m_ThreadBuild && !force) {
        return false;
    }
    if (script->m_Deferred && !force) {
        if (g_FrameBuildCount > 1) {
            return false;
        }
        if (m_BuildSuspended) {
            return true;
        }
    }
    g_FrameBuildCount++;
    m_ScriptMutex.Lock();
    bool result;
    if (!compileScript(script) || (script = handle.get()) == nullptr) {
        result = false;
    } else if (script->m_Bound) {
        result = true;
    } else if (m_ThreadBuild && !force) {
        result = false;
    } else {
        m_ScriptMutex.Lock();
        result = bindScript(script);
        m_ScriptMutex.Unlock();
    }
    m_ScriptMutex.Unlock();
    return result;
}

/** Frees an ended context, after the contexts it started; false if it is not in its list. */
bool Manager::destroyContext(Context* context) {
    if (!m_ThreadBuild && context->m_ExitFunc[0] != '\0') {
        runExitFunction(context);
    }
    context->m_ExitFunc[0] = '\0';

    // The contexts it started with run_brother go first.
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        Context** link = &m_ContextLists[i];
        Context* child = *link;
        while (child != nullptr) {
            if (child->m_Brother.get() == context && destroyContext(child)) {
                child = *link;
            } else {
                child = child->m_Next;
            }
        }
        m_ScriptMutex.Unlock();
    }
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        ContextHandle handle(context);
        for (Context* child = m_ContextLists[i]; child != nullptr; child = child->m_Next) {
            if (child->m_State == Context::STATE_RUNNING && child->m_Parent == handle) {
                // FAKE: Handle::operator= (handle.cpp, inlined at the link) written out, so both
                // index addresses are formed before the null test as in main.
                child->m_Parent.m_Serial = context->m_Parent.m_Serial;
                child->m_Parent.m_Index = context->m_Parent.m_Index;
                child->m_Parent.m_Ptr = child->m_Parent.get();
            }
        }
        m_ScriptMutex.Unlock();
    }

    m_ScriptMutex.Lock();
    Context* prev = nullptr;
    bool result = false;
    for (Context* other = m_ContextLists[context->m_Priority]; other != nullptr;
         prev = other, other = other->m_Next) {
        if (other == context) {
            if (prev == nullptr) {
                m_ContextLists[context->m_Priority] = context->m_Next;
                pushContext(context);
                if (context->m_AbortHandler) {
                    context->m_AbortHandler();
                    context->m_AbortHandler = nullptr;
                }
                context->m_ScriptContext->Abort();
                context->finalize();
                context->~Context();
                m_ContextAlloc.m_List.free(context);
                popContext();
            } else {
                prev->m_Next = context->m_Next;
                pushContext(context);
                if (context->m_AbortHandler) {
                    context->m_AbortHandler();
                    context->m_AbortHandler = nullptr;
                }
                context->m_ScriptContext->Abort();
                context->finalize();
                context->~Context();
                m_ContextAlloc.m_List.free(context);
                popContext();
            }
            result = true;
            break;
        }
    }
    m_ScriptMutex.Unlock();
    return result;
}

/** Drops one use of the script; the last one stops its contexts. */
void Manager::releaseScript(const ScriptHandle& handle) {
    Script* script = handle.get();
    if (script == nullptr) {
        return;
    }
    m_ScriptMutex.Lock();
    if (script->m_BuildState > 0 && --script->m_BuildState == 0) {
        for (s32 i = 0; i < PRIORITY_COUNT; i++) {
            m_ScriptMutex.Lock();
            Context** link = &m_ContextLists[i];
            Context* context = *link;
            while (context != nullptr) {
                if (context->m_Script.get() == script && destroyContext(context)) {
                    context = *link;
                } else {
                    context = context->m_Next;
                }
            }
            m_ScriptMutex.Unlock();
        }
    }
    m_ScriptMutex.Unlock();
}

/** Unloads a script nothing uses any more. */
void Manager::destroyScript(Script* script) {
    if (script->m_BuildState < 0) {
        return;
    }
    m_ScriptMutex.Lock();
    script->m_BuildState = -1;
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        if (script->m_Imports[i].get() != nullptr) {
            releaseScript(script->m_Imports[i]);
        }
    }
    // The script before it in the list (none when it is the first).
    Script* first = m_Scripts;
    Script* prev = nullptr;
    if (first == nullptr) {
        m_ScriptMutex.Unlock();
        return;
    }
    if (first != script) {
        // FAKE: `cur` is bound to x8, the register it has in main.
        register Script* cur asm("x8") = first;
        for (;;) {
            Script* next = cur->m_Next;
            if (next == nullptr) {
                m_ScriptMutex.Unlock();
                return;
            }
            // FAKE: an empty asm hides `cur` from the optimiser.
            FAKE_VALUE(cur);
            if (next == script) {
                break;
            }
            cur = next;
        }
        prev = cur;
    }
    s64 start = g_ProxyAS->GetTick();
    if (prev != nullptr) {
        prev->m_Next = script->m_Next;
        if (script->m_Built) {
            g_Engine->GetModule(script->m_Name, asGM_ONLY_IF_EXISTS);
            m_ScriptMutex.Unlock();
            s32 result = g_Engine->DiscardModule(script->m_Name);
            m_ScriptMutex.Lock();
            if (result < 0) {
                g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR, "Script failed to DiscardModule.");
            }
        }
    } else {
        // FAKE: the annotation hides `script` from the optimiser.
        m_Scripts = reinterpret_cast<Script*>(__builtin_annotation(reinterpret_cast<uintptr_t>(script), "fake"))->m_Next;
        if (script->m_Built) {
            m_ScriptMutex.Unlock();
            s32 result = g_Engine->DiscardModule(script->m_Name);
            m_ScriptMutex.Lock();
            if (result < 0) {
                g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR, "Script failed to DiscardModule.");
            }
        }
    }
    m_DiscardTime += g_ProxyAS->GetMilliSeconds(g_ProxyAS->GetTick() - start);
    if (m_ThreadBuild) {
    }
    script->finalize();
    script->~Script();
    m_ScriptAlloc.m_List.free(script);
    m_ScriptMutex.Unlock();
}

/**
 * Runs the context `handle` names if it is running, then the contexts that took over from one that
 * ended; the other forms also read the function's return value.
 */
void Manager::executeContext(const ContextHandle& handle) {
    Context* context = handle.operator->();
    if (context->m_State == Context::STATE_RUNNING) {
        executeContext(context, false, std::function<void(Context*)>(), false);
    }
    executeInherited();
}

/** The running context named `name`. */
ContextHandle Manager::findContext(const char* name) {
    if (name != nullptr && name[0] != '\0') {
        for (s32 i = 0; i < PRIORITY_COUNT; i++) {
            m_ScriptMutex.Lock();
            for (Context* context = m_ContextLists[i]; context != nullptr;
                 context = context->m_Next) {
                // FAKE: steers the register of `name` to main's; no code.
                FAKE_VALUE(name);
                if (context->m_HandleIndex != HandlePtr::INVALID_INDEX &&
                    g_HandleTable[context->m_HandleIndex].ptr == context &&
                    context->m_State == Context::STATE_RUNNING &&
                    strcmp(context->m_Name, name) == 0) {
                    m_ScriptMutex.Unlock();
                    return ContextHandle(context);
                }
            }
            m_ScriptMutex.Unlock();
        }
    }
    return ContextHandle();
}

/**
 * Stops a running context, it and the contexts it started, or only the contexts it started. `runExit`
 * lets the context's exit function run if it has one. Stopping a context also stops the contexts it
 * started with run_brother, and hands the ones it started with run to its own parent.
 */
void Manager::stopContext(const ContextHandle& handle, bool runExit) {
    Context* context = handle.get();
    if (context == nullptr || context->m_State != Context::STATE_RUNNING) {
        return;
    }
    context->m_State = Context::STATE_ENDED;
    bool exit = (context->m_Flags & Context::FLAG_EXIT) != 0 && runExit;
    context->m_Flags = (context->m_Flags & ~(Context::FLAG_EXIT | Context::FLAG_STOP_RESET)) |
                       (exit ? Context::FLAG_EXIT : 0);
    pushContext(context);
    if (context->m_AbortHandler) {
        context->m_AbortHandler();
        // FAKE: empty barrier: main forms the handler's buffer address after the call; without it the address
        // is kept in a callee-saved register across the call.
        FAKE_VALUE(context);
        context->m_AbortHandler = nullptr;
    }
    context->m_ScriptContext->Abort();
    popContext();

    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* other = m_ContextLists[i]; other != nullptr; other = other->m_Next) {
            if (other->m_State == Context::STATE_RUNNING && other->m_Brother.get() == handle.get()) {
                m_ScriptMutex.Unlock();
                stopContext(ContextHandle(other), runExit);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* child = m_ContextLists[i]; child != nullptr; child = child->m_Next) {
            if (child->m_State == Context::STATE_RUNNING && child->m_Parent.get() == handle.get()) {
                child->m_Parent = context->m_Parent;
            }
        }
        m_ScriptMutex.Unlock();
    }

    if (!m_Building && context->m_ExitFunc[0] != '\0') {
        runExitFunction(context);
        context->m_ExitFunc[0] = '\0';
        context->m_Flags &= ~Context::FLAG_EXIT;
    }
}

/**
 * The function `decl` of `script`, looked up first in `caller` (the script of the context that asks)
 * when it is given.
 */
asIScriptFunction* Manager::findFunction(Script* script, const char* decl, Script* caller,
                                         bool global) {
    if (script == nullptr) {
        return nullptr;
    }
    asIScriptModule* module = script->m_Module;
    if (module == nullptr) {
        return nullptr;
    }
    pushContext(nullptr);
    asIScriptFunction* func;
    if (caller == nullptr || (func = caller->m_Module->GetFunctionByDecl(decl)) == nullptr) {
        func = module->GetFunctionByDecl(decl);
    }
    popContext();
    if (global || func != nullptr) {
        return func;
    }
    // The scripts it imports.
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        Script* import = script->m_Imports[i].get();
        if (import == nullptr) {
            continue;
        }
        asIScriptModule* importModule = import->m_Module;
        if (importModule == nullptr) {
            continue;
        }
        pushContext(nullptr);
        func = importModule->GetFunctionByDecl(decl);
        popContext();
        if (func != nullptr) {
            return func;
        }
    }
    return nullptr;
}

/** The error print, compiled out in the release build. */
// FAKE: the message is passed by value, so the string is still built and its size store kept.
static void PrintError(std::string) {}

/**
 * Makes a context for the function `decl` of `script`, or of a script every other one can search. The
 * handle is empty when there is no such function.
 */
ContextHandle Manager::createContext(const char* name, const ScriptHandle& script, const char* decl,
                                     s32 priority, s32 runCtrl, u64 flags) {
    Script* owner = script.get();
    asIScriptFunction* func = findFunction(owner, decl, nullptr, false);
    if (func == nullptr) {
        // Not in the script itself: the scripts every other one can search.
        Script* caller = owner;
        m_ScriptMutex.Lock();
        for (owner = m_Scripts;; owner = owner->m_Next) {
            if (owner == nullptr) {
                m_ScriptMutex.Unlock();
                {
                    // The message is gone before the empty handle is made.
                    char text[0x80];
                    sprintf(text, "[%s:%s] %s 関数が見つかりません！", name,
                            caller == nullptr ? "null" : caller->m_Name, decl);
                    PrintError(std::string(text));
                }
                return ContextHandle();
            }
            if (owner->m_GlobalSearch) {
                func = findFunction(owner, decl, nullptr, false);
                if (func != nullptr) {
                    break;
                }
            }
        }
        m_ScriptMutex.Unlock();
    }

    Context* context = new (m_ContextAlloc.m_List.alloc()) Context(this);
    ContextHandle handle(context);
    char text[0x80];
    sprintf(text, "%s_%16zx", name, reinterpret_cast<size_t>(context));
    pushContext(handle.get());
    context->initialize(text, g_Engine->CreateContext(), priority);
    popContext();
    // context->m_Script = ScriptHandle(owner), written out (constructor and operator=).
    // FAKE: the entry pointer and the serial's byte offset pass through FAKE_VALUE, so the pointer is read at
    // [entry, #8] and both serial reads share one `lsl` offset off the table, as in main.
    {
        Script* ptr = nullptr;
        u32 slot;
        HandleEntry* entry;
        if (owner != nullptr) {
            slot = owner->m_HandleIndex;
            if (slot != HandlePtr::INVALID_INDEX) {
                entry = g_HandleTable + slot;
                FAKE_VALUE(entry);  // FAKE: the entry pointer stays a value of its own (see above)
                if (entry->ptr == owner) {
                    goto found;
                }
            }
        }
        context->m_Script.m_Serial = 0;
        context->m_Script.m_Index = HandlePtr::INVALID_INDEX;
        goto done;
    found: {
        u64 offset = slot * sizeof(HandleEntry);
        FAKE_VALUE(offset);  // FAKE: both serial reads share one offset (see above)
        const u64* serial =
            reinterpret_cast<const u64*>(reinterpret_cast<const char*>(g_HandleTable) + offset);
        u64 value = *serial;
        context->m_Script.m_Serial = value;
        context->m_Script.m_Index = slot;
        if (entry->ptr != nullptr) {
            ptr = *serial == value ? static_cast<Script*>(entry->ptr) : nullptr;
        }
    }
    done:
        context->m_Script.m_Ptr = ptr;
    }
    context->m_Module = owner->m_Module;
    if (context->m_Module == nullptr) {
        return ContextHandle();
    }
    strcpy(context->m_FunctionDecl, decl);
    pushContext(handle.get());
    context->m_Function = func;
    context->m_ScriptContext->Prepare(func);
    popContext();
    context->m_State = Context::STATE_RUNNING;
    context->m_ScriptContext->SetCustomFlag(true);
    context->m_RunCtrl = runCtrl;
    context->m_Flags = (context->m_Flags & ~(Context::FLAG_LATE | Context::FLAG_MULTI_THREAD)) |
                       ((flags & 1) ? Context::FLAG_LATE : 0) |
                       ((flags & 2) ? 0 : Context::FLAG_MULTI_THREAD);

    m_ScriptMutex.Lock();
    Context** link = &m_ContextLists[context->m_Priority];
    Context* last = *link;
    if (last == nullptr) {
        *link = context;
    } else {
        while (last->m_Next != nullptr) {
            last = last->m_Next;
        }
        last->m_Next = context;
    }
    m_ScriptMutex.Unlock();
    return ContextHandle(handle.get());
}

/** handle.operator->() with the handle's serial already read. */
// FAKE: only for runExitFunction, which reads the serial once for two lookups.
static inline Context* GetWithSerial(const ContextHandle& handle, u64 serial) {
    HandleEntry& entry = g_HandleTable[handle.m_Index];
    Context* context = static_cast<Context*>(entry.ptr);
    return entry.serial == serial ? context : nullptr;
}

/** The exit function runs with the characters and the work of the context. */
static inline void InheritExitWork(ContextHandle& handle, Context* context) {
    Context* exit = handle.operator->();
    exit->m_Gmap = context->m_Gmap;
    exit->m_Player = context->m_Player;
    exit->m_Npc = context->m_Npc;
    exit->m_Party = context->m_Party;
    exit->m_Mobj = context->m_Mobj;
    exit->m_Item = context->m_Item;
    exit->m_BattleUnitId = context->m_BattleUnitId;
    exit->m_InheritWork[0].setVariable(context->m_InheritWork[0]);
    exit->m_InheritWork[1].setVariable(context->m_InheritWork[1]);
    exit->m_InheritData = context->m_InheritData;
    for (s32 i = 0; i < LOCAL_WORK_COUNT; i++) {
        handle.getLW_Var(i).setVariable(context->m_LocalWork[i]);
    }
}

/** Runs the function exit() set for `context`. */
void Manager::runExitFunction(Context* context) {
    if (!(context->m_Flags & Context::FLAG_EXIT)) {
        return;
    }
    ContextHandle handle = createContext("", context->m_Script, context->m_ExitFunc,
                                         context->m_Priority, 0x8000, 2);
    // FAKE: a compare without effect (no code). It passes the handle's address to a function of
    // another unit, so the compiler expects the setVariable calls to change the handle, as in main.
    (void)(handle == handle);
    InheritExitWork(handle, context);
    u64 serial = handle.m_Serial;  // FAKE: the serial is read once for two lookups (see
    // GetWithSerial)
    for (u32 i = 0; i < sizeof(context->m_ExitData); i++) {
        GetWithSerial(handle, serial)->m_ExitData[i] = context->m_ExitData[i];
    }
    if (context->m_ExitArg.m_Type == Variable::TYPE_ANY) {
        GetWithSerial(handle, serial)->m_ScriptContext->SetArgObject(0, context->m_ExitArg.m_Value.any);
    }

    Context* exit;
    do {
        executeContext(handle.get(), true, std::function<void(Context*)>(), false);
        exit = handle.get();
    } while (exit->m_State != Context::STATE_ENDED);
    destroyContext(exit);
}

/** Stops a context and those it started. With `runExit` their exit functions still run. */
void Manager::stopContextTree(const ContextHandle& handle, bool runExit) {
    Context* context = handle.get();
    if (context == nullptr || context->m_State != Context::STATE_RUNNING) {
        return;
    }
    context->m_State = Context::STATE_ENDED;
    bool exit = (context->m_Flags & Context::FLAG_EXIT) != 0 && runExit;
    context->m_Flags = (context->m_Flags & ~(Context::FLAG_EXIT | Context::FLAG_STOP_RESET)) |
                       (exit ? Context::FLAG_EXIT : 0);
    pushContext(context);
    if (context->m_AbortHandler) {
        context->m_AbortHandler();
        // FAKE: empty barrier: main forms the handler's buffer address after the call; without it the address
        // is kept in a callee-saved register across the call.
        FAKE_VALUE(context);
        context->m_AbortHandler = nullptr;
    }
    context->m_ScriptContext->Abort();
    popContext();

    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* child = m_ContextLists[i]; child != nullptr; child = child->m_Next) {
            if (child->m_State == Context::STATE_RUNNING && child->m_Parent.get() == handle.get()) {
                m_ScriptMutex.Unlock();
                stopContextTree(ContextHandle(child), runExit);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }

    if (!m_Building && context->m_ExitFunc[0] != '\0') {
        runExitFunction(context);
        context->m_ExitFunc[0] = '\0';
        context->m_Flags &= ~Context::FLAG_EXIT;
    }
}

/**
 * Stops every context that runs a function of `script`, and those of every script, or of every script
 * that is not m_Persistent.
 */
void Manager::stopScript(const ScriptHandle& script, bool runExit) {
    Script* target = script.get();
    if (target == nullptr) {
        return;
    }
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if (context->m_Script.get() == target) {
                m_ScriptMutex.Unlock();
                stopContext(ContextHandle(context), runExit);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }
}

/** Stops the contexts of every script; the persistent scripts only with `all`. */
void Manager::stopScripts(bool all) {
    m_ScriptMutex.Lock();
    for (Script* script = m_Scripts; script != nullptr; script = script->m_Next) {
        if (all || !script->m_Persistent) {
            m_ScriptMutex.Unlock();
            stopScript(ScriptHandle(script), true);
            m_ScriptMutex.Lock();
        }
    }
    m_ScriptMutex.Unlock();
}

/** Stops the contexts that `handle`'s context started, but not the context itself. */
void Manager::stopChildren(const ContextHandle& handle, bool runExit) {
    Context* context = handle.get();
    if (context == nullptr || context->m_State != Context::STATE_RUNNING) {
        return;
    }
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* child = m_ContextLists[i]; child != nullptr; child = child->m_Next) {
            if (child->m_State == Context::STATE_RUNNING && child->m_Parent.get() == handle.get()) {
                m_ScriptMutex.Unlock();
                stopContextTree(ContextHandle(child), runExit);
                m_ScriptMutex.Lock();
            }
        }
        m_ScriptMutex.Unlock();
    }
}

/** Runs the contexts flagged FLAG_INHERITED. */
void Manager::executeInherited() {
    bool executed = false;
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        m_ScriptMutex.Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if ((context->m_Flags & Context::FLAG_INHERITED) != 0) {
                context->m_Flags &= ~Context::FLAG_INHERITED;
                m_ScriptMutex.Unlock();
                executeContext(context, false, std::function<void(Context*)>(), false);
                m_ScriptMutex.Lock();
                executed = true;
            }
        }
        m_ScriptMutex.Unlock();
    }
    if (executed) {
        executeInherited();
    }
}

Executer::Executer(Manager* manager, s32 core) {
    m_Manager = manager;
    m_Core = core;
    m_Exit = false;
    m_Thread = static_cast<nn::os::ThreadType*>(
        mem::g_Manager->Alloc(sizeof(nn::os::ThreadType), 0x1000, SCRIPT_HEAP));
    m_Stack = mem::g_Manager->Alloc(STACK_SIZE, 0x1000, SCRIPT_HEAP);
    nn::os::CreateThread(m_Thread, run, this, m_Stack, STACK_SIZE,
                         nn::os::GetThreadCurrentPriority(nn::os::GetCurrentThread()) - 1, core);
    nn::os::SetThreadName(m_Thread, "AS_Executer");
    nn::os::StartThread(m_Thread);
}

/** The thread: waits for the event, then runs m_Context once. */
void Executer::run(void* arg) {
    Executer* executer = static_cast<Executer*>(arg);
    ProxyAS* proxy = static_cast<ProxyAS*>(g_ProxyAS);
    nn::os::SetTlsValue(proxy->m_ThreadIndexSlot, proxy->m_ThreadCount++);
    while (!executer->m_Exit) {
        executer->m_Event.Wait();
        executer->m_Event.Clear();
        if (executer->m_Context != nullptr) {
            executer->m_Manager->executeContext(executer->m_Context, false,
                                                std::function<void(Context*)>(), true);
            executer->m_Context = nullptr;
        }
    }
}

// The forms that read the return value: each passes a function that stores it.
#define EXECUTE_CONTEXT(T, read)                                                              \
    void Manager::executeContext(const ContextHandle& handle, T* result) {                   \
        Context* context = handle.operator->();                                               \
        if (context->m_State == Context::STATE_RUNNING) {                                     \
            executeContext(context, false,                                                    \
                           [result](Context* context) {                                       \
                               if (result != nullptr) {                                       \
                                   read;                                                      \
                               }                                                              \
                           },                                                                 \
                           false);                                                            \
        }                                                                                     \
        executeInherited();                                                                   \
    }

EXECUTE_CONTEXT(s32, *result = context->m_ScriptContext->GetReturnDWord())
EXECUTE_CONTEXT(s32*, *result = static_cast<s32*>(context->m_ScriptContext->GetReturnAddress()))
EXECUTE_CONTEXT(u32, *result = context->m_ScriptContext->GetReturnDWord())
EXECUTE_CONTEXT(u32*, *result = static_cast<u32*>(context->m_ScriptContext->GetReturnAddress()))
EXECUTE_CONTEXT(f32, *result = context->m_ScriptContext->GetReturnFloat())
EXECUTE_CONTEXT(f32*, *result = static_cast<f32*>(context->m_ScriptContext->GetReturnAddress()))
EXECUTE_CONTEXT(bool, *result = context->m_ScriptContext->GetReturnByte() != 0)
EXECUTE_CONTEXT(bool*, *result = static_cast<bool*>(context->m_ScriptContext->GetReturnAddress()))
EXECUTE_CONTEXT(math::Vec3,
                *result = *static_cast<math::Vec3*>(context->m_ScriptContext->GetReturnAddressEx()))
EXECUTE_CONTEXT(math::Vec3*,
                *result = static_cast<math::Vec3*>(context->m_ScriptContext->GetReturnAddress()))
EXECUTE_CONTEXT(string, *result = *static_cast<string*>(context->m_ScriptContext->GetReturnObject()))
EXECUTE_CONTEXT(string*, *result = static_cast<string*>(context->m_ScriptContext->GetReturnAddress()))

#undef EXECUTE_CONTEXT

// Called by initialize.
void RegisterTypedefs(asIScriptEngine* engine);  // f64, f32, s64, u64...

}  // namespace as

/** The add-on's print functions (it tests asGetLibraryOptions for "AS_MAX_PORTABILITY"). */
void RegisterScriptPrint(asIScriptEngine* engine);

namespace as {

Manager* g_Instance;
// The script whose imported functions are being bound.
static Script* s_BindingScript;
// The name GetScriptName builds.
static char s_ScriptName[0x80];

Manager::Manager()
    : m_Initialized(false), m_BuildSuspended(false), m_Scripts(nullptr), m_ContextLists(),
      m_ScriptCount(0), m_ContextCount(0), m_ContextStacks(), m_CurrentContexts(),
      m_ContextDepths(), reserved_12a0(false), m_FrameRunCtrl(0), m_BuildThread(nullptr), m_BuildStack(nullptr),
      m_BuildExit(false), m_Building(false), m_ThreadBuild(false), m_ThreadBuildOn(false),
      m_ThreadBuildOff(false), m_ExecuteBlocked(false), m_ScriptMutex(true), m_EngineMutex(true),
      m_ProxyMutex(true), m_UnusedMutex(true), m_FullGarbageCollect(false), m_Executers(),
      m_CompileTime(0), m_BindTime(0), m_DiscardTime(0) {
    g_ManagerExists = true;
    m_Initialized = false;
}

/** Makes the manager and its proxy, installs them and initializes the manager. */
void Manager::create() {
    Manager* manager = new (mem::g_Manager->Alloc(sizeof(Manager), 0x10, 0)) Manager();
    g_Instance = manager;
    g_Manager = manager;
    ProxyAS* proxy = new (mem::g_Manager->Alloc(sizeof(ProxyAS), 0x20, SCRIPT_HEAP)) ProxyAS(manager);
    g_ProxyAS = proxy;
    SetProxy(proxy);
    g_Manager->initialize();
}

/**
 * The build thread: unloads the scripts nothing uses and compiles the deferred ones while
 * m_ThreadBuild is set.
 */
static void BuildThread(void* arg) {
    Manager* manager = static_cast<Manager*>(arg);
    ProxyAS* proxy = static_cast<ProxyAS*>(g_ProxyAS);
    nn::os::SetTlsValue(proxy->m_ThreadIndexSlot, proxy->m_ThreadCount++);
    while (!manager->m_BuildExit) {
        if (manager->m_ThreadBuild) {
            manager->m_Building = true;
            manager->m_ScriptMutex.Lock();
            Script* script = manager->m_Scripts;
            while (script != nullptr) {
                if (script->m_BuildState != 0) {
                    script = script->m_Next;
                } else {
                    manager->m_ScriptMutex.Unlock();
                    manager->m_EngineMutex.Lock();
                    manager->destroyScript(script);
                    manager->m_EngineMutex.Unlock();
                    manager->m_ScriptMutex.Lock();
                    script = manager->m_Scripts;
                }
            }
            manager->m_ScriptMutex.Unlock();
            if (!manager->m_BuildSuspended) {
                manager->m_ScriptMutex.Lock();
                for (script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
                    if (!script->m_Built && script->m_Deferred) {
                        manager->m_ScriptMutex.Unlock();
                        manager->m_EngineMutex.Lock();
                        manager->compileScript(script);
                        manager->m_EngineMutex.Unlock();
                        manager->m_ScriptMutex.Lock();
                    }
                }
                manager->m_ScriptMutex.Unlock();
            }
            manager->m_Building = false;
        }
        g_ProxyAS->Sleep(1);
    }
}

template <class R, class F>
static inline void RegisterAll(R* head, F registerOne) {
    for (R* r = head; r != nullptr; r = r->m_Next) {
        g_Engine->SetDefaultNamespace(r->m_Namespace);
        registerOne(r);
        g_Engine->SetDefaultNamespace("");
    }
}

/** Makes the pools and the engine, registers the script API and starts the build thread and the executers. */
void Manager::initialize() {
    if (m_Initialized) {
        return;
    }
    ProxyAS* proxy = static_cast<ProxyAS*>(g_ProxyAS);
    nn::os::SetTlsValue(proxy->m_ThreadIndexSlot, proxy->m_ThreadCount++);
    InitializePools();

    m_StreamAlloc.initialize(0xa0);
    m_ScriptAlloc.initialize(0xa0);
    m_ContextAlloc.initialize(0x300);
    m_VariableAlloc.initialize(0x2000);

    asSetGlobalMemoryFunctions(ScriptAlloc, ScriptFree);
    g_Engine = asCreateScriptEngine(ANGELSCRIPT_VERSION);
    g_Engine->SetMessageCallback(asFUNCTION(MessageCallback), nullptr, asCALL_CDECL);
    g_Engine->SetEngineProperty(asEP_INIT_GLOBAL_VARS_AFTER_BUILD, true);
    g_Engine->SetEngineProperty(asEP_OPTIMIZE_BYTECODE, true);
    g_Engine->SetEngineProperty(asEP_SCRIPT_SCANNER, true);
    g_Engine->SetEngineProperty(asEP_STRING_ENCODING, false);
    g_Engine->SetEngineProperty(asEP_ALLOW_UNSAFE_REFERENCES, true);
    g_Engine->SetEngineProperty(asEP_AUTO_GARBAGE_COLLECT, true);
    RegisterStdString(g_Engine);
    RegisterScriptArray(g_Engine, false);
    RegisterStdStringUtils(g_Engine);
    RegisterScriptAny(g_Engine);
    RegisterScriptWeakRef(g_Engine);
    RegisterScriptPrint(g_Engine);
    RegisterTypedefs(g_Engine);
    // Every namespace gets the typedefs too.
    RegisterAll(RegisterNamespace::s_Head, [](RegisterNamespace*) { RegisterTypedefs(g_Engine); });
    RegisterAll(RegisterObjectType::s_Head, [](RegisterObjectType* r) {
        g_Engine->RegisterObjectType(r->m_Name, r->m_Size, r->m_Flags);
    });
    RegisterAll(RegisterFuncdef::s_Head,
                [](RegisterFuncdef* r) { g_Engine->RegisterFuncdef(r->m_Declaration); });
    RegisterAll(RegisterObjectProperty::s_Head, [](RegisterObjectProperty* r) {
        g_Engine->RegisterObjectProperty(r->m_Object, r->m_Declaration, r->m_Offset);
    });
    RegisterAll(RegisterObjectBehaviour::s_Head, [](RegisterObjectBehaviour* r) {
        const char* obj = r->m_Object;
        const char* decl = r->m_Declaration;
        asSFuncPtr func = r->m_Function;
        g_Engine->RegisterObjectBehaviour(obj, r->m_Behaviour, decl,
                                          func, r->m_CallConv);
    });
    RegisterAll(RegisterObjectMethod::s_Head, [](RegisterObjectMethod* r) {
        const char* obj = r->m_Object;
        asSFuncPtr func = r->m_Function;
        g_Engine->RegisterObjectMethod(obj, r->m_Declaration, func, r->m_CallConv);
    });
    RegisterAll(RegisterGlobalFunction::s_Head, [](RegisterGlobalFunction* r) {
        const char* decl = r->m_Declaration;
        asSFuncPtr func = r->m_Function;
        g_Engine->RegisterGlobalFunction(decl, func, asCALL_CDECL);
    });
    RegisterAll(RegisterGlobalProperty::s_Head, [](RegisterGlobalProperty* r) {
        g_Engine->RegisterGlobalProperty(r->m_Declaration, const_cast<void*>(r->m_Pointer));
    });
    g_Engine->BeginConfigGroup("AS");

    // m_Scripts and m_ContextLists, and the context stacks up to the depths.
    asIScriptContext** stacks = m_ContextStacks[0];
    memset(&m_Scripts, 0, sizeof(m_Scripts) + sizeof(m_ContextLists));
    memset(stacks, 0,
           sizeof(m_ContextStacks) + sizeof(m_CurrentContexts) + sizeof(m_ContextDepths));
    m_BuildExit = false;
    m_Building = false;
    m_ThreadBuild = false;
    m_ThreadBuildOn = false;
    m_ThreadBuildOff = false;

    m_BuildThread = static_cast<nn::os::ThreadType*>(
        mem::g_Manager->Alloc(sizeof(nn::os::ThreadType), 0x1000, SCRIPT_HEAP));
    m_BuildStack = mem::g_Manager->Alloc(0x10000, 0x1000, SCRIPT_HEAP);
    s32 core = nn::os::GetCurrentCoreNumber() + 1;
    nn::os::CreateThread(m_BuildThread, BuildThread, this, m_BuildStack, 0x10000, 0x1d, core);
    nn::os::SetThreadName(m_BuildThread, "AS_Build");
    nn::os::StartThread(m_BuildThread);

    for (s32 i = 0; i < EXECUTER_COUNT; i++) {
        m_Executers[i] =
            new (mem::g_Manager->Alloc(sizeof(Executer), 0x20, SCRIPT_HEAP)) Executer(this, i);
    }
    reserved_12a0 = false;
    m_Initialized = true;
}

/**
 * The frame's late contexts, run as updateThreaded runs the others, then the clean-up of updateEnd
 * ("g_AS->postMain").
 */
void Manager::postMain() {
    // FAKE: __builtin_annotation keeps &m_ScriptMutex hoisted before the three executer slots [2],
    // [0], [1] (DispatchTo/IsExecutingIn), matching main's x20/x23/x24/x25.
    nn::os::Mutex* mutex =
        reinterpret_cast<nn::os::Mutex*>(__builtin_annotation(reinterpret_cast<u64>(&m_ScriptMutex), "fake"));
    Executer** slot2 = &m_Executers[2];
    Executer** slot0 = &m_Executers[0];
    Executer** slot1 = &m_Executers[1];
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        mutex->Lock();
        for (Context* context = m_ContextLists[i]; context != nullptr; context = context->m_Next) {
            if ((context->m_Flags & (Context::FLAG_EXECUTED | Context::FLAG_LATE)) ==
                    Context::FLAG_LATE &&
                context->m_State == Context::STATE_RUNNING) {
                mutex->Unlock();
                u16 flags = context->m_Flags;
                context->m_Flags = flags & ~Context::FLAG_INHERITED;
                if ((flags & Context::FLAG_MULTI_THREAD) != 0) {
                    while (!DispatchTo(slot0, slot1, slot2, context)) {
                        nn::os::YieldThread();
                    }
                } else {
                    executeContext(context, false, std::function<void(Context*)>(), true);
                }
                mutex->Lock();
            }
        }
        mutex->Unlock();
        while (IsExecutingIn(slot0, slot1, slot2)) {
            nn::os::YieldThread();
        }
    }
    if (!m_Building) {
        for (s32 i = 0; i < PRIORITY_COUNT; i++) {
            mutex->Lock();
            Context** link = &m_ContextLists[i];
            Context* context = *link;
            while (context != nullptr) {
                if (context->m_State == Context::STATE_ENDED &&
                    (context->m_Flags & Context::FLAG_STOP_RESET) == 0 && destroyContext(context)) {
                    context = *link;
                } else {
                    context = context->m_Next;
                }
            }
            mutex->Unlock();
        }
    }
    if (!m_Building) {
        mutex->Lock();
        Script* script = m_Scripts;
        while (script != nullptr) {
            if (script->m_BuildState == 0) {
                mutex->Unlock();
                destroyScript(script);
                mutex->Lock();
                script = m_Scripts;
            } else {
                script = script->m_Next;
            }
        }
        mutex->Unlock();
    }
}

/** Connects the functions a script imports from the others. False when one of them is missing. */
bool Manager::bindScript(Script* script) {
    if (script == nullptr) {
        return false;
    }
    if (script->m_Bound) {
        return true;
    }
    pushContext(nullptr);
    s_BindingScript = script;
    m_ExecuteBlocked = true;
    s32 result = script->m_Module->BindAllImportedFunctions();
    m_ExecuteBlocked = false;
    if (result < 0) {
        g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_WARNING,
                               "Script failed to BindAllImportedFunctions.");
    } else {
        script->m_Bound = true;
    }
    bool bound = result >= 0;
    popContext();
    return bound;
}

/** Releases and unloads every script. */
void Manager::destroyScripts() {
    m_ScriptMutex.Lock();
    Script* script = m_Scripts;
    while (script != nullptr) {
        Script* next = script->m_Next;
        // Every use is dropped; the last one stops the script's contexts.
        // FAKE: the handle is taken out of line (ScriptHandle::Make).
        if (m_ThreadBuild) {
            while (script->m_BuildState > 0) {
                releaseScript(ScriptHandle::Make(script));
            }
        } else {
            while (script->m_BuildState > 0) {
                releaseScript(ScriptHandle::Make(script));
            }
            destroyScript(script);
        }
        script = next;
    }
    m_ScriptMutex.Unlock();
}

/**
 * The name of the script file `path`: the file name without its directory and extension, or "dummy" when
 * nothing is left.
 */
std::string GetScriptName(const char* path) {
    if (path == nullptr) {
        return std::string(path);
    }
    // The thread index is read and not used.
    g_ProxyAS->GetThreadIndex();
    s64 length = strlen(path);
    const char* start = path + length - 1;
    const char* dot = path;
    while (dot < start) {
        if (*dot == '.') {
            dot--;
            break;
        }
        dot++;
    }
    const char* end = dot != start ? dot : path;
    while (path < start) {
        if (*start == '\\' || *start == '/') {
            start++;
            break;
        }
        start--;
    }
    if (start >= end) {
        return "dummy";
    }
    char* out = s_ScriptName;
    while (start <= end) {
        *out++ = *start++;
    }
    *out = '\0';
    return std::string(s_ScriptName);
}

/**
 * The method `decl` of the class `type` of namespace `ns`: in the script's module, then in the
 * scripts it imports.
 */
asIScriptFunction* Manager::findMethod(Script* script, const char* ns, const char* type,
                                       const char* decl) {
    if (script == nullptr || script->m_Module == nullptr) {
        return nullptr;
    }
    asIScriptModule* module = script->m_Module;
    if (ns == nullptr) {
        ns = "";
    }
    if (type == nullptr) {
        type = "";
    }
    pushContext(nullptr);
    asIScriptFunction* func;
    bool found = false;
    s32 count = module->GetObjectTypeCount();
    for (s32 i = 0; i < count; i++) {
        asITypeInfo* info = module->GetObjectTypeByIndex(i);
        if (strcmp(info->GetNamespace(), ns) == 0 && strcmp(info->GetName(), type) == 0) {
            for (s32 j = 0, n = info->GetMethodCount(); j < n; j++) {
                if (asIScriptFunction* method = info->GetMethodByDecl(decl, true)) {
                    func = method;
                    found = true;
                    goto done;
                }
            }
        }
    }
done:
    popContext();
    if (found) {
        return func;
    }
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        Script* import = script->m_Imports[i].get();
        if (import != nullptr) {
            if (asIScriptFunction* method = findMethod(import, ns, type, decl)) {
                return method;
            }
        }
    }
    return nullptr;
}

/**
 * The module that declares the class `type` of namespace `ns` with the method `decl`: the script's
 * own module, else the one the scripts it imports find (run's lookup of a class object's script).
 */
asIScriptModule* Manager::findClassModule(Script* script, const char* ns, const char* type,
                                          const char* decl) {
    if (script == nullptr || script->m_Module == nullptr) {
        return nullptr;
    }
    asIScriptModule* module = script->m_Module;
    if (ns == nullptr) {
        ns = "";
    }
    if (type == nullptr) {
        type = "";
    }
    pushContext(nullptr);
    bool found = false;
    s32 count = module->GetObjectTypeCount();
    for (s32 i = 0; i < count; i++) {
        asITypeInfo* info = module->GetObjectTypeByIndex(i);
        if (strcmp(info->GetNamespace(), ns) == 0 && strcmp(info->GetName(), type) == 0) {
            // Asked once per method of the class, as findMethod does.
            for (s32 j = 0, n = info->GetMethodCount(); j < n; j++) {
                if (info->GetMethodByDecl(decl, true) != nullptr) {
                    found = true;
                    goto done;
                }
            }
        }
    }
done:
    popContext();
    if (found) {
        return module;
    }
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        Script* import = script->m_Imports[i].get();
        if (import != nullptr) {
            if (asIScriptModule* found = findClassModule(import, ns, type, decl)) {
                return found;
            }
        }
    }
    return nullptr;
}

#undef FIND_METHOD


/**
 * Frees `ptr` to `heap`; null is ignored. The manager comes in as an argument, so it is loaded before
 * the null test.
 */
static inline void FreeTo(void* ptr, mem::Manager* manager, s32 heap) {
    if (ptr != nullptr) {
        manager->GetAllocator(heap)->Free(ptr);
    }
}

/**
 * Ends and frees an executer: its thread is ended and freed with its stack through a local copy of the
 * pointer, then the slot is read again for the destructor (the event) and the free.
 */
static inline void DestroyExecuter(Executer*& executer) {
    Executer* ending = executer;
    ending->m_Context = nullptr;
    ending->m_Exit = true;
    ending->m_Event.Signal();
    nn::os::WaitThread(ending->m_Thread);
    nn::os::DestroyThread(ending->m_Thread);
    FreeTo(ending->m_Thread, mem::g_Manager, Executer::HEAP);
    ending->m_Thread = nullptr;
    FreeTo(ending->m_Stack, mem::g_Manager, Executer::HEAP);
    ending->m_Stack = nullptr;
    Executer* dead = executer;
    dead->~Executer();
    FreeTo(dead, mem::g_Manager, SCRIPT_HEAP);
    executer = nullptr;
}

/** Stops the build threads and frees the scripts and contexts. */
void Manager::finalize() {
    if (!m_Initialized) {
        return;
    }
    for (s32 i = 0; i < EXECUTER_COUNT; i++) {
        DestroyExecuter(m_Executers[i]);
    }
    if (m_BuildThread != nullptr) {
        m_BuildExit = true;
        nn::os::WaitThread(m_BuildThread);
        nn::os::DestroyThread(m_BuildThread);
        FreeTo(m_BuildThread, mem::g_Manager, SCRIPT_HEAP);
        m_BuildThread = nullptr;
        FreeTo(m_BuildStack, mem::g_Manager, SCRIPT_HEAP);
        m_BuildStack = nullptr;
    }
    for (s32 i = 0; i < PRIORITY_COUNT; i++) {
        while (m_ContextLists[i] != nullptr) {
            destroyContext(m_ContextLists[i]);
        }
    }
    while (m_Scripts != nullptr) {
        destroyScript(m_Scripts);
    }
    g_Engine->Release();
    g_Engine = nullptr;
    FinalizePools();
    m_StreamAlloc.finalize();
    m_ScriptAlloc.finalize();
    m_ContextAlloc.finalize();
    m_VariableAlloc.finalize();
    m_Initialized = false;
}

/** Copies a handle field by field and re-resolves its pointer. */
static inline void Assign(ScriptHandle& handle, const ScriptHandle& from) {
    handle.m_Serial = from.m_Serial;
    handle.m_Index = from.m_Index;
    handle.m_Ptr = handle.get();
}

/** Loads the script's import `i` from `path`. */
static inline void LoadImport(Manager* manager, Script* script, s32 i, const char* path) {
    Assign(script->m_Imports[i], manager->loadPrecompiledScript(path, script->m_Persistent, script->m_GlobalSearch));
}

/** The two steps of buildScript. */
bool Manager::compileScript(Script* script) {
    if (script == nullptr || !script->isLoaded()) {
        return false;
    }
    if (script->m_Built) {
        return true;
    }
    if (script->m_Compiling) {
        return false;
    }
    script->m_Compiling = true;
    if (!script->m_Deferred) {
        // The imports are loaded and compiled at once.
        for (s32 i = 0; i < script->m_ImportCount; i++) {
            char path[0x120];
            sprintf(path, "contents:/%s", script->m_ImportNames[i]);
            LoadImport(this, script, i, path);
            compileScript(script->m_Imports[i].get());
        }
    } else {
        for (s32 i = 0; i < script->m_ImportCount; i++) {
            Script* import = script->m_Imports[i].operator->();
            if (!import->m_Built && !compileScript(import)) {
                return false;
            }
        }
    }

    s64 start = g_ProxyAS->GetTick();
    pushContext(nullptr);
    bool result;
    if (!script->m_FromFile) {
        if (script->m_Module == nullptr) {
            // Built from the source.
            CScriptBuilder builder;
            s_BindingScript = script;
            if (builder.StartNewModule(g_Engine, script->m_Name) < 0) {
                result = false;
                goto end;
            }
            builder.DefineWord("AS_SCRIPT");
            builder.DefineWord("_MSC_VER");
            const char* code = reinterpret_cast<const char*>(script->m_File->getData());
            s32 size = script->m_File->getSize();
            // Without the UTF-8 byte order mark.
            if (code[0] == '\xef' && code[1] == '\xbb' && code[2] == '\xbf') {
                code += 3;
                size -= 3;
            }
            if (builder.AddSectionFromMemory(script->m_Name, code, size, 0) < 0) {
                result = false;
                goto end;
            }
            s_BindingScript = script;
            if (builder.BuildModule() < 0) {
                g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR, "Script failed to build.");
                result = false;
                goto end;
            }
        }
    } else if (script->m_Module == nullptr) {
        // Built from the byte code.
        CScriptBuilder builder;
        s_BindingScript = script;
        if (builder.StartNewModule(g_Engine, script->m_Name) < 0) {
            result = false;
            goto end;
        }
        s_BindingScript = script;
        if (builder.GetModule()->LoadByteCode(script->m_Stream, nullptr) < 0) {
            g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR,
                                   "Script failed to load byte code.");
            result = false;
            goto end;
        }
        // The file of a precompiled script is not needed once its byte code is loaded.
        if (script->m_Precompiled) {
            File* file = script->m_File;
            file->~File();
            mem::g_Manager->GetAllocator(SCRIPT_HEAP)->Free(file);
            script->m_File = nullptr;
        }
    }
    {
        script->m_Module = g_Engine->GetModule(script->m_Name, asGM_ONLY_IF_EXISTS);
        script->m_Module->SetCustomPointer(script);
        s32 time = g_ProxyAS->GetMilliSeconds(g_ProxyAS->GetTick() - start);
        script->m_CompileTime = time;
        m_CompileTime += time;

        if (m_ThreadBuild) {
        }
        m_ScriptMutex.Lock();
        start = g_ProxyAS->GetTick();
        bindScript(script);
        // The scripts built before it can bind the functions they import from it now.
        for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
            if (other->m_Built) {
                bindScript(other);
            }
        }
        time = g_ProxyAS->GetMilliSeconds(g_ProxyAS->GetTick() - start);
        script->m_BindTime = time;
        m_BindTime += time;
        if (m_ThreadBuild) {
        }
        m_ScriptMutex.Unlock();
        result = true;
        script->m_Built = true;
    }
end:
    popContext();
    return result;
}

/** context->m_Script = ScriptHandle(owner), written out (constructor and operator=). */
// FAKE: as in createContext, the entry pointer and the serial's byte offset pass through FAKE_VALUE, so the
// pointer is read at [entry, #8] and both serial reads share one `lsl` offset off the table, as in main.
static inline __attribute__((always_inline)) void SetScript(Context* context, Script* owner) {
    Script* ptr = nullptr;
    u32 slot;
    HandleEntry* entry;
    if (owner != nullptr) {
        slot = owner->m_HandleIndex;
        if (slot != HandlePtr::INVALID_INDEX) {
            entry = g_HandleTable + slot;
            FAKE_VALUE(entry);  // FAKE: the entry pointer stays a value of its own (see above)
            if (entry->ptr == owner) {
                goto found;
            }
        }
    }
    context->m_Script.m_Serial = 0;
    context->m_Script.m_Index = HandlePtr::INVALID_INDEX;
    goto done;
found: {
    u64 offset = slot * sizeof(HandleEntry);
    FAKE_VALUE(offset);  // FAKE: both serial reads share one offset (see above)
    const u64* serial =
        reinterpret_cast<const u64*>(reinterpret_cast<const char*>(g_HandleTable) + offset);
    u64 value = *serial;
    context->m_Script.m_Serial = value;
    context->m_Script.m_Index = slot;
    if (entry->ptr != nullptr) {
        ptr = *serial == value ? static_cast<Script*>(entry->ptr) : nullptr;
    }
}
done:
    context->m_Script.m_Ptr = ptr;
}

/**
 * The context in a free slot of the pool, named `name` and in list `priority`, for `owner`; null
 * when the script has no module. `serial` appends the context's address to the name.
 */
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) bool Manager::newContext(Context* context, const ContextHandle& handle,
                                                              const char* name, Script* owner, s32 priority,
                                                              bool serial) {
    char text[0x80];
    const char* contextName = name;
    if (serial) {
        sprintf(text, "%s_%16zx", name, reinterpret_cast<size_t>(context));
        contextName = text;
    }
    pushContext(handle.get());
    context->initialize(contextName, g_Engine->CreateContext(), priority);
    popContext();
    SetScript(context, owner);
    context->m_Module = owner->m_Module;
    return context->m_Module != nullptr;
}

/** Prepares `context` to run `func` (on `object` for a method) and adds it to its list. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) ContextHandle Manager::startContext(Context* context,
                                                                      const ContextHandle& handle,
                                                                      asIScriptFunction* func, void* object,
                                                                      bool method, s32 runCtrl, u64 flags) {
    pushContext(handle.get());
    context->m_Function = func;
    context->m_ScriptContext->Prepare(func);
    if (method) {
        context->m_ScriptContext->SetObject(object);
    }
    popContext();
    context->m_State = Context::STATE_RUNNING;
    context->m_ScriptContext->SetCustomFlag(true);
    context->m_RunCtrl = runCtrl;
    context->m_Flags = (context->m_Flags & ~(Context::FLAG_LATE | Context::FLAG_MULTI_THREAD)) |
                       ((flags & 1) ? Context::FLAG_LATE : 0) |
                       ((flags & 2) ? 0 : Context::FLAG_MULTI_THREAD);
    m_ScriptMutex.Lock();
    Context** link = &m_ContextLists[context->m_Priority];
    Context* last = *link;
    if (last == nullptr) {
        *link = context;
    } else {
        while (last->m_Next != nullptr) {
            last = last->m_Next;
        }
        last->m_Next = context;
    }
    m_ScriptMutex.Unlock();
    return ContextHandle(handle.get());
}

/**
 * The same as the first form, but the context is named `name` as it is (no serial number is appended)
 * and a context of that name is looked up first.
 */
ContextHandle Manager::createNamedContext(const char* name, const ScriptHandle& script,
                                          const char* decl, s32 priority, s32 runCtrl, u64 flags) {
    Script* owner = script.get();
    if (findContext(name).get() != nullptr) {
        return ContextHandle();
    }
    asIScriptFunction* func = findFunction(owner, decl, nullptr, false);
    if (func == nullptr) {
        m_ScriptMutex.Lock();
        // FAKE: empty asm (no code). Its slots make the priority's live range at least as long as the
        // owner's, so the register allocator takes the priority first, as in main.
        FAKE_USE_VOLATILE(decl);
        for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
            if (other->m_GlobalSearch &&
                (func = findFunction(other, decl, nullptr, false)) != nullptr) {
                m_ScriptMutex.Unlock();
                owner = other;
                goto found_func;
            }
        }
        m_ScriptMutex.Unlock();
        {
            // The message is gone before the empty handle is made.
            char text[0x80];
            sprintf(text, "[%s:%s] %s 関数が見つかりません！", name,
                    owner == nullptr ? "null" : owner->m_Name, decl);
            PrintError(std::string(text));
        }
        return ContextHandle();
    }
found_func:
    Context* context = new (m_ContextAlloc.m_List.alloc()) Context(this);
    ContextHandle handle(context);
    if (!newContext(context, handle, name, owner, priority, false)) {
        return ContextHandle();
    }
    strcpy(context->m_FunctionDecl, decl);
    return startContext(context, handle, func, nullptr, false, runCtrl, flags);
}

// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) ContextHandle Manager::createContext(const char* name, const ScriptHandle& script, const char* decl,
                                     asIScriptFunction* func, s32 priority, s32 runCtrl, u64 flags) {
    if (func == nullptr) {
        return createContext(name, script, decl, priority, runCtrl, static_cast<u32>(flags));
    }

    Context* context = new (m_ContextAlloc.m_List.alloc()) Context(this);
    ContextHandle handle(context);

    char text[0x80];
    sprintf(text, "%s_%16zx", name, reinterpret_cast<size_t>(context));
    pushContext(handle.get());
    context->initialize(text, g_Engine->CreateContext(), priority);
    popContext();

    context->m_Script = script;
    context->m_Module = script->m_Module;
    if (context->m_Module == nullptr) {
        return ContextHandle();
    }
    strcpy(context->m_FunctionDecl, decl);
    pushContext(handle.get());
    context->m_Function = func;
    context->m_ScriptContext->Prepare(func);
    popContext();
    context->m_State = Context::STATE_RUNNING;
    context->m_ScriptContext->SetCustomFlag(true);
    context->m_RunCtrl = runCtrl;
    context->m_Flags = (context->m_Flags & ~(Context::FLAG_LATE | Context::FLAG_MULTI_THREAD)) |
                       ((flags & 1) ? Context::FLAG_LATE : 0) |
                       ((flags & 2) ? 0 : Context::FLAG_MULTI_THREAD);

    m_ScriptMutex.Lock();
    Context** link = &m_ContextLists[context->m_Priority];
    Context* last = *link;
    if (last == nullptr) {
        *link = context;
    } else {
        while (last->m_Next != nullptr) {
            last = last->m_Next;
        }
        last->m_Next = context;
    }
    m_ScriptMutex.Unlock();
    return ContextHandle(handle.get());
}

/**
 * createContext for the method `decl` of the class `type` in namespace `ns`, and the same that first
 * looks for a context named `name`. `object` is passed on but not read here.
 */
ContextHandle Manager::createMethodContext(const char* name, const ScriptHandle& script,
                                           void* object, const char* ns, const char* type,
                                           const char* decl, s32 priority, s32 runCtrl, u64 flags) {
    Script* owner = script.get();
    asIScriptFunction* func = findMethod(owner, ns, type, decl);
    if (func == nullptr) {
        m_ScriptMutex.Lock();
        for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
            if ((func = findMethod(other, ns, type, decl)) != nullptr) {
                m_ScriptMutex.Unlock();
                owner = other;
                goto found;
            }
        }
        m_ScriptMutex.Unlock();
        {
            // The message is gone before the empty handle is made.
            char text[0x80];
            sprintf(text, "[%s:%s] %s 関数が見つかりません！", name,
                    owner == nullptr ? "null" : owner->m_Name, decl);
            PrintError(std::string(text));
        }
        return ContextHandle();
    }
found:
    Context* context = new (m_ContextAlloc.m_List.alloc()) Context(this);
    ContextHandle handle(context);
    if (!newContext(context, handle, name, owner, priority, true)) {
        return ContextHandle();
    }
    strcpy(context->m_FunctionDecl, decl);
    return startContext(context, handle, func, object, true, runCtrl, flags);
}

/**
 * Makes a context for a method of a script class, run on `object`. The handle is empty when a context of
 * this name exists or the method does not.
 */
ContextHandle Manager::createNamedMethodContext(const char* name, const ScriptHandle& script,
                                                void* object, const char* ns, const char* type,
                                                const char* decl, s32 priority, s32 runCtrl,
                                                u64 flags) {
    Script* owner = script.get();
    if (findContext(name).get() != nullptr) {
        return ContextHandle();
    }
    asIScriptFunction* func = findMethod(owner, ns, type, decl);
    if (func == nullptr) {
        m_ScriptMutex.Lock();
        for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
            if ((func = findMethod(other, ns, type, decl)) != nullptr) {
                m_ScriptMutex.Unlock();
                owner = other;
                goto found;
            }
        }
        m_ScriptMutex.Unlock();
        {
            // The message is gone before the empty handle is made.
            char text[0x80];
            sprintf(text, "[%s:%s] %s 関数が見つかりません！", name,
                    owner == nullptr ? "null" : owner->m_Name, decl);
            PrintError(std::string(text));
        }
        return ContextHandle();
    }
found:
    Context* context = new (m_ContextAlloc.m_List.alloc()) Context(this);
    ContextHandle handle(context);
    if (!newContext(context, handle, name, owner, priority, false)) {
        return ContextHandle();
    }
    strcpy(context->m_FunctionDecl, decl);
    return startContext(context, handle, func, object, true, runCtrl, flags);
}

/** One more use of a loaded script, and one more of its imports with its first. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void AddUse(const ScriptHandle& script) {
    script.lookup()->m_BuildState++;
    if (script.lookup()->m_BuildState == 1) {
        for (s32 i = 0; i < script.lookup()->m_ImportCount; i++) {
            script.lookup()->m_Imports[i].lookup()->m_BuildState++;
        }
    }
}

/**
 * Takes a free slot of the script pool: FastAlloc::List::alloc with the slot's address as an offset
 * from the buffer. alloc adds it up as an integer, which the other pools' users need; with that, the
 * allocator's load in NewScript moves up past the stores to the new script.
 */
static inline Script* AllocScript(FastAlloc<Script, 0>::List& list) {
    nn::os::LockMutex(&list.m_Mutex);
    s32 index = list.m_Indices[list.m_Used];
    list.m_Indices[list.m_Used++] = -1;
    nn::os::UnlockMutex(&list.m_Mutex);
    return reinterpret_cast<Script*>(reinterpret_cast<u8*>(list.m_Buffer) + index * sizeof(Script));
}

/** A new script in a slot of the pool. */
static inline Script* CreateScript(Manager* manager) {
    return new (AllocScript(manager->m_ScriptAlloc.m_List)) Script(manager);
}

/**
 * Sets up the new script `script` named `name` for the file `path`, with its as::File (not loaded
 * yet).
 */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void InitScript(Script* script, const char* name,
                                                              const char* path, bool persistent) {
    if (name == nullptr) {
        script->m_Name[0] = '\0';
    } else {
        strcpy(script->m_Name, name);
    }
    strcpy(script->m_Path, path);
    script->m_File = nullptr;
    script->m_Stream = nullptr;
    script->m_Next = nullptr;
    script->m_Deferred = false;
    script->m_Bound = false;
    script->reserved_142 = false;
    script->m_ImportCount = 0;
    script->m_BuildState = 0;
    script->m_FromFile = false;
    script->m_Loaded = false;
    script->m_Built = false;
    script->m_Persistent = persistent;
    script->m_GlobalSearch = false;
    script->m_Precompiled = false;
    script->m_File = new (mem::g_Manager->Alloc(sizeof(File), 0x20, SCRIPT_HEAP)) File(path);
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline ScriptHandle NewScript(Manager* manager, const char* name,
                                                                  const char* path, bool persistent) {
    Script* script = CreateScript(manager);
    ScriptHandle handle(script);
    InitScript(script, name, path, persistent);
    return handle;
}

/** Puts `script` at the end of the list, with its first use. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void AddScript(Manager* manager, Script* script) {
    script->m_BuildState++;
    manager->m_ScriptMutex.Lock();
    // FAKE: the links are read as HandlePtr*. Read as Script*, LICM sinks the address of the last link
    // out of the loop; main keeps it in a register there.
    HandlePtr** link = reinterpret_cast<HandlePtr**>(&manager->m_Scripts);
    while (*link != nullptr) {
        link = reinterpret_cast<HandlePtr**>(&static_cast<Script*>(*link)->m_Next);
    }
    *link = script;
    manager->m_ScriptMutex.Unlock();
}

/** Frees a script whose file did not load. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void Manager::freeScript(Script* script) {
    script->finalize();
    script->~Script();
    m_ScriptAlloc.m_List.free(script);
}

/** Reads the header of a loaded script file: its byte code and the names of its imports. */
static inline const ScriptFileHeader* ReadScriptHeader(Manager* manager, Script* script) {
    const ScriptFileHeader* header =
        reinterpret_cast<const ScriptFileHeader*>(script->m_File->getData());
    if (header->magic[0] == 'A' && header->magic[1] == 'S' && header->magic[2] == 'F' &&
        header->magic[3] == 1) {
        script->m_Precompiled = true;
    }
    const u8* code = reinterpret_cast<const u8*>(header) + (header->codeOffset[3] << 24) +
                     (header->codeOffset[2] << 16) + (header->codeOffset[1] << 8) +
                     header->codeOffset[0];
    s32 size = header->codeSize;
    script->m_Stream = new (manager->m_StreamAlloc.m_List.alloc()) MemoryStream(code, size);
    return header;
}

/** Loads a precompiled script file and the scripts it imports at once. */
ScriptHandle Manager::loadPrecompiledScript(const char* path, bool persistent, bool globalSearch) {
    std::string fileName(GetScriptName(path).c_str());
    const char* name = fileName.c_str();
    ScriptHandle found = findScript(name);
    if (found.lookup() != nullptr) {
        if (strcmp(path, found.lookup()->m_Path) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(found, true);
        }
        AddUse(found);
        return ScriptHandle(found.lookup());
    }
    ScriptHandle byPath = findScriptByPath(path);
    if (byPath.lookup() != nullptr) {
        if ((name == nullptr && byPath.lookup()->m_Name[0] != '\0') ||
            strcmp(name, byPath.lookup()->m_Name) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(byPath, true);
        }
        AddUse(byPath);
        return ScriptHandle(byPath.lookup());
    }
    Script* script = CreateScript(this);
    ScriptHandle handle(script);
    InitScript(script, name, path, persistent);
    script->m_File->loadAsync();
    if (script->m_File->getData() == nullptr) {
        freeScript(script);
        return ScriptHandle();
    }
    const ScriptFileHeader* header = ReadScriptHeader(this, script);
    script->m_GlobalSearch = globalSearch;
    script->m_FromFile = true;
    AddScript(this, script);
    script->m_ImportCount = header->importCount;
    for (s32 i = 0; i < script->m_ImportCount; i++) {
        strcpy(script->m_ImportNames[i], header->importNames[i]);
        char importPath[0x100];
        sprintf(importPath, "contents:/%s", script->m_ImportNames[i]);
        ScriptHandle import =
            loadPrecompiledScript(importPath, script->m_Persistent, script->m_GlobalSearch);
        ScriptHandle& slot = script->m_Imports[i];
        slot.m_Serial = import.m_Serial;
        slot.m_Index = import.m_Index;
        slot.m_Ptr = slot.lookup();
    }
    script->m_Loaded = true;
    {
        ScriptHandle result(handle.lookup());
        // FAKE: the asm keeps the return slot's address, so the slot is not marked nocapture. The
        // import loop's stores to the script then stay ahead of its next read of the handle it was
        // given.
        FAKE_USE_VOLATILE(&result);
        return result;
    }
}

/**
 * The script of the file `path`, loaded if it is not yet; `persistent` and `globalSearch` are the new
 * script's m_Persistent and m_GlobalSearch.
 */
ScriptHandle Manager::loadScriptFile(const char* path, bool persistent, bool globalSearch) {
    std::string fileName(GetScriptName(path).c_str());
    const char* name = fileName.c_str();
    ScriptHandle found = findScript(name);
    if (found.lookup() != nullptr) {
        if (strcmp(path, found.lookup()->m_Path) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(found, true);
        }
        AddUse(found);
        return ScriptHandle(found.lookup());
    }
    ScriptHandle byPath = findScriptByPath(path);
    if (byPath.lookup() != nullptr) {
        if ((name == nullptr && byPath.lookup()->m_Name[0] != '\0') ||
            strcmp(name, byPath.lookup()->m_Name) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(byPath, true);
        }
        AddUse(byPath);
        return ScriptHandle(byPath.lookup());
    }
    ScriptHandle handle = NewScript(this, name, path, persistent);
    Script* script = handle.m_Ptr;
    script->m_File->load();
    script->m_GlobalSearch = globalSearch;
    script->m_Deferred = true;
    script->m_FromFile = true;
    AddScript(this, script);
    return ScriptHandle(handle.lookup());
}

/**
 * The script named `path`: a ".bin" path goes to loadScriptFile, any other is looked up by name first.
 * openScriptNow loads the file before it returns.
 */
ScriptHandle Manager::openScript(const char* path, bool persistent, bool globalSearch) {
    if (strstr(path, ".bin") != nullptr) {
        return loadScriptFile(path, persistent, globalSearch);
    }
    std::string fileName(GetScriptName(path).c_str());
    const char* name = fileName.c_str();
    ScriptHandle found = findScript(name);
    if (found.lookup() != nullptr) {
        if (strcmp(path, found.lookup()->m_Path) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(found, true);
        }
        AddUse(found);
        return ScriptHandle(found.lookup());
    }
    ScriptHandle byPath = findScriptByPath(path);
    if (byPath.lookup() != nullptr) {
        if ((name == nullptr && byPath.lookup()->m_Name[0] != '\0') ||
            strcmp(name, byPath.lookup()->m_Name) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(byPath, true);
        }
        AddUse(byPath);
        return ScriptHandle(byPath.lookup());
    }
    // A source script.
    ScriptHandle handle = NewScript(this, name, path, persistent);
    Script* script = handle.m_Ptr;
    script->m_File->load();
    script->m_GlobalSearch = globalSearch;
    script->m_Deferred = true;
    AddScript(this, script);
    return ScriptHandle(handle.lookup());
}

/**
 * Loads the script file `path` at once, or gives the loaded one of the same name; a `.bin` file is
 * loaded as precompiled code.
 */
ScriptHandle Manager::openScriptNow(const char* path, bool persistent, bool globalSearch) {
    if (strstr(path, ".bin") != nullptr) {
        return loadPrecompiledScript(path, persistent, globalSearch);
    }
    std::string fileName(GetScriptName(path).c_str());
    const char* name = fileName.c_str();
    ScriptHandle found = findScript(name);
    if (found.lookup() != nullptr) {
        if (strcmp(path, found.lookup()->m_Path) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(found, true);
        }
        AddUse(found);
        return ScriptHandle(found.lookup());
    }
    ScriptHandle byPath = findScriptByPath(path);
    if (byPath.lookup() != nullptr) {
        if ((name == nullptr && byPath.lookup()->m_Name[0] != '\0') ||
            strcmp(name, byPath.lookup()->m_Name) != 0) {
            return ScriptHandle();
        }
        if (globalSearch) {
            setGlobalSearch(byPath, true);
        }
        AddUse(byPath);
        return ScriptHandle(byPath.lookup());
    }
    // A source script, loaded at once.
    ScriptHandle handle = NewScript(this, name, path, persistent);
    Script* script = handle.m_Ptr;
    script->m_File->loadAsync();
    if (script->m_File->getData() == nullptr) {
        freeScript(script);
        return ScriptHandle();
    }
    script->m_GlobalSearch = globalSearch;
    AddScript(this, script);
    script->m_Loaded = true;
    return ScriptHandle(handle.lookup());
}

/** Gives the script engine the next `size` bytes of the precompiled code. */
int MemoryStream::Read(void* ptr, asUINT size) {
    memcpy(ptr, m_Buffer + m_Position, size);
    m_Position += size;
    return size;
}

/** Never used: precompiled code is only read. */
int MemoryStream::Write(const void* ptr, asUINT size) {
    return 0;
}

MemoryStream::~MemoryStream() {}

}  // namespace as
