// fs::CacheFile: a file read ahead of use only to put a copy of it on the RAM disk (the cache
// mount); fs::DecompedCacheFile keeps the copy decompressed.

#include "fs/cache_file.h"

#include <string.h>

#include <mutex>
#include <shared_mutex>

#include "fs/manager.h"
#include "nn/fs/fs_File.h"
#include "zstd/zstd.h"

namespace fs {

// Reads the file and writes its copy to the cache unless the cache has a fitting one, then
// hands the file to the callback.
// 0x710093d5cc
void CacheFile::_loadingTask() {
    std::shared_lock<nn::os::ReaderWriterLock> cacheLock(m_Manager->m_CacheLock);
    if (isFlag(FLAG_READY)) {
        goto done;
    }
    if (!m_Manager->isCacheAvailable()) {
        onFlag(FLAG_DISCARD);
        goto done;
    }
    {
        char zstPath[FilePath::LENGTH + 4];
        strcpy(zstPath, m_Path.m_Path);
        strcat(zstPath, ".zst");
        nn::fs::DirectoryEntryType type;
        if (nn::fs::GetEntryType(&type, zstPath).IsSuccess()) {
            strcat(m_Path.m_Path, ".zst");
            onFlag(FLAG_COMPRESSED);
        }

        m_LoadTicks[0] = 0;
        m_LoadTicks[1] = 0;
        m_LoadTicks[2] = 0;
        m_LoadTicks[3] = 0;

        {
            std::unique_lock<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
            std::list<CacheEntry>& cache = m_Manager->m_CacheList;
            std::list<CacheEntry>::iterator it = cache.begin();
            for (; it != cache.end(); ++it) {
                if (it->cachePath.compare(m_Path.getCachePath()) == 0) {
                    break;
                }
            }
            if (it != cache.end()) {
                if (it->decompressed || !isFlag(FLAG_CACHE_DECOMPRESSED)) {
                    // The cache has a fitting copy already.
                    lock.unlock();
                    goto callback;
                }
                // A compressed copy where a decompressed one is wanted: it is replaced.
                nn::fs::DeleteFile(it->cachePath.c_str());
                cache.erase(it);
            }
        }

        nn::fs::FileHandle handle;
        if (nn::fs::OpenFile(&handle, m_Path.getPath(), nn::fs::OpenMode_Read).IsFailure()) {
            goto done;
        }
        nn::fs::GetFileSize(&m_Size, handle);
        size_t alignment = m_Manager->getAlignment(m_Path.getName());
        m_Data.reset(static_cast<u8*>(m_Memory->allocate(m_Size, alignment)));
        m_Data.get_deleter() = [this](u8* data) { m_Memory->deallocate(data, 0); };
        if (m_Size < 0x100000) {
            nn::fs::ReadFile(handle, 0, m_Data.get(), m_Size);
        } else {
            size_t chunkSize = (static_cast<u64>(m_Size) / 32 + 0x7ffff) & ~static_cast<u64>(0x7ffff);
            s64 offset = 0;
            do {
                size_t size = static_cast<u64>(m_Size - offset) < chunkSize ? m_Size - offset : chunkSize;
                size_t readSize;
                nn::fs::ReadFile(&readSize, handle, offset, m_Data.get() + offset, size);
                offset += readSize;
                chunkSize = size;
            } while (offset < m_Size);
        }
        nn::fs::CloseFile(handle);

        if (!isFlag(FLAG_CACHE_DECOMPRESSED)) {
            _reserveCache(m_Size);
            nn::fs::FileHandle cacheHandle;
            if (nn::fs::CreateFile(m_Path.getCachePath(), m_Size).IsFailure() ||
                nn::fs::OpenFile(&cacheHandle, m_Path.getCachePath(), nn::fs::OpenMode_Write).IsFailure()) {
                goto done;
            }
            nn::Result result = nn::fs::WriteFile(cacheHandle, 0, m_Data.get(), m_Size,
                                                  nn::fs::WriteOption::MakeValue(1));
            nn::fs::CloseFile(cacheHandle);
            if (result.IsFailure()) {
                goto done;
            }
            std::lock_guard<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
            CacheEntry::Info info = {m_Path.getCachePath(), m_Path.getPath(), m_Size, m_LoadTicks[1],
                                     isFlag(FLAG_CACHE_KEEP), false};
            m_Manager->m_CacheList.emplace_back(info);
        } else {
            s64 size = ZSTD_getFrameContentSize(m_Data.get(), ZSTD_FRAMEHEADERSIZE_MAX);
            _reserveCache(size);
            nn::fs::FileHandle cacheHandle;
            if (nn::fs::CreateFile(m_Path.getCachePath(), size).IsFailure() ||
                nn::fs::OpenFile(&cacheHandle, m_Path.getCachePath(), nn::fs::OpenMode_Write).IsFailure()) {
                goto done;
            }
            u8* decompressed = static_cast<u8*>(m_Memory->allocate(size, alignment));
            ZSTD_decompress(decompressed, size, m_Data.get(), m_Size);
            nn::Result result = nn::fs::WriteFile(cacheHandle, 0, decompressed, size,
                                                  nn::fs::WriteOption::MakeValue(1));
            nn::fs::CloseFile(cacheHandle);
            if (result.IsSuccess()) {
                std::lock_guard<nn::os::Mutex> lock(m_Manager->m_CacheMutex);
                CacheEntry::Info info = {m_Path.getCachePath(), m_Path.getPath(), size, m_LoadTicks[1],
                                         isFlag(FLAG_CACHE_KEEP), true};
                m_Manager->m_CacheList.emplace_back(info);
            }
            if (decompressed != nullptr) {
                m_Memory->deallocate(decompressed, 0);
            }
            if (result.IsFailure()) {
                goto done;
            }
        }
    }
callback:
    if (m_Callback) {
        m_Callback(this);
    }
done:
    if (!_needsSetup() && !isFlag(FLAG_DISCARD)) {
        onFlag(FLAG_READY);
    }
}

// The file is not kept: it is ready, then dropped at once.
// 0x710093dd74
void CacheFile::_setupTask() {
    if (!isFlag(FLAG_DISCARD)) {
        onFlag(FLAG_READY);
    }
    onFlag(FLAG_DISCARD);
}

}  // namespace fs
