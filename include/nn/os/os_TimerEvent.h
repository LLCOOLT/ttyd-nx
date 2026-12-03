#pragma once

// nn::os::TimerEventType from the NintendoSDK and the timer event imports the game uses. The
// size is the gap the joy vibration thread's timer leaves before its thread (0x40 bytes).

#include <stdint.h>

#include "nn/os/os_EventCommon.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace os {

struct TimerEventType {
    // FIXME: also read as `uint8_t m_Storage[0x40]`.
    unsigned char storage[0x40];
} __attribute__((aligned(8)));

void InitializeTimerEvent(TimerEventType* event, EventClearMode clearMode);
void StartPeriodicTimerEvent(TimerEventType* event, TimeSpan first, TimeSpan interval);
void FinalizeTimerEvent(TimerEventType* event);
void StartOneShotTimerEvent(TimerEventType* event, TimeSpan time);
void StopTimerEvent(TimerEventType* event);
void WaitTimerEvent(TimerEventType* event);
bool TryWaitTimerEvent(TimerEventType* event);
void SignalTimerEvent(TimerEventType* event);

}  // namespace os
}  // namespace nn
