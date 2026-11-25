#pragma once

// snd::target::Base: the interface of the sound library's back end (class name from RTTI);
// snd::target::BaseNX implements it on the NintendoSDK's audio toolkit. The library reaches it
// through snd::g_Target. Only the first slots are declared, as far as the code decompiled so far
// calls them; their names come from what BaseNX's versions do.

#include <stddef.h>

#include "types.h"

namespace snd {
namespace target {

class Base {
public:
    virtual ~Base();

    // Opens the audio output and sets up the memory pools (2), starts the audio threads (3),
    // stops them (4) and releases everything (5).
    virtual void Initialize();
    virtual void Start();
    virtual void Stop();
    virtual void Finalize();
    // The back end's work for one frame.
    virtual void Update();
    // Waits `msec` milliseconds.
    virtual void Sleep(s32 msec);
    // Measures the time since the last frame (8); the result in milliseconds (9) and in frames
    // of 16.67 ms (10).
    virtual void UpdateFrameTime();
    virtual f32 GetFrameTime() const;
    virtual f32 GetFrameCount() const;
    // The data list called `name` in the loaded data (snd::data::GetFadeData and the others ask
    // for "snd::data::s_fadeDataList", ...).
    virtual const void* FindDataList(const char* name, const void* arg1, const void* arg2,
                                     const void* arg3);
    // Sound archives: adding one from a file (12), opening (13), removing (14), adding one from
    // memory (15) and renaming (16).
    virtual void AddArchive(const void* info, const char* path, bool content);
    virtual void OpenArchive(s32* id, const char* name);
    virtual void RemoveArchive(const char* name);
    virtual void AddArchiveFromMemory(const char* name, const void* data, size_t size,
                                      const char* path);
    virtual void RenameArchive(const char* name, const char* newName);
    // The id of the item called `name` (-1 if none), and with the archive that holds it.
    virtual s32 GetItemId(const char* name);
    virtual s32 GetItemIdArchive(const char* name, s32* archive, void** data);
    // An item's file: its address once loaded (19), whether `name`'s group has it loaded (20),
    // whether it is loaded (21).
    virtual void* GetFileAddress(u32 id, s32 archive);
    virtual bool IsLoadedInGroup(u32 id, s32 archive, const char* name);
    virtual bool IsLoaded(u32 id, s32 archive);
    // The sound heap's state level (22, 23).
    virtual s32 GetHeapLevel();
    virtual void LoadHeapLevel(s32 level);
    // Loads an item's data into the sound heap.
    virtual bool LoadData(u32 id, s32 archive);
    virtual bool LoadDataTo(s32* id, void* heap, s32 archive);
    virtual void LoadDataTo(void* heap, void* data, s32 archive);
    // The effects' work memory: allocates `size` bytes (alignment 0 means 4 KiB), allocates a copy
    // of `data`, and frees.
    virtual void* AllocFxBuffer(size_t size, size_t alignment);
    virtual void* AllocFxBuffer(const void* data, size_t size, size_t alignment);
    virtual void FreeFxBuffer(void* buffer);
};

}  // namespace target
}  // namespace snd
