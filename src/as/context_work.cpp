// as::Context: the release of what a context owns (0x71003bbc54).

#include "as/context.h"

#include "as/memory.h"
#include "as/variable.h"

namespace as {

void Context::finalize() {
    if (m_ScriptContext != nullptr) {
        m_ScriptContext->Release();
        m_ScriptContext = nullptr;
    }
    m_ExitArg.reset();
    m_NativeWork.reset();
    m_NativeWork2.reset();
    for (s32 i = 0; i < NATIVE_WORK_COUNT; i++) {
        m_NativeWorks[i].reset();
    }
    m_TimerWork.reset();
    for (s32 i = 0; i < TIMER_WORK_COUNT; i++) {
        m_TimerWorks[i].reset();
    }
    for (s32 i = 0; i < LOCAL_WORK_COUNT; i++) {
        m_LocalWork[i].reset();
    }
    if (m_Owned != nullptr) {
        m_Owned->~Owned();
        PoolFree(m_Owned);
        m_Owned = nullptr;
    }
}

}  // namespace as
