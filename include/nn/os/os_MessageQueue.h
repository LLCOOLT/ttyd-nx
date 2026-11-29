#pragma once

// nn::os::MessageQueueType from the NintendoSDK, 0x48 bytes: a queue of pointer-sized messages,
// and the imports the game uses.

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace os {

struct MessageQueueType {
    unsigned char storage[0x48];
} __attribute__((aligned(8)));

void InitializeMessageQueue(MessageQueueType* queue, uintptr_t* buffer, size_t count);
void FinalizeMessageQueue(MessageQueueType* queue);
void SendMessageQueue(MessageQueueType* queue, uintptr_t message);
void ReceiveMessageQueue(uintptr_t* message, MessageQueueType* queue);

}  // namespace os
}  // namespace nn
