// hid::BasePad.

#include "hid/base_pad.h"

#include "sys/time/manager.h"

namespace hid {

// Stays U: the instructions match except for the order of the arguments' setup and two
// registers (the local sits at sp+0x18 in main, 0x1c here).
// 0x71003115c8
void BasePad::update() {
    BasePad* source = m_Source != nullptr ? m_Source : this;
    u32 hold = 0;
    source->read(&hold, &m_Sticks);
    u32 previous = m_Hold;
    u32 pressed = hold & ~previous;
    u32 released = previous & ~hold;
    m_Trigger = pressed;
    m_Release = released;
    m_Hold = hold;
    m_Repeat[0] = pressed;
    sys::time::Manager* timeManager = sys::time::g_TimeManager;
    for (s32 i = 0; i < BUTTON_COUNT; i++) {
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
            m_RepeatFrames[i] += timeManager->m_Timers[0].m_Rate;
        }
        m_HoldFrames[i] += timeManager->m_Timers[0].m_Rate;
    }
}

}  // namespace hid
