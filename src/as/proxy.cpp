// as::ProxyAS: what AngelScript asks of the game (locking, time, the current thread).

#include "as/proxy.h"

#include <stdarg.h>

#include "as/context.h"
#include "as/manager.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_Tick.h"
#include "script/game.h"
#include "sys/time/manager.h"

namespace as {

void ProxyAS::Lock() {
    m_Manager->m_ProxyMutex.Lock();
}

void ProxyAS::Unlock() {
    m_Manager->m_ProxyMutex.Unlock();
}

/** The AngelScript context of the script the calling thread runs, or null. */
void* ProxyAS::GetCurrentContextData() {
    if (m_Manager->getCurrentContext() == nullptr) {
        return nullptr;
    }
    return m_Manager->getRunningContext()->m_ScriptContext;
}

void ProxyAS::SetFlags() {
    sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[1];
    timer.m_IsPaused = false;
    timer.m_IsStopped = true;
}

ProxyAS::~ProxyAS() {
    nn::os::FreeTlsSlot(m_ThreadIndexSlot);
}

long ProxyAS::GetTick() {
    return nn::os::GetSystemTick().m_Value;
}

int ProxyAS::GetMilliSeconds(long tick) {
    nn::os::Tick value = {tick};
    return nn::os::ConvertToTimeSpan(value).m_NanoSeconds / 1000000;
}

int ProxyAS::GetMicroSeconds(long tick) {
    nn::os::Tick value = {tick};
    return nn::os::ConvertToTimeSpan(value).m_NanoSeconds / 1000;
}

void ProxyAS::Sleep(int milliSeconds) {
    nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(milliSeconds));
}

int ProxyAS::GetThreadIndex() {
    return nn::os::GetTlsValue(m_ThreadIndexSlot);
}

/** Reports nothing in the release build. */
void ProxyAS::Printf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    va_end(args);
}

}  // namespace as
