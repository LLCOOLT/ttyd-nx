// The script manager (as::Manager), its handle table entries (as::HandlePtr) and its globals.

#include "as/context.h"

#include <stdio.h>
#include <string.h>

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

Manager* g_Manager;
bool g_ManagerExists;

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

HandlePtr::~HandlePtr() {
    if (m_HandleIndex != INVALID_INDEX) {
        HandleEntry& entry = g_HandleTable[m_HandleIndex];
        if (entry.serial != 0 && entry.ptr == this) {
            entry.serial = 0;
            entry.ptr = nullptr;
        }
    }
}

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
