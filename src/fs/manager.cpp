// fs::Manager: the loading threads, the list of open files, the RAM disk with copies of files, and the preloading of the
// maps Mario may walk to next.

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
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/res/res.h"
#include "fake.h"

namespace fs {

namespace {

/** The data of these files is handed to the GPU, which needs it page-aligned. */
struct AlignmentRule {
    const char* extension;
    size_t length;
    size_t alignment;
};

const AlignmentRule s_AlignmentRules[] = {
    {".bfres", 6, 0x1000},
    {".ptcl", 5, 0x1000},
    {".bntx", 5, 0x1000},
    {".bfsha", 6, 0x1000},
    {".bffnt", 6, 0x1000},
    {".data", 5, 0x1000},
};

}  // namespace

// FAKE: no_destroy: the original doesn't destroy it at the end of the program.
[[clang::no_destroy]] Memory g_Memory;

/** Gives nn::fs its own work memory, from the default heap. */
static void* FsAllocate(size_t size) {
    return ::operator new(size);
}

/** Frees nn::fs's work memory. */
static void FsDeallocate(void* address, size_t) {
    ::operator delete(address);
}

/** The three loading threads: each loads the files it is sent and passes on those that need the main thread. */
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

/** The low-priority loading thread, which does the same for the files that are preloaded. */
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

/** The queue of the decode thread the caller runs on. */
static nn::os::LightMessageQueueType* GetDecodeQueue(Manager* manager) {
    return &manager->m_DecodeQueues[manager->getDecodeThreadIndex()];
}

/**
 * The decode threads: decompress each chunk into the file's buffer and wake the loader once the
 * buffer is full.
 */
static void DecodeThreadMain(void* argument) {
    Manager* manager = static_cast<Manager*>(argument);
    for (;;) {
        uintptr_t message;
        nn::os::ReceiveLightMessageQueue(&message, GetDecodeQueue(manager));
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
    : ManagerThreads(), m_UnusedFlag(false), m_FileMutex(true), m_UnusedFlag2(false), m_DecodeCounter(0), m_ExistsMutex(true), m_CacheMutex(true), m_CacheHits(0), m_CacheLookups(0), m_CacheEnabled(true), m_CacheMounted(false), m_FileDataCacheSize(0x2000000), m_CacheDiskSize(0x6000000), m_AutoPreLoad(true), m_AutoPreLoadDispos(false), m_AutoPreLoadSkipEvent(false), m_AutoPreLoadSameArea(false), m_AutoPreLoadLimit(false), m_AutoPreLoadLimitCount(3) {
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

/** Unmounts the RAM disk and forgets every copy, then mounts it again if the cache is on. */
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

/** Runs File::_setupTask on the main thread for each loaded file. */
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

/** Records a copy that was written to the RAM disk. */
void Manager::addCacheEntry(CacheEntry::Info& info) {
    m_CacheList.emplace_back(info);
}

/** Writes `<path>.zst` to `out`. */
void MakeZstPath(char* out, const char* path) {
    strcpy(out, path);
    strcat(out, ".zst");
}

/** Whether `<path>.zst` exists on disk, for CacheFile's loading task. */
bool CacheExistsZst(const char* path) {
    // FAKE: the entry type gets 8 bytes, as in the original.
    u64 typeStorage;
    nn::fs::DirectoryEntryType& type = *reinterpret_cast<nn::fs::DirectoryEntryType*>(&typeStorage);
    char zstPath[FilePath::LENGTH];
    strcpy(zstPath, path);
    strcat(zstPath, ".zst");
    return nn::fs::GetEntryType(&type, zstPath).IsSuccess();
}

/** Whether `name` exists on disk, compressed or not; the answer is remembered. */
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

/**
 * Loads `name` ahead of use on the low-priority loading thread, unless it is open already, so that a copy of it is on
 * the RAM disk; `callback` runs once it is loaded.
 */
void Manager::preLoadFile(const char* name, const std::function<void(CacheFile*)>& callback, nn::MemoryResource* memory) {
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

/** The same as preLoadFile, but the copy on the RAM disk is decompressed. */
void Manager::preLoadFileDecomped(const char* name, const std::function<void(CacheFile*)>& callback,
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

/** Frees a released file once the GPU can no longer be using its data (RTTI fs::FileDeleter). */
class FileDeleter : public gfx::Manager::Delay {
public:
    explicit FileDeleter(File* file) : m_File(file) {}
    /** Destroys the file and frees it. */
    void exec() override {
        std::lock_guard<nn::os::Mutex> lock(g_Manager->m_FileMutex);
        g_Manager->m_DyingFiles.erase(*m_File);
        nn::MemoryResource* memory = m_File->m_Memory;
        m_File->~File();
        memory->deallocate(m_File, 0, 0x10);
    }

    File* m_File;  // 0x20
};

/**
 * Drops a file whose last reference is gone: at once, after the frame when the GPU may still use its data, or
 * once it is loaded when it is still loading.
 */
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
    m_DyingFiles.push_back(*file);
    gfx::Manager::DelayQueue& queue = gfx::g_Manager->m_DelayQueue;
    std::unique_ptr<gfx::Manager::Delay>& deleter = queue.m_List.emplace_back(new FileDeleter(file));
    deleter->m_Target = gfx::Manager::toDelayTarget(static_cast<void*>(file));
    gfx::Manager::Delay* d = deleter.get();
    s64 serial = queue.m_Serial;
    queue.m_Serial = serial < -1 ? 0 : serial + 1;
    d->m_Serial = serial;
}

/** The alignment the data of a file needs, from its extension. */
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

// Kept (possibly original): instantiates the string sort and unique of the map preload, which the original calls; the
// preload below would have copies of them.
template std::string* std::unique<std::string*, std::__equal_to<std::string, std::string> >(
    std::string*, std::string*, std::__equal_to<std::string, std::string>);
template void std::__sort<std::__less<std::string, std::string>&, std::string*>(
    std::string*, std::string*, std::__less<std::string, std::string>&);

namespace fs {

namespace {

// The files of a map's model, by extension, under "contents:/<directory>/<model name>.". Ends with a
// null entry.
const char* const s_ModelExtensions[] = {
    "bfres",
    "cam",
    "csb",
    "ctb",
    "light.bfres",
    "probe.bntx",
    "probe.data",
    "probe.header",
    nullptr,
};

/**
 * The data modules of a map: "contents:/data/map/<map>/<name>.elf", or "contents:/data/dbg/..." for
 * the debug ones. Ends with a null entry.
 */
struct DataModule {
    const char* name;
    bool debug;
};

const DataModule s_DataModules[] = {
    {"data_Aobj", false},
    {"data_Bshape", false},
    {"data_Effect", false},
    {"data_GobjRes", false},
    {"data_Item", false},
    {"data_MapLink", false},
    {"data_Mobj", false},
    {"data_Npc", false},
    {"data_NpcDebug", true},
    {"data_MobjDebug", true},
    {nullptr, false},
};

}  // namespace

/** Sorts the paths and drops the duplicates. */
static void SortUnique(std::vector<std::string>& paths) {
    std::sort(paths.begin(), paths.end());
    std::string* last = std::unique(paths.data(), paths.data() + paths.size());
    std::vector<std::string>::iterator first = paths.begin() + (last - paths.data());
    // FAKE: computes the number of entries to erase before erase tests whether there are any.
    ptrdiff_t n = paths.end() - first;
    FAKE_ASSUME_NONNEG(n);
    paths.erase(first, paths.end());
}

/**
 * Loads the files of the map `name` ahead of use: its model, textures, effects and data modules, with `dispos` also the
 * models of the objects and NPCs placed on it, with `script` its scripts. `decomped` keeps the copies on the RAM disk
 * decompressed.
 */
void Manager::preLoad(const char* name, bool dispos, bool script, bool decomped) {
    const wld::fld::gmap::MapData* map = wld::fld::gmap::FindMapData(name, "");
    if (map == nullptr) {
        return;
    }

    // Formats the path and preloads the file.
    auto load = [decomped, this](const char* format, ...) {
        va_list args;
        va_start(args, format);
        char path[0x100];
        vsnprintf(path, sizeof(path), format, args);
        va_end(args);
        if (!decomped) {
            preLoadFile(path, std::function<void(CacheFile*)>(), &g_Memory);
        } else {
            preLoadFileDecomped(path, std::function<void(CacheFile*)>(), &g_Memory);
        }
    };
    // The same, with `callback` run once the file is loaded.
    auto loadThen = [decomped, this](const auto& callback, const char* format, ...) {
        va_list args;
        va_start(args, format);
        char path[0x100];
        vsnprintf(path, sizeof(path), format, args);
        va_end(args);
        if (!decomped) {
            preLoadFile(path, callback, &g_Memory);
        } else {
            preLoadFileDecomped(path, callback, &g_Memory);
        }
    };

    {
        // Once the model is in, the map's scripts follow.
        auto loadScripts = [map, load](CacheFile*) {
            std::vector<std::string> paths;
            std::string directory = "contents:/script/wld/fld/map/";
            directory.append(map->m_CourseId);
            directory.append("/");
            nn::fs::DirectoryHandle handle;
            if (nn::fs::OpenDirectory(&handle, directory.c_str(), nn::fs::OpenDirectoryMode_File).IsSuccess()) {
                int64_t count = 0;
                nn::fs::GetDirectoryEntryCount(&count, handle);
                nn::fs::DirectoryEntry* entries = new nn::fs::DirectoryEntry[count]();
                int64_t read = 0;
                nn::fs::ReadDirectory(&read, entries, handle, count);
                for (int64_t j = 0; read > j; j++) {
                    std::string path = directory;
                    path.append(entries[j].name);
                    size_t zst = path.find(".zst");
                    if (zst != std::string::npos) {
                        path.erase(zst);
                    }
                    paths.emplace_back(path);
                }
                nn::fs::CloseDirectory(handle);
                delete[] entries;
            }
            for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
                load(it->c_str());
            }
        };
        for (s32 i = 0; s_ModelExtensions[i] != nullptr; i++) {
            const char* ext = s_ModelExtensions[i];
            if (i == 0 && script) {
                loadThen(loadScripts, "contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, ext);
            } else {
                load("contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, ext);
            }
        }
    }

    {
        // The textures common to the area: the model name up to its '_', or the course when it has none.
        std::string area = map->m_ModelName;
        size_t underscore = area.find('_');
        if (underscore != std::string::npos) {
            area.erase(underscore);
            load("contents:/graphics/textures/common/%s.bntx", area.c_str());
        } else {
            load("contents:/graphics/textures/common/%s.bntx", map->m_CourseId);
        }
        load("contents:/graphics/textures/dispos/%s.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s.detail.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s_btl.bntx", map->m_CourseId);
        load("contents:/graphics/textures/dispos/%s_btl.detail.bntx", map->m_CourseId);
    }
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_CourseId);
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_ModelName);
    load("contents:/effect/particle/%s.ptcl", map->m_CourseId);
    load("contents:/effect/particle/%s.bfres", map->m_CourseId);

    // The models the map's objects use. Up to the event STG0_02 the ships and the sky of the course "aaa" have the
    // model of a marker instead.
    auto loadMobjModels = [load](CacheFile* file) {
        ElfFile* elf = g_Manager->openNow<ElfFile>(file->m_Path.getName(), &g_Memory);
        const s32* numPtr =
            static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposMobj_num"));
        s32 num = numPtr != nullptr ? *numPtr : 0;
        std::vector<std::string> paths;
        for (s32 i = 0; i < num; i++) {
            const wld::fld::data::DisposMobj* dispos =
                static_cast<const wld::fld::data::DisposMobj*>(
                    elf->getSymbol("wld::fld::data::s_disposMobj"));
            const wld::fld::data::DisposMobj* entry = dispos != nullptr ? &dispos[i] : nullptr;
            const wld::fld::mobj::MobjData* obj = wld::fld::data::FindMobjData(entry->kind);
            bool replace = false;
            {
                as::string stg("STG0_02");
                const char* s = stg.c_str();
                // The event of the story to compare with is the pouch's, whatever object the call is made on.
                if (static_cast<u32>(reinterpret_cast<const pouch::GswEvent*>(s)->CompareNo(s) + 1) <= 1 &&
                    strcmp(pouch::g_PouchData->courseName.c_str(), "aaa") == 0) {
                    replace = true;
                }
            }
            if (replace) {
                const char* kind = entry->kind;
                if (strcmp(kind, "Mobj_ShipMRK") == 0 || strcmp(kind, "Mobj_ShipCRTZ") == 0 ||
                    strcmp(kind, "Mobj_CloudF") == 0 || strcmp(kind, "Mobj_SunAndMoon") == 0) {
                    obj = wld::fld::data::FindMobjData("Mobj_NOKTMarker");
                }
            }
            if (obj == nullptr) {
                continue;
            }
            const wld::fld::data::ModelSet* model = wld::fld::data::FindModelMobj(obj->model, false);
            if (model == nullptr) {
                continue;
            }
            for (u32 j = 0; j < model->m_FileCount; j++) {
                const wld::fld::data::ModelFile& modelFile = model->m_Files[j];
                paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                modelFile.m_Name + ".bfres");
                paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                modelFile.m_Name + ".csb");
                paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                modelFile.m_Name + ".light.bfres");
            }
        }
        elf->m_Manager->release(elf);
        SortUnique(paths);
        for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
            load(it->c_str());
        }
    };
    // The models the map's NPCs use; none in the course "aaa" up to the event STG0_02.
    auto loadNpcModels = [load](CacheFile* file) {
        bool skip = false;
        {
            as::string stg("STG0_02");
            const char* s = stg.c_str();
            // The event of the story to compare with is the pouch's, whatever object the call is made on.
            if (static_cast<u32>(reinterpret_cast<const pouch::GswEvent*>(s)->CompareNo(s) + 1) <= 1 &&
                strcmp(pouch::g_PouchData->courseName.c_str(), "aaa") == 0) {
                skip = true;
            }
        }
        if (skip) {
            return;
        }
        ElfFile* elf = g_Manager->openNow<ElfFile>(file->m_Path.getName(), &g_Memory);
        const s32* numPtr =
            static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposNpc_num"));
        s32 num = numPtr != nullptr ? *numPtr : 0;
        std::vector<std::string> paths;
        for (s32 i = 0; i < num; i++) {
            const wld::fld::npc::DisposNpc* dispos =
                static_cast<const wld::fld::npc::DisposNpc*>(
                    elf->getSymbol("wld::fld::data::s_disposNpc"));
            const wld::fld::npc::DisposNpc* entry = dispos != nullptr ? &dispos[i] : nullptr;
            const wld::fld::npc::NpcData* npc = wld::fld::data::FindNpcData(entry->npcId);
            if (npc == nullptr) {
                continue;
            }
            const wld::fld::data::ModelSet* model = wld::fld::data::FindModelNpc(npc->model);
            if (model == nullptr) {
                continue;
            }
            for (u32 j = 0; j < model->m_FileCount; j++) {
                const wld::fld::data::ModelFile& modelFile = model->m_Files[j];
                paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                modelFile.m_Name + ".bfres");
            }
        }
        elf->m_Manager->release(elf);
        SortUnique(paths);
        for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
            load(it->c_str());
        }
    };
    if (!dispos) {
        for (s32 i = 0; s_DataModules[i].name != nullptr; i++) {
            if (s_DataModules[i].debug) {
                load("contents:/data/dbg/%s/%s.elf", map->m_MapId, s_DataModules[i].name);
            } else {
                load("contents:/data/map/%s/%s.elf", map->m_MapId, s_DataModules[i].name);
            }
        }
        return;
    }
    for (s32 i = 0; const char* module = s_DataModules[i].name; i++) {
        if (strcmp(module, "data_Mobj") == 0) {
            loadThen(loadMobjModels, "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else if (strcmp(module, "data_Npc") == 0) {
            loadThen(loadNpcModels, "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else {
            if (s_DataModules[i].debug) {
                load("contents:/data/dbg/%s/%s.elf", map->m_MapId, module);
            } else {
                load("contents:/data/map/%s/%s.elf", map->m_MapId, module);
            }
        }
    }
}

/** Removes the repeated entries of a sorted list. */
static inline void RemoveDuplicates(std::vector<std::string>& list) {
    // On pointers, as in SortUnique.
    std::string* last = std::unique(&*list.begin(), &*list.end());
    std::vector<std::string>::iterator first = list.begin() + (last - &*list.begin());
    // FAKE: computes the number of entries to erase before erase tests whether there are any.
    ptrdiff_t n = list.end() - first;
    FAKE_ASSUME_NONNEG(n);
    list.erase(first, list.end());
}

/** Preloads the maps the loaded map links to, when m_AutoPreLoad is set. */
void Manager::autoPreLoad() {
    if (!m_AutoPreLoad) {
        return;
    }
    if (wld::fld::g_Manager->m_MapElf == nullptr || wld::fld::g_Manager->m_MapElf->m_File == nullptr) {
        return;
    }
    const wld::fld::maplink::MapLinkData* links = static_cast<const wld::fld::maplink::MapLinkData*>(
        wld::fld::g_Manager->m_MapElf->m_File->getSymbol("wld::fld::data::maplink::s_mapLink"));
    if (links == nullptr || links->m_Map == nullptr) {
        return;
    }

    std::vector<std::string> maps;
    s64 index = 0;
    for (u32 i = 0; i < static_cast<u32>(links->m_Count); i = static_cast<u32>(index) + 1) {
        const wld::fld::maplink::LinkData* entries = links->m_Links;
        // FAKE: hides the index from the optimiser, so that m_Links is loaded again in every pass.
        index = static_cast<s32>(i);
        FAKE_VALUE_VOLATILE(index);
        if (entries == nullptr) {
            continue;
        }
        const wld::fld::maplink::LinkData& link = entries[index];
        if (link.m_NextMap == nullptr) {
            continue;
        }
        const wld::fld::gmap::MapData* next = wld::fld::gmap::FindMapData(link.m_NextMap, "");
        if (next == nullptr) {
            continue;
        }
        const wld::fld::gmap::MapData* current = wld::fld::g_Manager->m_MapData;
        if (strcmp(current->m_ModelName, next->m_ModelName) == 0) {
            continue;
        }
        // The links of the event group ("イベント").
        if (m_AutoPreLoadSkipEvent && strcmp(link.m_Kind, "イベント") == 0) {
            continue;
        }
        if (m_AutoPreLoadSameArea && strcmp(current->m_CourseId, next->m_CourseId) != 0) {
            continue;
        }
        maps.emplace_back(link.m_NextMap);
    }
    std::sort(maps.begin(), maps.end());
    RemoveDuplicates(maps);
    // The maps of other courses first, the current course's last.
    std::sort(maps.begin(), maps.end(), [](const std::string& a, const std::string& b) {
        const char* course = wld::fld::g_Manager->m_MapData->m_CourseId;
        return a.compare(0, strlen(course), course) != 0 && b.compare(0, strlen(course), course) == 0;
    });

    // The map the player came from goes first.
    as::string last = wld::fld::g_Manager->m_MaplinkManager->m_LastMapId;
    size_t count = maps.size();
    for (size_t i = 1; i < count; i++) {
        if (maps[i].compare(last) == 0) {
            std::swap(maps[0], maps[i]);
            break;
        }
    }
    for (size_t i = 0; i < count; i++) {
        if (!m_AutoPreLoadLimit || i >= count - m_AutoPreLoadLimitCount) {
            preLoad(maps[i].c_str(), g_Manager->m_AutoPreLoadDispos, false, false);
        }
    }
}

}  // namespace fs
