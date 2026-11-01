#pragma once

// nn::os::LightMessageQueueType from the NintendoSDK, 0x30 bytes. It holds pointer-sized
// messages in a buffer the caller provides. The game only passes it to the imports.

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace os {

struct LightMessageQueueType {
    unsigned char storage[0x30];
} __attribute__((aligned(8)));

void InitializeLightMessageQueue(LightMessageQueueType* queue, uintptr_t* buffer, size_t count);
void FinalizeLightMessageQueue(LightMessageQueueType* queue);
void SendLightMessageQueue(LightMessageQueueType* queue, uintptr_t message);
void ReceiveLightMessageQueue(uintptr_t* message, LightMessageQueueType* queue);
bool TryReceiveLightMessageQueue(uintptr_t* message, LightMessageQueueType* queue);
bool TryPeekLightMessageQueue(uintptr_t* message, const LightMessageQueueType* queue);

}  // namespace os
}  // namespace nn
