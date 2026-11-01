#pragma once

// nn::os::LightEventType from the NintendoSDK and its imports.

namespace nn {
namespace os {

enum EventClearMode {
    EventClearMode_ManualClear = 0,
    EventClearMode_AutoClear = 1,
};

struct LightEventType {
    unsigned char storage[0xc];
} __attribute__((aligned(4)));

void InitializeLightEvent(LightEventType* event, bool signaled, EventClearMode clearMode);
void FinalizeLightEvent(LightEventType* event);
void SignalLightEvent(LightEventType* event);
void WaitLightEvent(LightEventType* event);
bool TryWaitLightEvent(LightEventType* event);
void ClearLightEvent(LightEventType* event);

}  // namespace os
}  // namespace nn
