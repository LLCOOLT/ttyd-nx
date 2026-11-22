// The script manager (as::Manager), its handle table entries (as::HandlePtr) and its globals.

#include "as/context.h"

#include <string.h>

#include "as/handle.h"
#include "as/manager.h"
#include "as/memory_stream.h"
#include "as/script.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"

namespace as {

IProxy* g_ProxyAS;

namespace {
// A variable holding the int 0, which nothing in main reads (0x710251c830).
Variable s_ZeroVariable(0);
}  // namespace

Manager* g_Manager;
bool g_ManagerExists;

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

void Manager::executeContext(const ContextHandle& handle) {
    Context* context = handle.operator->();
    if (context->m_State == Context::STATE_RUNNING) {
        executeContext(context, false, std::function<void(Context*)>(), false);
    }
    executeInherited();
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
