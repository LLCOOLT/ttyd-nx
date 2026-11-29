#pragma once

// nn::os::LightEventType from the NintendoSDK, its imports and the SDK's inline wrapper class.

#include "nn/os/os_EventCommon.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace os {

struct LightEventType {
    unsigned char storage[0xc];
} __attribute__((aligned(4)));

void InitializeLightEvent(LightEventType* event, bool signaled, EventClearMode clearMode);
void FinalizeLightEvent(LightEventType* event);
void SignalLightEvent(LightEventType* event);
void WaitLightEvent(LightEventType* event);
bool TryWaitLightEvent(LightEventType* event);
void ClearLightEvent(LightEventType* event);
bool TimedWaitLightEvent(LightEventType* event, TimeSpan timeout);

class LightEvent {
public:
    explicit LightEvent(EventClearMode clearMode) { InitializeLightEvent(&m_Event, false, clearMode); }
    ~LightEvent() { FinalizeLightEvent(&m_Event); }

    void Signal() { SignalLightEvent(&m_Event); }
    void Wait() { WaitLightEvent(&m_Event); }
    bool TryWait() { return TryWaitLightEvent(&m_Event); }
    void Clear() { ClearLightEvent(&m_Event); }

private:
    LightEventType m_Event;
};

}  // namespace os
}  // namespace nn
