// hid::BasePad.

#include "hid/base_pad.h"

#include "sys/time/manager.h"

namespace hid {

namespace {

/** The root of the time manager's timers: the frame rate itself. */
const s32 ROOT_TIMER = 0;

}  // namespace

/**
 * One frame of the pad: reads the buttons and sticks, and works out which buttons were pressed, let go or
 * repeat.
 */
// FAKE: the sticks' address is taken before the source is chosen, and `hold` is aligned to 8 bytes, as in the
// original.
void BasePad::update() {
    auto* sticks = &m_Sticks;
    BasePad* source = m_Source != nullptr ? m_Source : this;
    alignas(8) u32 hold = 0;
    source->read(&hold, sticks);
    u32 previous = m_Hold;
    u32 pressed = hold & ~previous;
    u32 released = previous & ~hold;
    m_Trigger = pressed;
    m_Release = released;
    m_Hold = hold;
    m_Repeat[0] = pressed;
    sys::time::Manager* timeManager = sys::time::g_TimeManager;
    for (s32 i = 0; i != BUTTON_COUNT; i++) {
        u32 bit = 1u << i;
        if ((hold & bit) == 0) {
            m_HoldFrames[i] = 0.0f;
            m_RepeatFrames[i] = 0.0f;
            continue;
        }
        if (static_cast<s32>(m_HoldFrames[i]) >= REPEAT_DELAY) {
            if (static_cast<s32>(m_RepeatFrames[i]) >= REPEAT_INTERVAL) {
                m_Repeat[(i >> 5) & 7] |= bit;
                m_RepeatFrames[i] -= REPEAT_INTERVAL;
            }
            m_RepeatFrames[i] += timeManager->m_Timers[ROOT_TIMER].m_Rate;
        }
        m_HoldFrames[i] += timeManager->m_Timers[ROOT_TIMER].m_Rate;
    }
}

}  // namespace hid
