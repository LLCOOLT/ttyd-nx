#pragma once

// fs::CacheFile: a file loaded ahead of use on the low-priority loading thread (fs::PreLoadFile and
// the map preload), which hands itself to a callback once loaded. fs::DecompedCacheFile is the
// variant whose copy on the RAM disk keeps the data decompressed (fs::PreLoadFileDecomped).
// The loading and setup functions live in another file (0x710093d5cc, 0x710093dd74).

#include <functional>

#include "fs/file.h"

namespace fs {

class CacheFile : public File {
public:
    typedef std::function<void(CacheFile*)> Callback;

    CacheFile(Manager* manager, const char* name, nn::MemoryResource* memory, const Callback& callback,
              u32 flags = FLAG_PRELOAD)
        : File(manager, name, memory, flags), m_Callback(callback) {}
    void _loadingTask() override;
    void _setupTask() override;
    bool _needsSetup() override { return true; }  // 0x71003063e0

    // FAKE: out of line in src/fs/manager.cpp. Defined inline it is emitted in src/fs/cache_file.cpp (the
    // vtable's file, linked first) and the vtable is reached directly; main's copy is in the
    // manager's unit and reaches it through the GOT. Declared after _loadingTask, which stays
    // the key function (the vtable is emitted with it).
    ~CacheFile() override;  // 0x7100306300

    Callback m_Callback;
};

class DecompedCacheFile : public CacheFile {
public:
    DecompedCacheFile(Manager* manager, const char* name, nn::MemoryResource* memory, const Callback& callback)
        : CacheFile(manager, name, memory, callback, FLAG_PRELOAD | FLAG_CACHE_DECOMPRESSED) {}
};

}  // namespace fs
