#include "fs/manager.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>
#include <new>

#include "fs/cache_file.h"
#include "fs/crc32.h"
#include "mem/manager.h"
#include "nn/diag/diag_Abort.h"
#include "nn/fs/fs_Mount.h"
#include "nn/fs/fs_Priority.h"
#include "nn/fs/fs_Directory.h"
#include "fs/elf_file.h"
#include "fs/memory.h"
#include "gfx/manager.h"
#include "script/game.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/res/res.h"

namespace fs {

namespace {

// The data of these files is handed to the GPU, which needs it page-aligned.
struct AlignmentRule {
    const char* extension;
    size_t length;
    size_t alignment;
};

const AlignmentRule s_AlignmentRules[] = {
    {".bfres", 6, 0x1000}, {".ptcl", 5, 0x1000}, {".bntx", 5, 0x1000},
    {".bfsha", 6, 0x1000}, {".bffnt", 6, 0x1000}, {".data", 5, 0x1000},
};

}  // namespace

// nn::fs's own work memory comes from the default heap.
static void* FsAllocate(size_t size) { return ::operator new(size); }

static void FsDeallocate(void* address, size_t) { ::operator delete(address); }

// The three loading threads.
static void LoadThreadMain(void* argument) {
    Manager* manager = static_cast<Manager*>(argument);
    uintptr_t message;
    nn::os::ReceiveLightMessageQueue(&message, &manager->m_LoadQueue);
    while (message != 0) {
        File* file = reinterpret_cast<File*>(message);
        file->_loadingTask();
        if (file->_needsSetup() || file->isFlag(File::FLAG_DISCARD)) {
            nn::os::SendLightMessageQueue(&manager->m_SetupQueue, message);
        }
        nn::os::ReceiveLightMessageQueue(&message, &manager->m_LoadQueue);
    }
}

// The low-priority loading thread.
static void BackgroundLoadThreadMain(void* argument) {
    Manager* manager = static_cast<Manager*>(argument);
    nn::fs::SetPriorityOnCurrentThread(nn::fs::Priority_Low);
    uintptr_t message;
    nn::os::ReceiveLightMessageQueue(&message, &manager->m_BackgroundLoadQueue);
    while (message != 0) {
        File* file = reinterpret_cast<File*>(message);
        file->_loadingTask();
        if (file->_needsSetup() || file->isFlag(File::FLAG_DISCARD)) {
            nn::os::SendLightMessageQueue(&manager->m_SetupQueue, message);
        }
        nn::os::ReceiveLightMessageQueue(&message, &manager->m_BackgroundLoadQueue);
    }
}

// The decode threads: decompress each chunk into the file's buffer and wake the loader once the
// buffer is full.
// 0x7100305cd4
static void DecodeThreadMain(void* argument) {
    Manager* manager = static_cast<Manager*>(argument);
    for (;;) {
        s32 index = manager->getDecodeThreadIndex();
        uintptr_t message;
        nn::os::ReceiveLightMessageQueue(&message, manager->m_DecodeQueues + index);
        DecodeChunk* chunk = reinterpret_cast<DecodeChunk*>(message);
        if (chunk == nullptr) {
            return;
        }
        while (chunk->input.pos < chunk->input.size) {
            ZSTD_decompressStream(chunk->stream, chunk->output, &chunk->input);
        }
        if (chunk->output->pos >= chunk->output->size) {
            nn::os::SignalLightEvent(chunk->done);
        }
        delete chunk;
    }
}

Manager::Manager()
    : ManagerThreads(), m_UnusedFlag(false), m_FileMutex(true), m_UnusedFlag2(false),
      m_DecodeCounter(0), m_ExistsMutex(true), m_CacheMutex(true), m_CacheHits(0), m_CacheLookups(0),
      m_CacheEnabled(true), m_CacheMounted(false), m_FileDataCacheSize(0x2000000), m_CacheDiskSize(0x6000000),
      m_AutoPreLoad(true), m_AutoPreLoadDispos(false), m_AutoPreLoadSkipEvent(false), m_AutoPreLoadSameArea(false),
      m_AutoPreLoadLimit(false), m_AutoPreLoadLimitCount(3) {
    nn::fs::SetAllocator(FsAllocate, FsDeallocate);
    {
        size_t romCacheSize = 0;
        nn::fs::QueryMountRomCacheSize(&romCacheSize);
        m_RomCache.reset(new u8[romCacheSize]());
        NN_ABORT_UNLESS_RESULT_SUCCESS(nn::fs::MountRom("contents", m_RomCache.get(), romCacheSize));
    }

    m_FileDataCache.reset(static_cast<u8*>(mem::g_Manager->Alloc(m_FileDataCacheSize, 0x10, 1)));
    m_FileDataCache.get_deleter() = [](u8* data) {
        if (data != nullptr) {
            mem::g_Manager->GetAllocator(1)->Free(data);
        }
    };
    nn::fs::EnableGlobalFileDataCache(m_FileDataCache.get(), m_FileDataCacheSize);
    resetCache();

    nn::os::InitializeLightMessageQueue(&m_LoadQueue, m_LoadQueueBuffer, 0x400);
    nn::os::InitializeLightMessageQueue(&m_BackgroundLoadQueue, m_BackgroundLoadQueueBuffer, 0x1000);
    for (s32 i = 0; i < DECODE_THREAD_COUNT; i++) {
        nn::os::InitializeLightMessageQueue(&m_DecodeQueues[i], m_DecodeQueueBuffers[i], 0x100);
    }
    nn::os::InitializeLightMessageQueue(&m_SetupQueue, m_SetupQueueBuffer, 0x100);

    for (s32 i = 0; i < LOAD_THREAD_COUNT; i++) {
        nn::os::ThreadType* thread = &m_LoadThreads[i];
        m_LoadThreadStacks[i].reset(static_cast<u8*>(mem::g_Manager->Alloc(THREAD_STACK_SIZE, 0x1000, 0)));
        NN_ABORT_UNLESS_RESULT_SUCCESS(
            nn::os::CreateThread(thread, LoadThreadMain, this, m_LoadThreadStacks[i].get(), THREAD_STACK_SIZE, 0x11));
        char name[0x20];
        snprintf(name, sizeof(name), "FS_Load%d", i);
        nn::os::SetThreadCoreMask(thread, -1, nn::os::GetThreadAvailableCoreMask());
        nn::os::SetThreadName(thread, name);
        nn::os::StartThread(thread);
    }
    {
        nn::os::ThreadType* thread = &m_BackgroundLoadThread;
        m_BackgroundLoadThreadStack.reset(static_cast<u8*>(mem::g_Manager->Alloc(THREAD_STACK_SIZE, 0x1000, 0)));
        NN_ABORT_UNLESS_RESULT_SUCCESS(nn::os::CreateThread(thread, BackgroundLoadThreadMain, this,
                                                            m_BackgroundLoadThreadStack.get(), THREAD_STACK_SIZE,
                                                            0x12));
        char name[0x20];
        snprintf(name, sizeof(name), "FS_Load%d", LOAD_THREAD_COUNT);
        nn::os::SetThreadCoreMask(thread, -1, nn::os::GetThreadAvailableCoreMask());
        nn::os::SetThreadName(thread, name);
        nn::os::StartThread(thread);
    }
    for (s32 i = 0; i < DECODE_THREAD_COUNT; i++) {
        nn::os::ThreadType* thread = &m_DecodeThreads[i];
        m_DecodeThreadStacks[i].reset(static_cast<u8*>(mem::g_Manager->Alloc(THREAD_STACK_SIZE, 0x1000, 0)));
        NN_ABORT_UNLESS_RESULT_SUCCESS(nn::os::CreateThread(thread, DecodeThreadMain, this,
                                                            m_DecodeThreadStacks[i].get(), THREAD_STACK_SIZE, 0x11));
        char name[0x20];
        snprintf(name, sizeof(name), "FS_Decode%d", i);
        nn::os::SetThreadCoreMask(thread, -1, nn::os::GetThreadAvailableCoreMask());
        nn::os::SetThreadName(thread, name);
        nn::os::StartThread(thread);
    }
}

void Manager::resetCache() {
    std::lock_guard<nn::os::ReaderWriterLock> lock(m_CacheLock);
    if (m_CacheMounted) {
        nn::fs::Unmount("cache");
        std::lock_guard<nn::os::Mutex> cacheLock(m_CacheMutex);
        m_CacheDisk.reset();
        m_CacheList.clear();
        m_CacheMounted = false;
        m_CacheHits = 0;
        m_CacheLookups = 0;
    }
    if (m_CacheEnabled) {
        size_t size = nn::fs::GetRamDiskBufferSize(m_CacheDiskSize);
        m_CacheDisk.reset(static_cast<u8*>(mem::g_Manager->Alloc(size, 0x10, 1)));
        m_CacheDisk.get_deleter() = [](u8* data) {
            if (data != nullptr) {
                mem::g_Manager->GetAllocator(1)->Free(data);
            }
        };
        NN_ABORT_UNLESS_RESULT_SUCCESS(nn::fs::MountRamDisk("cache", m_CacheDisk.get(), size));
        m_CacheMounted = true;
    }
}

void Manager::updateSetup() {
    uintptr_t message;
    if (nn::os::TryReceiveLightMessageQueue(&message, &m_SetupQueue)) {
        do {
            std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
            File* file = reinterpret_cast<File*>(message);
            file->_setupTask();
            if (file->isFlag(File::FLAG_DISCARD)) {
                release(file);
            }
        } while (nn::os::TryReceiveLightMessageQueue(&message, &m_SetupQueue));
    }
}

bool Manager::exists(const char* name) {
    std::lock_guard<nn::os::Mutex> lock(m_ExistsMutex);
    std::unordered_map<std::string, bool>::iterator it = m_Exists.find(name);
    if (it != m_Exists.end()) {
        return it->second;
    }
    {
        FilePath path(name, false);
        strcat(path.m_Path, ".zst");
        nn::fs::DirectoryEntryType type;
        if (nn::fs::GetEntryType(&type, path.getPath()).IsSuccess()) {
            m_Exists[name] = true;
            return true;
        }
    }
    {
        FilePath path(name, false);
        nn::fs::DirectoryEntryType type;
        if (nn::fs::GetEntryType(&type, path.getPath()).IsSuccess()) {
            m_Exists[name] = true;
            return true;
        }
    }
    m_Exists[name] = false;
    return false;
}

void Manager::preLoadFile(const char* name, std::function<void(CacheFile*)> callback, nn::MemoryResource* memory) {
    std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
    if (isCacheAvailable()) {
        u64 hash = crc32(0, name, strlen(name));
        FileList::iterator it = lowerBound(hash);
        if (it == m_Files.end() || it->m_Path.m_Hash != hash || it->isFlag(File::FLAG_DISCARD)) {
            CacheFile* file = new (memory->allocate(sizeof(CacheFile))) CacheFile(this, name, memory, callback);
            file->m_RefCount++;
            m_Files.insert(it, *file);
            nn::os::SendLightMessageQueue(&m_BackgroundLoadQueue, reinterpret_cast<uintptr_t>(file));
        }
    }
}

void Manager::preLoadFileDecomped(const char* name, std::function<void(CacheFile*)> callback,
                                  nn::MemoryResource* memory) {
    std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
    if (isCacheAvailable()) {
        u64 hash = crc32(0, name, strlen(name));
        FileList::iterator it = lowerBound(hash);
        if (it == m_Files.end() || it->m_Path.m_Hash != hash || it->isFlag(File::FLAG_DISCARD)) {
            CacheFile* file =
                new (memory->allocate(sizeof(DecompedCacheFile))) DecompedCacheFile(this, name, memory, callback);
            file->m_RefCount++;
            m_Files.insert(it, *file);
            nn::os::SendLightMessageQueue(&m_BackgroundLoadQueue, reinterpret_cast<uintptr_t>(file));
        }
    }
}

// 0x7100306300
CacheFile::~CacheFile() {}

// Frees a released file once the GPU can no longer be using its data (RTTI fs::FileDeleter).
class FileDeleter : public gfx::Manager::Delay {
public:
    explicit FileDeleter(File* file) : m_File(file) {}
    // 0x7100308350
    void exec() override {
        std::lock_guard<nn::os::Mutex> lock(g_Manager->m_FileMutex);
        g_Manager->m_DyingFiles.erase(*m_File);
        nn::MemoryResource* memory = m_File->m_Memory;
        m_File->~File();
        memory->deallocate(m_File, 0, 0x10);
    }

    File* m_File;  // 0x20
};

// 0x7100303a00
void Manager::release(File* file) {
    std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
    if (file->m_RefCount >= 2) {
        file->m_RefCount--;
        return;
    }
    if (!file->isFlag(File::FLAG_READY)) {
        // Still loading: renamed out of the way of a new open, and dropped once loaded.
        file->m_Path.m_Name[0] = '#';
        file->m_Path.m_Hash = crc32(0, file->m_Path.m_Name, strlen(file->m_Path.m_Name));
        file->onFlag(File::FLAG_DISCARD);
        return;
    }
    m_Files.erase(*file);
    if (gfx::g_Manager == nullptr || !file->_isGpuResource()) {
        nn::MemoryResource* memory = file->m_Memory;
        file->~File();
        memory->deallocate(file, 0, 0x10);
        return;
    }
    m_DyingFiles.push_front(*file);
    gfx::Manager::DelayQueue& queue = gfx::g_Manager->m_DelayQueue;
    queue.m_List.push_back(new FileDeleter(file));
    gfx::Manager::Delay* deleter = queue.m_List.back();
    deleter->m_Target = gfx::Manager::toDelayTarget(static_cast<void*>(file));
    s64 serial = queue.m_Serial;
    queue.m_Serial = serial < -1 ? 0 : serial + 1;
    deleter->m_Serial = serial;
}

// preLoad and autoPreLoad (0x7100304a78, 0x7100305448) are in src/fs/manager_preload.cpp: written
// here, clang names their closures before the constructor's and resetCache's, which main calls
// $_0 and $_1 (their RTTI names).

// 0x710030496c
size_t Manager::getAlignment(const char* name) {
    const char* end = name + strlen(name);
    if (strcmp(end - 4, ".zst") == 0) {
        end -= 4;
    }
    for (size_t i = 0; i < sizeof(s_AlignmentRules) / sizeof(s_AlignmentRules[0]); i++) {
        if (strcmp(s_AlignmentRules[i].extension, end - s_AlignmentRules[i].length) == 0) {
            return s_AlignmentRules[i].alignment;
        }
    }
    return 0x10;
}

}  // namespace fs

// FAKE: instantiates the string sort and unique of the map preload (0x7100305448), which main
// keeps out of line; the preload draft is in another file and would inline them.
template std::string* std::unique<std::string*, std::__equal_to<std::string, std::string> >(
    std::string*, std::string*, std::__equal_to<std::string, std::string>);
template void std::__sort<std::__less<std::string, std::string>&, std::string*>(
    std::string*, std::string*, std::__less<std::string, std::string>&);
