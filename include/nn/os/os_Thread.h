#pragma once

// nn::os::ThreadType from the NintendoSDK, 0x1c0 bytes, and the thread imports the game uses.

#include <stddef.h>
#include <stdint.h>

#include "nn/nn_Result.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace os {

// FAKE: 8-aligned (the SDK's type is 16-aligned): the classes that hold a thread need it.
struct ThreadType {
    unsigned char storage[0x1c0];
} __attribute__((aligned(8)));

typedef void (*ThreadFunction)(void* argument);

Result CreateThread(ThreadType* thread, ThreadFunction function, void* argument, void* stack,
                    size_t stackSize, int priority);
Result CreateThread(ThreadType* thread, ThreadFunction function, void* argument, void* stack,
                    size_t stackSize, int priority, int idealCore);
void DestroyThread(ThreadType* thread);
void StartThread(ThreadType* thread);
void WaitThread(ThreadType* thread);
void SetThreadName(ThreadType* thread, const char* name);
void SetThreadCoreMask(ThreadType* thread, int idealCore, uint64_t affinityMask);
uint64_t GetThreadAvailableCoreMask();
int GetCurrentCoreNumber();
ThreadType* GetCurrentThread();
int GetThreadCurrentPriority(const ThreadType* thread);
void YieldThread();
void SleepThread(TimeSpan time);

}  // namespace os
}  // namespace nn
