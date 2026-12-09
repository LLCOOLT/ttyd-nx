#pragma once

// sys::time::Manager (RTTI name): the frame clock and the game's five time scales. Each timer
// runs at its parent's rate times its own scale, and stops while one of its stop flags (system
// flags) is in effect.

#include "types.h"

namespace sys {
namespace time {

class Timer {
public:
    Timer(Timer* parent, u32 stopFlags, bool useFixedRate)
        : m_StopFlags(stopFlags),
          m_PendingStopFlags(0),
          m_Frame(0),
          m_Scale(1.0f),
          m_Parent(parent),
          m_UseFixedRate(useFixedRate),
          m_IsPaused(false),
          m_StepOnce(false),
          m_IsStopped(false),
          m_FixedRate(1.0f),
          m_TotalTicks(0),
          m_DeltaTicks(0) {
        m_Rate = 1.0f;
    }

    // Once a frame: works out this frame's rate and advances the tick count by it.
    void Update();

    u32 m_StopFlags;
    u32 m_PendingStopFlags;
    // The frame the rate was last worked out on.
    u32 m_Frame;
    f32 m_Scale;
    // Frames of game time per frame.
    f32 m_Rate;
    Timer* m_Parent;
    bool m_UseFixedRate;
    bool m_IsPaused;
    // While paused, run one more frame.
    bool m_StepOnce;
    bool m_IsStopped;
    f32 m_FixedRate;
    s64 m_TotalTicks;
    s64 m_DeltaTicks;
};

class Manager {
public:
    static const s32 TIMER_COUNT = 5;

    Manager();
    virtual ~Manager();

    // Creates the manager and makes it g_Manager (0x71002e7468).
    static Manager* Create();

    // Once a frame: measures the frame from the program's active time, sets the root timer's
    // step (in 60 Hz frames, at most m_MaxFrameStep), updates the five timers and advances the
    // pouch's clocks (0x71002e7540).
    void Update();

    s64 m_DeltaTick;
    s64 m_LastTick;
    s64 m_TotalTick;
    // The root timer (fixed rate), then one under it and three under that; the last stops while
    // the menu is open.
    Timer m_Timers[TIMER_COUNT];
    // The most frames one update may advance.
    s32 m_MaxFrameStep;
};

// The manager (0x710251c750).
extern Manager* g_Manager;

// The manager, as kept with the other start-up objects (0x7102525028; also declared in
// script/game.h).
extern Manager* g_TimeManager;

// The timers under the fixed-rate root: the base timer, and the field's under it (the one whose
// scale sys::SetFieldTimeStepScale sets).
const s32 TIMER_BASE = 1;
const s32 TIMER_FIELD = 2;

}  // namespace time
}  // namespace sys
