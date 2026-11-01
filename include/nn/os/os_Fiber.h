#pragma once

// nn::os fibers from the NintendoSDK. The functions are imports; the game only allocates the
// FiberType (0x58 bytes, zeroed before InitializeFiber).

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace os {

struct FiberType {
    // The SDK's private state; the game never touches it directly.
    uint8_t _state[0x58];
};

// A fiber's entry point. It returns the fiber to switch to when it ends (null: the one that
// switched to it).
typedef FiberType* (*FiberFunction)(void* argument);

void InitializeFiber(FiberType* fiber, FiberFunction function, void* argument, void* stack, size_t stackSize,
                     int option);
void FinalizeFiber(FiberType* fiber);
void SwitchToFiber(FiberType* fiber);

}  // namespace os
}  // namespace nn
