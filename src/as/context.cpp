// The script manager (as::Manager), its handle table entries (as::HandlePtr) and its globals.

#include "as/context.h"

#include <stdio.h>
#include <string.h>
#include <string>

#include "as/executer.h"
#include "as/file.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/memory_stream.h"
#include "as/proxy.h"
#include "as/script.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/os/os_ThreadLocalStorage.h"

namespace as {

IProxy* g_ProxyAS;

namespace {
// A variable holding the int 0, which nothing in main reads (0x710251c830).
Variable s_ZeroVariable(0);
}  // namespace

// FAKE: Variable::reset is defined in this file, the first of the link that emits Variable's
// destructors: their copies of this file are the ones the link keeps, and the deleting
// destructor (0x7100208244) only matches when reset() is inlined at compile time. The
// destructors of Script, Context and HandlePtr are in context_work.cpp, where reset() is a call
// at compile time (docs/FAKES.md).
void Variable::reset() {
    clear();
}

Manager* g_Manager;
bool g_ManagerExists;
s32 g_FrameBuildCount;
volatile u32 g_UpdateCount;

// The engine's message callback (0x71002f4dcc), which executeContext also calls for an
// exception. A message about a script with source that a script runs reads the source; nothing
// uses it in the release build.
static void MessageCallback(const asSMessageInfo* msg) {
    if (Context::current() == nullptr) {
        return;
    }
    ScriptHandle handle = g_Manager->findScript(msg->section);
    Script* script = handle.get();
    if (script != nullptr && !script->m_Precompiled && msg->row < 0x4000) {
        script->m_File->getData();
    }
}

Manager::~Manager() {
    finalize();
    g_ManagerExists = false;
}

// FAKE: noinline keeps ThinLTO from importing it into its callers, whose code changes once they
// can see it (search_function, 0x710031afb0); main's callers were not affected.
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

ScriptHandle Manager::findScriptByPath(const char* path) {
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

void Manager::setGlobalSearch(const ScriptHandle& script, bool global) {
    for (Script* other = m_Scripts; other != nullptr; other = other->m_Next) {
        other->m_SearchChanged = true;
    }
    setGlobalSearch(script.get(), global);
}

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

inline void Manager::waitForBuilds() {
    if (m_ThreadBuild) {
        m_ScriptMutex.Lock();
        for (;;) {
            Script* script;
            for (script = m_Scripts; script != nullptr; script = script->m_Next) {
                if (script->m_BuildState < 1) {
                    break;
                }
            }
            if (script == nullptr) {
                break;
            }
            m_ScriptMutex.Unlock();
            g_ProxyAS->Sleep(1);
            m_ScriptMutex.Lock();
        }
        m_ScriptMutex.Unlock();
    }
}

void Manager::beginConfigGroup(const char* name) {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->BeginConfigGroup(name);
    m_EngineMutex.Unlock();
}

void Manager::endConfigGroup() {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->EndConfigGroup();
    m_EngineMutex.Unlock();
}

void Manager::removeConfigGroup(const char* name) {
    waitForBuilds();
    m_EngineMutex.Lock();
    g_Engine->RemoveConfigGroup(name);
    m_EngineMutex.Unlock();
}

// Not matched yet: main does not merge the two stores of the current context that pushContext
// makes for a context and for null (SimplifyCFG sinks them here into one block), and it lays the
// exception's buffers out the other way round. The callers match once it is defined.
s32 Manager::executeContext(Context* context, bool immediate,
                            const std::function<void(Context*)>& onReturn, bool checkSkip) {
    if (!immediate) {
        if (context->m_State == Context::STATE_RUNNING) {
            if (context->m_PauseCount != 0) {
                return 0;
            }
            if ((context->m_FrameRunCtrl & context->m_RunCtrl) != 0) {
                return 0;
            }
            if ((context->m_HeldRunCtrl & context->m_RunCtrl) != 0) {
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
    // The tests are written in the reverse of the order main makes them.
    if (status == asEXECUTION_EXCEPTION) {
        asSMessageInfo info;
        info.type = asMSGTYPE_ERROR;
        const char* section;
        info.row = context->m_ScriptContext->GetExceptionLineNumber(&info.col, &section);
        char path[0x100];
        sprintf(path, "script/%s", section);
        info.section = path;
        char message[0x100];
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
                    while (!dispatch(context)) {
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
        while (isExecuting()) {
            nn::os::YieldThread();
        }
    }
    m_ScriptMutex.Lock();
    bool full = m_FullGarbageCollect;
    g_Engine->GarbageCollect(full ? asGC_FULL_CYCLE : asGC_ONE_STEP, 1);
    m_ScriptMutex.Unlock();
}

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
                child->m_Parent = context->m_Parent;
            }
        }
        m_ScriptMutex.Unlock();
    }

    m_ScriptMutex.Lock();
    bool result;
    Context* other = m_ContextLists[context->m_Priority];
    if (other == nullptr) {
        result = false;
        goto end;
    }
    if (other == context) {
        m_ContextLists[context->m_Priority] = context->m_Next;
    } else {
        Context* prev;
        do {
            prev = other;
            other = prev->m_Next;
            if (other == nullptr) {
                result = false;
                goto end;
            }
        } while (other != context);
        prev->m_Next = context->m_Next;
    }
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
    result = true;
end:
    m_ScriptMutex.Unlock();
    return result;
}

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
    Script* prev = nullptr;
    for (Script* other = m_Scripts; other != nullptr; prev = other, other = other->m_Next) {
        if (other != script) {
            continue;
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
                    g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR,
                                           "Script failed to DiscardModule.");
                }
            }
        } else {
            m_Scripts = script->m_Next;
            if (script->m_Built) {
                m_ScriptMutex.Unlock();
                s32 result = g_Engine->DiscardModule(script->m_Name);
                m_ScriptMutex.Lock();
                if (result < 0) {
                    g_Engine->WriteMessage(script->m_Name, 0, 0, asMSGTYPE_ERROR,
                                           "Script failed to DiscardModule.");
                }
            }
        }
        m_DiscardTime += g_ProxyAS->GetMilliSeconds(g_ProxyAS->GetTick() - start);
        // Main reads the flag here and does nothing with it.
        if (m_ThreadBuild) {
        }
        script->finalize();
        script->~Script();
        m_ScriptAlloc.m_List.free(script);
        break;
    }
    m_ScriptMutex.Unlock();
}

void Manager::executeContext(const ContextHandle& handle) {
    Context* context = handle.operator->();
    if (context->m_State == Context::STATE_RUNNING) {
        executeContext(context, false, std::function<void(Context*)>(), false);
    }
    executeInherited();
}

ContextHandle Manager::findContext(const char* name) {
    if (name != nullptr && name[0] != '\0') {
        for (s32 i = 0; i < PRIORITY_COUNT; i++) {
            m_ScriptMutex.Lock();
            for (Context* context = m_ContextLists[i]; context != nullptr;
                 context = context->m_Next) {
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

// Not matched yet: main computes the abort handler's buffer address after the handler call (ours
// keeps it in a callee-saved register across the call); the same for stopContextTree. Their
// callers match once they are defined.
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
                    std::string message(text);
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
    context->m_Script = ScriptHandle(owner);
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

void Manager::runExitFunction(Context* context) {
    if (!(context->m_Flags & Context::FLAG_EXIT)) {
        return;
    }
    ContextHandle handle = createContext("", context->m_Script, context->m_ExitFunc,
                                         context->m_Priority, 0x8000, 2);

    // The exit function runs with the characters and the work of the context.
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
        handle.get()->m_LocalWork[i].setVariable(context->m_LocalWork[i]);
    }
    for (u32 i = 0; i < sizeof(context->m_ExitData); i++) {
        handle->m_ExitData[i] = context->m_ExitData[i];
    }
    if (context->m_ExitArg.m_Type == Variable::TYPE_ANY) {
        handle->m_ScriptContext->SetArgObject(0, context->m_ExitArg.m_Value.any);
    }

    do {
        executeContext(handle.get(), true, std::function<void(Context*)>(), false);
    } while (handle.get()->m_State != Context::STATE_ENDED);
    destroyContext(handle.get());
}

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

int MemoryStream::Read(void* ptr, asUINT size) {
    memcpy(ptr, m_Buffer + m_Position, size);
    m_Position += size;
    return size;
}

int MemoryStream::Write(const void* ptr, asUINT size) {
    return 0;
}

MemoryStream::~MemoryStream() {}

}  // namespace as
