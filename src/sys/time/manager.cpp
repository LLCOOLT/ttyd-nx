#include "sys/time/manager.h"

#include <limits>

#include "nn/oe/oe_PerformanceApi.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "sys/system.h"
#include "ui/hud/hud.h"

namespace sys {
namespace time {

Manager* g_Manager;

/** Once a frame: works out this frame's rate and advances the tick count by it. */
void Timer::Update() {
    if (m_Frame != g_Counter) {
        m_Frame = g_Counter;
        u32 stopFlags = m_StopFlags;
        u32 active = GetActiveSystemFlags();
        f32 rate = 0.0f;
        if ((stopFlags & active) == 0) {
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

/** Sets up the root timer and the four under it. */
Manager::Manager()
    : m_DeltaTick(0),
      m_LastTick(0),
      m_TotalTick(0),
      m_Timers{
          Timer(nullptr, 0, true),
          Timer(&m_Timers[0], 0, false),
          Timer(&m_Timers[TIMER_BASE], 0, false),
          Timer(&m_Timers[TIMER_BASE], 0, false),
          Timer(&m_Timers[TIMER_BASE], SYSTEM_FLAG_MENU, false),
      },
      m_MaxFrameStep(4) {}

/** Has nothing to free. */
Manager::~Manager() {}

namespace {

// The base timer's game time in frames, summed; its whole part is the pouch's vCount.
f32 s_VCountTime;

const f32 FRAME_MICROSECONDS = 16666.666f;

}  // namespace

/**
 * Once a frame: measures the frame from the program's active time, sets the root timer's step (in 60 Hz
 * frames, at most m_MaxFrameStep), updates the five timers and advances the pouch's clocks.
 */
void Manager::Update() {
    nn::os::Tick tick = nn::os::ConvertToTick(nn::oe::GetProgramTotalActiveTime());
    s64 delta = tick.m_Value - m_LastTick;
    m_DeltaTick = delta;
    m_TotalTick += delta;
    m_LastTick = tick.m_Value;
    nn::os::Tick deltaTick = {delta};
    s64 microseconds = nn::os::ConvertToTimeSpan(deltaTick).m_NanoSeconds / 1000;
    s32 frames = static_cast<s32>(roundf(static_cast<f32>(microseconds) / FRAME_MICROSECONDS));
    if (frames <= 2) {
        frames = 2;
    }
    f32 step = static_cast<f32>(frames);
    f32 maxStep = static_cast<f32>(m_MaxFrameStep);
    if (maxStep + 10.0f < step) {
        step = 2.0f;
    } else if (step > maxStep) {
        step = maxStep;
    }
    m_Timers[0].m_FixedRate = step;
    for (s32 i = 0; i < TIMER_COUNT; i++) {
        m_Timers[i].Update();
    }
    nn::os::GetSystemTick();

    f32 rate = m_Timers[TIMER_BASE].m_Rate;
    pouch::g_PouchData->fieldTimeStep = rate;
    s64 lastDelta = m_DeltaTick;
    s64 playTime = pouch::g_PouchData->playTime;
    if (playTime < 0) {
        playTime = 0;
        pouch::g_PouchData->playTime = 0;
    }
    pouch::g_PouchData->playTime = playTime < std::numeric_limits<s64>::max() - lastDelta
                                       ? playTime + lastDelta
                                       : std::numeric_limits<s64>::max();
    nn::TimeSpan span = {static_cast<s64>(m_Timers[TIMER_BASE].m_Rate * 16.666666f * 1000.0f) * 1000};
    s64 ticks = nn::os::ConvertToTick(span).m_Value;
    // The pouch pointer is read again after the call.
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->frameTicks = ticks;
    // The field clocks stand still while the status window is opening.
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((win.flags & ui::hud::WIN_HIDDEN) != 0 ||
        (!(win.openStep != 0 && win.openStep < 200) && !win.openRequested)) {
        pouch->fieldTime += ticks;
        if (!pouch->inBattle) {
            pouch->fieldTimeNoBattle += ticks;
        }
    }
    pouch->gameTime += ticks;
    s_VCountTime += pouch->fieldTimeStep;
    pouch->prevVCount = pouch->vCount;
    pouch->vCount = static_cast<u32>(s_VCountTime);
}

/** Creates the manager and makes it g_Manager. */
Manager* Manager::Create() {
    Manager* manager = new Manager();
    nn::os::GetSystemTick();
    g_Manager = manager;
    return manager;
}

/** The milliseconds the field clock moves in this frame. */
// Kept (possibly original): hidden visibility, here and below: other files reach it directly.
__attribute__((visibility("hidden"))) f32 GetFieldDeltaMsec() {
    return g_TimeManager->m_Timers[TIMER_FIELD].m_Rate * (1000.0f / 60.0f);
}

}  // namespace time
}  // namespace sys
