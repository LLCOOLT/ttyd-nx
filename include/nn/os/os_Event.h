#pragma once

// nn::os::EventType from the NintendoSDK and the imports the game uses.

#include <stdint.h>

#include "nn/os/os_EventCommon.h"

namespace nn {
namespace os {

struct EventType {
    unsigned char storage[0x28];
} __attribute__((aligned(8)));

void SignalEvent(EventType* event);
void InitializeEvent(EventType* event, bool signaled, EventClearMode clearMode);
void FinalizeEvent(EventType* event);
void ClearEvent(EventType* event);
void WaitEvent(EventType* event);
bool TryWaitEvent(EventType* event);

}  // namespace os
}  // namespace nn
