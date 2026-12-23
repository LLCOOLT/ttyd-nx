#pragma once

// fs::CacheFile: a file loaded ahead of use on the low-priority loading thread (fs::PreLoadFile and the
// map preload), which hands itself to a callback once loaded. fs::DecompedCacheFile is the variant whose
// copy on the RAM disk keeps the data decompressed (fs::PreLoadFileDecomped). The loading and setup
// functions live in another file.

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
    bool _needsSetup() override { return true; }

    ~CacheFile() override {}

    Callback m_Callback;
};

class DecompedCacheFile : public CacheFile {
public:
    DecompedCacheFile(Manager* manager, const char* name, nn::MemoryResource* memory, const Callback& callback)
        : CacheFile(manager, name, memory, callback, FLAG_PRELOAD | FLAG_CACHE_DECOMPRESSED) {}
};

}  // namespace fs
