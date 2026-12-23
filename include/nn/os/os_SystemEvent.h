#pragma once

// nn::os::SystemEventType from the NintendoSDK, its imports and the SDK's inline wrapper class.
// The sizes are those snd::target::BaseNX's layout gives (0x30 with the wrapper's flag).

#include <stddef.h>
#include <stdint.h>

#include "nn/os/os_Tick.h"

namespace nn {
namespace os {

struct SystemEventType {
    unsigned char storage[0x28];
} __attribute__((aligned(8)));

void DestroySystemEvent(SystemEventType* event);
void WaitSystemEvent(SystemEventType* event);
bool TryWaitSystemEvent(SystemEventType* event);
bool TimedWaitSystemEvent(SystemEventType* event, TimeSpan timeout);
void ClearSystemEvent(SystemEventType* event);

/** The SDK's wrapper class: OpenDefaultAudioOut sets it up, its destructor takes it down. */
class SystemEvent {
public:
    SystemEvent() : m_IsInitialized(false) {}
    ~SystemEvent() {
        if (m_IsInitialized) {
            DestroySystemEvent(&m_SystemEvent);
        }
    }

    void Wait() { WaitSystemEvent(&m_SystemEvent); }
    bool TryWait() { return TryWaitSystemEvent(&m_SystemEvent); }
    void Clear() { ClearSystemEvent(&m_SystemEvent); }

    SystemEventType* GetBase() { return &m_SystemEvent; }

    SystemEventType m_SystemEvent;  // 0x00
    // Set once the event is set up (the destructor checks it).
    bool m_IsInitialized;  // 0x28
};
static_assert(sizeof(SystemEvent) == 0x30, "SystemEvent layout");
static_assert(offsetof(SystemEvent, m_IsInitialized) == 0x28, "SystemEvent layout");

}  // namespace os
}  // namespace nn
