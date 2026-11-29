#pragma once

// nn::os::MultiWaitType and MultiWaitHolderType from the NintendoSDK (0x30 and 0x40 bytes, read
// off mov::Movie::eventThread's stack) and the imports the game uses.

#include "nn/os/os_Event.h"

namespace nn {
namespace os {

struct MultiWaitType {
    unsigned char storage[0x30];
} __attribute__((aligned(8)));

struct MultiWaitHolderType {
    unsigned char storage[0x40];
} __attribute__((aligned(8)));

void InitializeMultiWait(MultiWaitType* multiWait);
void FinalizeMultiWait(MultiWaitType* multiWait);
MultiWaitHolderType* WaitAny(MultiWaitType* multiWait);
void InitializeMultiWaitHolder(MultiWaitHolderType* holder, EventType* event);
void FinalizeMultiWaitHolder(MultiWaitHolderType* holder);
void LinkMultiWaitHolder(MultiWaitType* multiWait, MultiWaitHolderType* holder);
void UnlinkMultiWaitHolder(MultiWaitHolderType* holder);

}  // namespace os
}  // namespace nn
