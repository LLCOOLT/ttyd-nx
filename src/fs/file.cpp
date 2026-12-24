// fs::File: loading a file, from the ROM or from its copy on the RAM disk, compressed or not.

#include "fs/file.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <mutex>
#include <shared_mutex>

#include "fs/crc32.h"
#include "fs/manager.h"
#include "mem/manager.h"
#include "nn/fs/fs_File.h"
#include "nn/os/os_LightEvent.h"
#include "zstd/zstd.h"

namespace fs {

/** The path of the file `name` and its place in the cache, which is named after its CRC-32. */
FilePath::FilePath(const char* name, bool absolute) {
    m_Hash = crc32(0, name, strlen(name));
    if (name == nullptr) {
        strcpy(m_Name, "*");
        strcpy(m_Path, "*");
        strcpy(m_CachePath, "*");
        return;
    }
    strcpy(m_Name, name);
    if (name[0] == '/' || absolute) {
        m_Path[0] = '\0';
        strcat(m_Path, name);
    } else {
        strcpy(m_Path, name);
    }
    snprintf(m_CachePath, LENGTH, "cache:/%08zx", m_Hash);
}

/** zstd's allocation function: its work memory comes from heap 1. */
static void* ZstdAlloc(void*, size_t size) {
    return mem::g_Manager->Alloc(size, 0x10, 1);
}

/** zstd's free function. */
static void ZstdFree(void*, void* address) {
    if (address != nullptr) {
        mem::g_Manager->GetAllocator(1)->Free(address);
    }
}

/**
 * Reads the data, on a loading thread: from the copy on the RAM disk when there is one, else from the ROM. A compressed
 * file goes to the decode threads (_uncompZst).
 */
void File::_loadingTask() {
    std::shared_lock<nn::os::ReaderWriterLock> cacheLock(m_Manager->m_CacheLock);
    if (isFlag(FLAG_READY)) {
        goto done;
    }
    {
        nn::fs::FileHandle handle;
        {
            nn::fs::DirectoryEntryType type;
            char zstPath[FilePath::LENGTH + 4];
            MakeZstPath(zstPath, m_Path.m_Path);
            if (nn::fs::GetEntryType(&type, zstPath).IsSuccess()) {
                strcat(m_Path.m_Path, ".zst");
                onFlag(FLAG_COMPRESSED);
            }
        }

        const char* path = m_Path.getPath();
        m_LoadTicks[0] = 0;
        m_LoadTicks[1] = 0;
        m_LoadTicks[2] = 0;
        m_LoadTicks[3] = 0;

        const char* cachePath;
        if (m_Manager->isCacheAvailable() && (cachePath = m_Path.getCachePath()) != nullptr) {
            std::lock_guard<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
            std::list<CacheEntry>& cache = m_Manager->m_CacheList;
            std::list<CacheEntry>::iterator it = cache.begin();
            if (it != cache.end()) {
                do {
                    if (it->cachePath.compare(cachePath) == 0) {
                        break;
                    }
                    ++it;
                } while (it != cache.end());
            }
            if (it != cache.end()) {
                onFlag(FLAG_CACHED);
                if (it->decompressed) {
                    onFlag(FLAG_CACHE_DECOMPRESSED);
                }
                cache.splice(cache.end(), cache, it);
                m_Manager->m_CacheHits++;
                path = cachePath;
            }
            m_Manager->m_CacheLookups++;
        }

        if (nn::fs::IsResultPathNotFound(nn::fs::OpenFile(&handle, path, nn::fs::OpenMode_Read))) {
            goto done;
        }
        nn::fs::GetFileSize(&m_Size, handle);
        if ((m_Flags & (FLAG_COMPRESSED | FLAG_CACHE_DECOMPRESSED)) != FLAG_COMPRESSED) {
            size_t alignment = m_Manager->getAlignment(m_Path.getName());
            m_Data.reset(static_cast<u8*>(m_Memory->allocate(m_Size, alignment)));
            m_Data.get_deleter() = [this](u8* data) { m_Memory->deallocate(data, 0); };
            nn::fs::ReadFile(handle, 0, m_Data.get(), m_Size);
            nn::fs::CloseFile(handle);
        } else {
            _uncompZst(handle);
        }
    }
done:
    if (!_needsSetup() && !isFlag(FLAG_DISCARD)) {
        onFlag(FLAG_READY);
    }
}

/**
 * Reads a zstd file in chunks and waits until a decode thread has filled m_Data. A file from the ROM is written to the
 * RAM disk meanwhile, still compressed.
 */
void File::_uncompZst(nn::fs::FileHandle& handle) {
    size_t alignment = m_Manager->getAlignment(m_Path.getName());
    u8 header[ZSTD_FRAMEHEADERSIZE_MAX];
    nn::fs::ReadFile(handle, 0, header, sizeof(header));
    size_t size = ZSTD_getFrameContentSize(header, sizeof(header));
    m_Data.reset(static_cast<u8*>(m_Memory->allocate(size, alignment)));
    m_Data.get_deleter() = [this](u8* data) { m_Memory->deallocate(data, 0); };

    ZSTD_customMem customMem;
    customMem.customAlloc = ZstdAlloc;
    customMem.customFree = ZstdFree;
    customMem.opaque = nullptr;
    ZSTD_DStream* stream = ZSTD_createDStream_advanced(customMem);
    ZSTD_initDStream(stream);
    ZSTD_outBuffer output = {m_Data.get(), size, 0};
    nn::os::LightEventType done;
    size_t chunkSize = (m_Size / 16 + 0xfffff) & ~static_cast<size_t>(0xfffff);
    nn::os::InitializeLightEvent(&done, false, nn::os::EventClearMode_AutoClear);

    nn::Result cacheResult = nn::Result();
    nn::fs::FileHandle cacheHandle;
    if (isFlag(FLAG_CACHED)) {
        chunkSize = m_Size;
    } else {
        const char* cachePath;
        if (m_Manager->isCacheAvailable() && (cachePath = m_Path.getCachePath()) != nullptr) {
            _reserveCache(m_Size);
            cacheResult = nn::fs::CreateFile(cachePath, m_Size);
            if (cacheResult.IsSuccess()) {
                cacheResult = nn::fs::OpenFile(&cacheHandle, cachePath, nn::fs::OpenMode_Write);
            }
        }
    }

    s32 thread = m_Manager->m_DecodeCounter++ % Manager::DECODE_THREAD_COUNT;
    s64 offset = 0;
    while (offset < m_Size) {
        DecodeChunk* chunk = new DecodeChunk();
        chunk->data.reset(static_cast<u8*>(mem::g_Manager->Alloc(chunkSize, 0x10, 1)));
        chunk->data.get_deleter() = [](u8* data) {
            if (data != nullptr) {
                mem::g_Manager->GetAllocator(1)->Free(data);
            }
        };
        size_t readSize;
        nn::fs::ReadFile(&readSize, handle, offset, chunk->data.get(), chunkSize);
        if (m_Manager->isCacheAvailable() && !isFlag(FLAG_CACHED) && cacheResult.IsSuccess()) {
            cacheResult = nn::fs::WriteFile(cacheHandle, offset, chunk->data.get(), readSize,
                                            nn::fs::WriteOption::MakeValue(0));
        }
        chunk->thread = thread;
        offset += readSize;
        chunk->stream = stream;
        chunk->input = ZSTD_inBuffer{chunk->data.get(), readSize, 0};
        chunk->output = &output;
        chunk->done = &done;
        nn::os::SendLightMessageQueue(&m_Manager->m_DecodeQueues[thread], reinterpret_cast<uintptr_t>(chunk));
    }
    nn::fs::CloseFile(handle);

    bool enabled = m_Manager->m_CacheEnabled;
    bool mounted = m_Manager->m_CacheMounted;
    // FAKE: __builtin_unpredictable, a hint without effect on the result, which has both flags tested at once.
    if (__builtin_unpredictable(mounted && enabled) && !isFlag(FLAG_CACHED) && cacheResult.IsSuccess()) {
        cacheResult = nn::fs::FlushFile(cacheHandle);
        nn::fs::CloseFile(cacheHandle);
        if (cacheResult.IsSuccess()) {
            std::lock_guard<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
            std::list<CacheEntry>& cache = m_Manager->m_CacheList;
            const char* infoCache = m_Path.getCachePath();
            s64 infoTick = m_LoadTicks[1];
            const char* infoPath = m_Path.getPath();
            bool infoKeep = isFlag(FLAG_CACHE_KEEP);
            CacheEntry::Info info = {infoCache, infoPath, offset, infoTick, infoKeep, false};
            cache.emplace_back(info);
        }
    }

    nn::os::WaitLightEvent(&done);
    nn::os::ClearLightEvent(&done);
    ZSTD_freeDStream(stream);
    m_Size = size;
    nn::os::FinalizeLightEvent(&done);
}

/** Deletes cache copies, least recently used first, until `size` bytes fit. */
void File::_reserveCache(s64 size) {
    std::lock_guard<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
    if (m_Manager->isCacheAvailable()) {
        s64 freeSpace = 0;
        u64 pages = static_cast<u64>(size + 0xfff) >> 12;
        nn::fs::GetFreeSpaceSize(&freeSpace, "cache");
        freeSpace >>= 12;
        if (static_cast<s64>(pages) >= freeSpace) {
            std::list<CacheEntry>& cache = m_Manager->m_CacheList;
            s64 freed = 0;
            std::list<CacheEntry>::iterator it = cache.begin();
            while (it != cache.end()) {
                if (!it->keep) {
                    const char* cachePath = it->cachePath.c_str();
                    s64 entrySize = it->size;
                    nn::fs::DeleteFile(cachePath);
                    freed += static_cast<u64>(entrySize + 0xfff) >> 12;
                    it = cache.erase(it);
                    if (freed >= static_cast<s64>(pages + 1 - freeSpace)) {
                        break;
                    }
                } else {
                    ++it;
                }
            }
        }
    }
}

/** Finishes the file on the main thread once it is loaded. */
void File::_setupTask() {
    onFlag(FLAG_READY);
}

/** Frees the data. */
File::~File() {
    m_Data.reset();
}

}  // namespace fs

// Kept (possibly original): an explicit instantiation: the original has a copy of this function for File::_loadingTask
// and the first cache write of CacheFile::_loadingTask.
template std::list<fs::CacheEntry>::reference std::list<fs::CacheEntry>::emplace_back<fs::CacheEntry::Info&>(
    fs::CacheEntry::Info&);
