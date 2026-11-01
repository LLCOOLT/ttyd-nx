#include "sys/time/manager.h"

#include "nn/os/os_Tick.h"
#include "sys/system.h"

namespace sys {
namespace time {

Manager* g_Manager;

void Timer::Update() {
    if (m_Frame != g_Counter) {
        m_Frame = g_Counter;
        u32 active = GetActiveSystemFlags();
        f32 rate = 0.0f;
        if ((m_StopFlags & active) == 0) {
            rate = m_Parent != nullptr ? m_Parent->m_Rate : 1.0f;
        }
        m_StopFlags |= m_PendingStopFlags & ~active;
        m_PendingStopFlags &= active;
        m_Rate = rate * m_Scale;
    }
    if (m_UseFixedRate) {
        m_Rate = m_FixedRate * m_Scale;
    }
    if (m_IsPaused) {
        if (m_StepOnce) {
            m_StepOnce = false;
        } else {
            m_Rate = 0.0f;
        }
    }
    if (m_IsStopped) {
        m_Rate = 0.0f;
    }
    s64 ticks = static_cast<s64>(static_cast<f64>(m_Rate) / 60.0 *
                                 static_cast<f64>(nn::os::GetSystemTickFrequency()));
    m_TotalTicks += ticks;
    m_DeltaTicks = ticks;
}

Manager::Manager()
    : m_DeltaTick(0),
      m_LastTick(0),
      m_TotalTick(0),
      m_Timers{
          Timer(nullptr, 0, true),
          Timer(&m_Timers[0], 0, false),
          Timer(&m_Timers[1], 0, false),
          Timer(&m_Timers[1], 0, false),
          Timer(&m_Timers[1], SYSTEM_FLAG_MENU, false),
      },
      m_MaxFrameStep(4) {}

Manager::~Manager() {}

Manager* Manager::Create() {
    Manager* manager = new Manager();
    nn::os::GetSystemTick();
    g_Manager = manager;
    return manager;
}

}  // namespace time
}  // namespace sys
