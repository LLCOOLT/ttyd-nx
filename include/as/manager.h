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
#include "types.h"

namespace as {

class Context;
class ContextHandle;

const s32 THREAD_COUNT = 32;
const s32 CONTEXT_STACK_DEPTH = 16;

class Manager {
public:
    virtual ~Manager();

    // Stops a running context (0x71002fc1d0), it and the contexts it started (0x71002fce80),
    // or only the contexts it started (0x71002fd1bc). `runExit` lets the context's exit
    // function run if it has one. Not decompiled yet.
    void stopContext(const ContextHandle& handle, bool runExit);
    void stopContextTree(const ContextHandle& handle, bool runExit);
    void stopChildren(const ContextHandle& handle, bool runExit);

    // The context the calling thread is executing, or null outside a script. The AngelScript
    // context's custom pointer holds its as::Context.
    Context* getCurrentContext() {
        if (g_Proxy == nullptr) {
            return nullptr;
        }
        // FAKE: the index is used zero-extended (uxtw), so the game's IProxy::GetThreadIndex
        // probably returns an unsigned int; lib/angelscript's as_proxy.h declares int.
        u32 thread = g_Proxy->GetThreadIndex();
        asIScriptContext* context = m_CurrentContexts[thread];
        if (context == nullptr) {
            return nullptr;
        }
        return static_cast<Context*>(context->GetCustomPointer());
    }

    // The same without the null checks: only valid while the thread runs a script.
    Context* getRunningContext() {
        // FAKE: as in getCurrentContext.
        u32 thread = g_Proxy->GetThreadIndex();
        return static_cast<Context*>(m_CurrentContexts[thread]->GetCustomPointer());
    }


    u8 pad_8[0x120 - 0x8];
    asIScriptContext* m_ContextStacks[THREAD_COUNT][CONTEXT_STACK_DEPTH];
    asIScriptContext* m_CurrentContexts[THREAD_COUNT];
    s32 m_ContextDepths[THREAD_COUNT];
    u8 pad_12a0[0x1490 - 0x12a0];
};

// The manager in use (0x710251c8f8).
extern Manager* g_Manager;

}  // namespace as
