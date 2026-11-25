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
    // Whether the back end may open an audio output of its own (ProxySnd: no).
    virtual bool IsAudioOutEnabled() = 0;
    // The library calls neither (ProxySnd returns 1 and 0).
    virtual s32 UnusedFlag1() = 0;
    virtual s32 UnusedFlag2() = 0;
    // The parameters of the audio toolkit's sound system: the cores and priorities of its sound
    // and task threads, the lengths of their command queues and the task thread's file system
    // priority (ProxySnd: cores 1 and 2, priorities 0 and 0, 32 and 80 commands, priority 0).
    virtual s32 GetSoundThreadCoreNumber() = 0;
    virtual s32 GetTaskThreadCoreNumber() = 0;
    virtual s32 GetSoundThreadPriority() = 0;
    virtual s32 GetTaskThreadPriority() = 0;
    virtual s32 GetSoundThreadCommandQueueCount() = 0;
    virtual s32 GetTaskThreadCommandQueueCount() = 0;
    virtual s32 GetTaskThreadFsPriority() = 0;
    // The cores and priorities of the back end's own threads: the one that loads groups and the
    // one that runs the frames (ProxySnd: the current core at priority 30, core 1 at priority 10).
    virtual s32 GetLoadThreadCoreNumber() = 0;
    virtual s32 GetLoadThreadPriority() = 0;
    virtual s32 GetUpdateThreadCoreNumber() = 0;
    virtual s32 GetUpdateThreadPriority() = 0;
    // A third pair the library never asks for (ProxySnd: core 1, priority 10).
    virtual s32 GetUnusedThreadCoreNumber() = 0;
    virtual s32 GetUnusedThreadPriority() = 0;
    // Whether the back end starts its load thread and its update thread; without them its Update
    // does their work (ProxySnd: both).
    virtual bool IsLoadThreadEnabled() = 0;
    virtual bool IsUpdateThreadEnabled() = 0;
    // What the update thread takes over from the back end's Update: the objects' Update, the
    // slots' update, and the last step that applies the frame to the sound system (ProxySnd: all).
    virtual bool IsObjectUpdateOnThread() = 0;
    virtual bool IsSlotUpdateOnThread() = 0;
    virtual bool IsApplyOnThread() = 0;
    // The directories of the sound data, its streams, its groups and its vibration files
    // (ProxySnd: "contents:/sound/", an empty string, "userManagementFiles/", "vibration/").
    virtual const char* GetSoundDirectory() = 0;
    virtual const char* GetStreamDirectory() = 0;
    virtual const char* GetGroupDirectory() = 0;
    virtual const char* GetVibrationDirectory() = 0;
    // The sample rate the sound system renders at (ProxySnd: 48000).
    virtual s32 GetRendererSampleRate() = 0;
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
