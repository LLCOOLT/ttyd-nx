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

/** Takes the script engine's lock. */
void ProxyAS::Lock() {
    m_Manager->m_ProxyMutex.Lock();
}

/** Gives the script engine's lock back. */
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

/** Stops the base timer. Nothing calls it. */
void ProxyAS::SetFlags() {
    sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE];
    timer.m_IsPaused = false;
    timer.m_IsStopped = true;
}

/** Frees the thread-local slot that holds each thread's number. */
ProxyAS::~ProxyAS() {
    nn::os::FreeTlsSlot(m_ThreadIndexSlot);
}

/** The current system tick. */
long ProxyAS::GetTick() {
    return nn::os::GetSystemTick().m_Value;
}

/** The milliseconds in `tick` system ticks. */
int ProxyAS::GetMilliSeconds(long tick) {
    nn::os::Tick value = {tick};
    return nn::os::ConvertToTimeSpan(value).m_NanoSeconds / 1000000;
}

/** The microseconds in `tick` system ticks. */
int ProxyAS::GetMicroSeconds(long tick) {
    nn::os::Tick value = {tick};
    return nn::os::ConvertToTimeSpan(value).m_NanoSeconds / 1000;
}

/** Lets the calling thread sleep. */
void ProxyAS::Sleep(int milliSeconds) {
    nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(milliSeconds));
}

/** The number of the calling thread, which picks its current script context. */
int ProxyAS::GetThreadIndex() {
    return nn::os::GetTlsValue(m_ThreadIndexSlot);
}

/** Prints nothing in this build. */
void ProxyAS::Printf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    va_end(args);
}

}  // namespace as
