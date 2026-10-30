#pragma once

// nn::mem::StandardAllocator from the NintendoSDK (nnSdk). Its members are imports; only the
// inline destructor is compiled into the game. The size (0x48) follows the game's arrays of
// allocators, which are 0x50 apart with one pointer after each allocator.

#include <stddef.h>

namespace nn {
namespace mem {

class StandardAllocator {
public:
    StandardAllocator();
    ~StandardAllocator() {
        if (m_Initialized) {
            Finalize();
        }
    }

    void Initialize(void* address, size_t size);
    void Finalize();
    void* Allocate(size_t size);
    void* Allocate(size_t size, size_t alignment);
    void Free(void* address);

private:
    bool m_Initialized;
    // The rest of the SDK's private state; the game never touches it directly.
    unsigned char m_State[0x47];
};

}  // namespace mem
}  // namespace nn
