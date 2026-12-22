#pragma once

// fs::Manager: the game's file system. It mounts the ROM as "contents:", keeps every open fs::File
// in a list sorted by name hash, and loads files on its own threads:
// - three loading threads and one low-priority loading thread run File::_loadingTask;
// - three decode threads decompress zstd chunks, each file on one thread;
// - the main thread calls File::_setupTask for each loaded file (updateSetup).
// Files read from the ROM can be copied to a RAM disk mounted as "cache:"; the cache list keeps
// the copies in least-recently-used order.

#include <algorithm>
#include <atomic>
#include <iterator>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>

#include "fs/crc32.h"
#include "fs/file.h"
#include "fs/gfx_file.h"
#include "mem/manager.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_LightMessageQueue.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_ReaderWriterLock.h"
#include "nn/os/os_Thread.h"
#include "types.h"
#include "zstd/zstd.h"

namespace fs {
class File;
}  // namespace fs

// The SDK's list iterators measure distances in int.
template <>
struct std::iterator_traits<nn::util::IntrusiveList<fs::File, nn::util::IntrusiveListBaseNodeTraits<fs::File> >::iterator> {
    typedef std::bidirectional_iterator_tag iterator_category;
    typedef fs::File value_type;
    typedef int difference_type;
    typedef fs::File* pointer;
    typedef fs::File& reference;
};

namespace fs {

class CacheFile;

// One copy of a file on the RAM disk.
struct CacheEntry {
    // What the loader records when it has written a copy.
    struct Info {
        const char* cachePath;
        const char* path;
        s64 size;
        s64 tick;
        bool keep;
        bool decompressed;
    };

    // FAKE: always_inline lets std::list<CacheEntry>::emplace_back inline the constructor
    // as main does in fs::File::_loadingTask and fs::CacheFile::_loadingTask.
    __attribute__((always_inline)) CacheEntry(const Info& info)
        : cachePath(info.cachePath), path(info.path), size(info.size), tick(info.tick), keep(info.keep),
          decompressed(info.decompressed) {}

    std::string cachePath;
    std::string path;
    s64 size;
    s64 tick;
    // Never evicted to make room.
    bool keep;
    // The copy holds the decompressed data.
    bool decompressed;
};

// A block of a compressed file, queued to a decode thread, which frees it. Heap 1.
struct DecodeChunk {
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 1); }
    static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(1)->Free(ptr); }

    FileData data;
    ZSTD_DStream* stream;
    ZSTD_inBuffer input;
    ZSTD_outBuffer* output;
    // Signalled once the output is full.
    nn::os::LightEventType* done;
    s32 thread;
};

// The manager's threads and their queues. The manager clears them as one block.
struct ManagerThreads {
    static const s32 LOAD_THREAD_COUNT = 3;
    static const s32 DECODE_THREAD_COUNT = 3;

    nn::os::ThreadType m_LoadThreads[LOAD_THREAD_COUNT];
    nn::os::ThreadType m_BackgroundLoadThread;
    std::unique_ptr<u8[]> m_LoadThreadStacks[LOAD_THREAD_COUNT];
    std::unique_ptr<u8[]> m_BackgroundLoadThreadStack;
    nn::os::ThreadType m_DecodeThreads[DECODE_THREAD_COUNT];
    std::unique_ptr<u8[]> m_DecodeThreadStacks[DECODE_THREAD_COUNT];
    std::unique_ptr<u8[]> m_RomCache;
    uintptr_t m_LoadQueueBuffer[0x400];
    // Files for the loading threads.
    nn::os::LightMessageQueueType m_LoadQueue;
    uintptr_t m_BackgroundLoadQueueBuffer[0x1000];
    // Files for the low-priority loading thread.
    nn::os::LightMessageQueueType m_BackgroundLoadQueue;
    uintptr_t m_DecodeQueueBuffers[DECODE_THREAD_COUNT][0x100];
    // Chunks for each decode thread.
    nn::os::LightMessageQueueType m_DecodeQueues[DECODE_THREAD_COUNT];
    uintptr_t m_SetupQueueBuffer[0x100];
    // Loaded files waiting for File::_setupTask on the main thread.
    nn::os::LightMessageQueueType m_SetupQueue;
};

class Manager : public ManagerThreads {
public:
    typedef nn::util::IntrusiveList<File, nn::util::IntrusiveListBaseNodeTraits<File> > FileList;

    static const size_t THREAD_STACK_SIZE = 0x8000;

    Manager();  // 0x7100302f44

    // Unmounts the RAM disk and forgets every copy, then mounts it again if the cache is on
    // (0x7100303704).
    void resetCache();
    // Runs File::_setupTask on the main thread for each loaded file (0x7100303964).
    void updateSetup();
    // Whether `name` exists on disk, compressed or not; the answer is remembered (0x7100303c08).
    bool exists(const char* name);
    // Drops a file whose last reference is gone (0x7100303a00).
    void release(File* file);
    // Loads the files of the map `name` ahead of use: its object placements (`dispos`), its
    // script (`script`), decompressed or not (`decomped`) (0x7100304a78).
    void preLoad(const char* name, bool dispos, bool script, bool decomped);
    // Preloads the maps the loaded map links to, when m_AutoPreLoad is set (0x7100305448).
    void autoPreLoad();
    // Loads `name` ahead of use into a fs::CacheFile on the low-priority loading thread, unless it is
    // already open (0x71003060a8). preLoadFileDecomped makes a fs::DecompedCacheFile (0x7100305e44).
    void preLoadFile(const char* name, const std::function<void(CacheFile*)>& callback, nn::MemoryResource* memory);
    // FAKE: noinline keeps link-time optimisation from importing it into the fs natives' unit,
    // which would export DecompedCacheFile's constructor and keep it out of line here.
    __attribute__((noinline)) void preLoadFileDecomped(const char* name, const std::function<void(CacheFile*)>& callback,
                                                       nn::MemoryResource* memory);
    // The file `name` as a T, opened and queued for loading unless it is open already; its data
    // comes from `memory`. A file that was preloaded or is being dropped is opened again.
    // Instances: fs::ResFile 0x710022f940, fs::File 0x71003b9c58, fs::BntxFile 0x710024accc,
    // fs::ElfFile 0x71003fa14c.
    template <class T = ResFile>
    T* open(const char* name, nn::MemoryResource* memory) {
        std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
        u64 hash = crc32(0, name, strlen(name));
        FileList::iterator it = lowerBound(hash);
        File* file;
        if (it == m_Files.end() || it->m_Path.m_Hash != hash ||
            (file = &*it)->isFlag(File::FLAG_PRELOAD | File::FLAG_DISCARD)) {
            file = new (memory->allocate(sizeof(T), 0x10)) T(this, name, memory);
            file->m_RefCount++;
            m_Files.insert(it, *file);
            nn::os::SendLightMessageQueue(&m_LoadQueue, reinterpret_cast<uintptr_t>(file));
        } else {
            file->m_RefCount++;
            file->offFlag(File::FLAG_DISCARD);
        }
        return static_cast<T*>(file);
    }
    // The same, loaded and set up on the calling thread before it returns. Instances: fs::ResFile
    // 0x7100230a3c, fs::File 0x71003ba864, fs::BntxFile 0x710024b24c, fs::ElfFile 0x710022e4dc.
    template <class T = ResFile>
    T* openNow(const char* name, nn::MemoryResource* memory) {
        std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
        u64 hash = crc32(0, name, strlen(name));
        FileList::iterator it = lowerBound(hash);
        File* file;
        if (it == m_Files.end() || it->m_Path.m_Hash != hash ||
            (file = &*it)->isFlag(File::FLAG_PRELOAD | File::FLAG_DISCARD)) {
            file = new (memory->allocate(sizeof(T), 0x10)) T(this, name, memory);
            file->m_RefCount++;
            file->onFlag(File::FLAG_QUEUED);
            m_Files.insert(it, *file);
            file->_loadingTask();
            file->_setupTask();
        } else {
            file->m_RefCount++;
            file->offFlag(File::FLAG_DISCARD);
        }
        return static_cast<T*>(file);
    }

    static bool HashLess(const File& file, u64 hash) { return file.m_Path.m_Hash < hash; }
    // The first file whose hash is not less than `hash`.
    FileList::iterator lowerBound(u64 hash) { return std::lower_bound(m_Files.begin(), m_Files.end(), hash, HashLess); }

    // The alignment the data of a file needs, from its extension (0x710030496c).
    size_t getAlignment(const char* name);

    bool isCacheAvailable() const { return m_CacheEnabled && m_CacheMounted; }
    // Records a cache copy; the caller holds m_CacheMutex. main has no copy of it: it is inlined at
    // link time into CacheFile::_loadingTask's first cache write, which then calls this unit's
    // C++17 list::emplace_back (the second write, in cache_file.cpp, has its own C++14 copy).
    void addCacheEntry(CacheEntry::Info& info);
    // The decode thread the caller runs on (DECODE_THREAD_COUNT on any other thread).
    s32 getDecodeThreadIndex() const {
        if (nn::os::GetCurrentThread() == &m_DecodeThreads[0]) {
            return 0;
        }
        if (nn::os::GetCurrentThread() == &m_DecodeThreads[1]) {
            return 1;
        }
        if (nn::os::GetCurrentThread() == &m_DecodeThreads[2]) {
            return 2;
        }
        return 3;
    }

    // Every file, sorted by FilePath::m_Hash.
    FileList m_Files;
    // Released files whose data the GPU may still use.
    FileList m_DyingFiles;
    // Only the constructor touches these two.
    bool m_UnusedFlag;
    std::vector<File*> m_UnusedFiles;
    // Guards m_Files and the reference counts.
    nn::os::Mutex m_FileMutex;
    // Only the constructor touches it.
    bool m_UnusedFlag2;
    // Picks the decode thread of the next compressed file.
    std::atomic<s32> m_DecodeCounter;
    // Guards m_Exists.
    nn::os::Mutex m_ExistsMutex;
    // Whether a name exists on disk, by name (0x7100303c08).
    std::unordered_map<std::string, bool> m_Exists;
    std::list<CacheEntry> m_CacheList;
    // Guards m_CacheList.
    nn::os::Mutex m_CacheMutex;
    // Held for reading while a file loads, for writing while the cache is reset.
    nn::os::ReaderWriterLock m_CacheLock;
    s64 m_CacheHits;
    s64 m_CacheLookups;
    bool m_CacheEnabled;
    bool m_CacheMounted;
    size_t m_FileDataCacheSize;
    size_t m_CacheDiskSize;
    FileData m_FileDataCache;
    FileData m_CacheDisk;
    // Script fs::EnableAutoPreLoad / DisableAutoPreLoad.
    bool m_AutoPreLoad;
    // Passed as include_dispos to preLoad by the automatic preload.
    bool m_AutoPreLoadDispos;
    // Skips linked maps of the event group ("イベント").
    bool m_AutoPreLoadSkipEvent;
    // Keeps only linked maps in the current area.
    bool m_AutoPreLoadSameArea;
    // Preloads only the last m_AutoPreLoadLimitCount linked maps.
    bool m_AutoPreLoadLimit;
    s32 m_AutoPreLoadLimitCount;
};

// The file system, as kept with the other start-up objects (0x7102525068).
extern Manager* g_Manager;

}  // namespace fs
