#pragma once

// The interfaces through which the sound library reaches the game: memory (snd::IProxyMem) and
// the rest of its services (snd::IProxy). The game implements them (snd::ProxyMemSnd,
// snd::ProxySnd) and installs them with SetProxyMem and SetProxy. The class names are from RTTI.

#include <stddef.h>

#include "types.h"

namespace snd {

class IProxyMem {
public:
    virtual ~IProxyMem() {}

    // Allocates `size` bytes aligned to `alignment`.
    virtual void* Alloc(size_t size, s32 alignment) = 0;
    virtual void Free(void* ptr) = 0;
};

class IProxy {
public:
    virtual ~IProxy() {}

    // The sizes of the memory the back end sets up: its sound heap, its audio memory pool and the
    // data heap (ProxySnd returns 4 MiB, 8 MiB and 176 MiB).
    virtual size_t GetSoundHeapSize() = 0;
    virtual size_t GetMemoryPoolSize() = 0;
    virtual size_t GetDataHeapSize() = 0;
    // The length of one audio frame (ProxySnd: 5000 us, 5 ms); fades count time in frames.
    virtual s32 GetFrameMicroSeconds() = 0;
    virtual f32 GetFrameMilliSeconds() = 0;
};

// The installed proxies (0x71024f4298, 0x71024f42a0).
extern IProxyMem* g_ProxyMem;
extern IProxy* g_Proxy;

void SetProxyMem(IProxyMem* proxy);
void SetProxy(IProxy* proxy);

// Allocates from the installed IProxyMem.
inline void* Alloc(size_t size, s32 alignment) { return g_ProxyMem->Alloc(size, alignment); }

// Frees memory that came from the installed IProxyMem.
inline void Free(void* ptr) { g_ProxyMem->Free(ptr); }

}  // namespace snd
