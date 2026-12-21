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

// 0x7100ebffd8
// FAKE: no_destroy (docs/FAKES.md): main registers no destructor for it (no exit-time code).
[[clang::no_destroy]] Memory g_Memory;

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

// The queue of the decode thread the caller runs on. Inlined, it is optimised on its own first:
// the queue's address is the indexed element plus the array's offset, computed in the loop as main's.
static nn::os::LightMessageQueueType* GetDecodeQueue(Manager* manager) {
    return &manager->m_DecodeQueues[manager->getDecodeThreadIndex()];
}

// The decode threads: decompress each chunk into the file's buffer and wake the loader once the
// buffer is full.
// 0x7100305cd4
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

void Manager::addCacheEntry(CacheEntry::Info& info) { m_CacheList.emplace_back(info); }

bool ExistsZst(const char* path) {
    // FAKE: u64 out-param (docs/FAKES.md): main's slot for the entry type is 8 bytes, which puts it
    // where its callers' frames have it.
    u64 typeStorage;
    nn::fs::DirectoryEntryType& type = *reinterpret_cast<nn::fs::DirectoryEntryType*>(&typeStorage);
    char zstPath[FilePath::LENGTH + 4];
    strcpy(zstPath, path);
    strcat(zstPath, ".zst");
    return nn::fs::GetEntryType(&type, zstPath).IsSuccess();
}

bool CacheExistsZst(const char* path) {
    // FAKE: u64 out-param (docs/FAKES.md), as in ExistsZst.
    u64 typeStorage;
    nn::fs::DirectoryEntryType& type = *reinterpret_cast<nn::fs::DirectoryEntryType*>(&typeStorage);
    char zstPath[FilePath::LENGTH];
    strcpy(zstPath, path);
    strcat(zstPath, ".zst");
    return nn::fs::GetEntryType(&type, zstPath).IsSuccess();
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
    m_DyingFiles.push_back(*file);
    gfx::Manager::DelayQueue& queue = gfx::g_Manager->m_DelayQueue;
    std::unique_ptr<gfx::Manager::Delay>& deleter = queue.m_List.emplace_back(new FileDeleter(file));
    deleter->m_Target = gfx::Manager::toDelayTarget(static_cast<void*>(file));
    gfx::Manager::Delay* d = deleter.get();
    s64 serial = queue.m_Serial;
    queue.m_Serial = serial < -1 ? 0 : serial + 1;
    d->m_Serial = serial;
}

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
// keeps out of line; the preload draft below would inline them.
template std::string* std::unique<std::string*, std::__equal_to<std::string, std::string> >(
    std::string*, std::string*, std::__equal_to<std::string, std::string>);
// FAKE: the __wrap_iter unique of Renderer::endOtherRenderParams keeps its copy here (the preload lambdas
// used it before they called the pointer form; without this copy the renderer's back end inlines more).
template std::__wrap_iter<std::string*> std::unique<std::__wrap_iter<std::string*>,
                                                    std::__equal_to<std::string, std::string> >(
    std::__wrap_iter<std::string*>, std::__wrap_iter<std::string*>, std::__equal_to<std::string, std::string>);
template void std::__sort<std::__less<std::string, std::string>&, std::string*>(
    std::string*, std::string*, std::__less<std::string, std::string>&);

namespace fs {

// The map preloads follow getAlignment in main. Defined after the instantiations above, their
// closures are numbered after the constructor's and resetCache's ($_0, $_1), as main's RTTI names
// have them (defined before, clang numbers them first).

namespace {

// The files of a map's model, by extension, under "contents:/<directory>/<model name>.".
const char* s_ModelExtensions[] = {
    "bfres", "cam", "csb", "ctb", "light.bfres", "probe.bntx", "probe.data", "probe.header",
};

// The data modules of a map ("contents:/data/map/<map>/<module>.elf"); the last two are under
// "contents:/data/dbg/". The second word of each entry is not read here.
struct DataModule {
    const char* name;
    const void* reserved;
};

const DataModule s_DataModules[] = {
    {"data_Aobj", nullptr},    {"data_Bshape", nullptr}, {"data_Effect", nullptr},
    {"data_GobjRes", nullptr}, {"data_Item", nullptr},   {"data_MapLink", nullptr},
    {"data_Mobj", nullptr},    {"data_Npc", nullptr},    {"data_NpcDebug", nullptr},
    {"data_MobjDebug", nullptr},
};

const size_t DEBUG_MODULE_START = 8;

}  // namespace

// 0x7100304a78
void Manager::preLoad(const char* name, bool dispos, bool script, bool decomped) {
    const wld::fld::gmap::MapData* map = wld::fld::gmap::FindMapData(name, "");
    if (map == nullptr) {
        return;
    }

    // Formats the path and preloads the file. The unit marks by-value argument temporaries with a
    // lifetime start (configure.py): the two arms' std::function temporaries share one slot, below
    // the va_list copy. `path` is declared after va_start: its lifetime start between the va_list's
    // and va_start reorders the va_list stores.
    // 0x71003050e4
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
    // The same, with `callback` run once the file is loaded. LTO drops the format, which is
    // constant for each instance.
    // 0x7100304fac ($_3)
    // 0x71003051e8 ($_4)
    // 0x7100305318 ($_5)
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

    for (size_t i = 0; i < sizeof(s_ModelExtensions) / sizeof(s_ModelExtensions[0]); i++) {
        if (script && i == 0) {
            // Once the model is in, the map's scripts follow.
            // 0x71003064b0
            loadThen(
                [map, load](CacheFile*) {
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
                },
                "contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, s_ModelExtensions[i]);
        } else {
            load("contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, s_ModelExtensions[i]);
        }
    }

    {
        // The textures common to the area: the model name up to its '_'.
        std::string area = map->m_ModelName;
        size_t underscore = area.find('_');
        if (underscore != std::string::npos) {
            area.erase(underscore);
        }
        load("contents:/graphics/textures/common/%s.bntx", area.c_str());
        load("contents:/graphics/textures/dispos/%s.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s.detail.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s_btl.bntx", map->m_CourseId);
        load("contents:/graphics/textures/dispos/%s_btl.detail.bntx", map->m_CourseId);
    }
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_CourseId);
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_ModelName);
    load("contents:/effect/particle/%s.ptcl", map->m_CourseId);
    load("contents:/effect/particle/%s.bfres", map->m_CourseId);

    // The models the map's objects use (0x7100306cc0).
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
            const wld::fld::data::ObjData* obj = wld::fld::data::FindMobjData(entry->kind);
            bool replace = false;
            {
                as::string stg("STG0_02");
                const char* s = stg.c_str();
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
            const wld::fld::data::ModelData* model = wld::fld::data::FindModelMobj(obj->model, false);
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
        std::sort(paths.begin(), paths.end());
        // On pointers: main calls std::unique<std::string*> (as the map preload), not the __wrap_iter one.
        std::string* last = std::unique(paths.data(), paths.data() + paths.size());
        std::vector<std::string>::iterator first = paths.begin() + (last - paths.data());
        // FAKE: keeps end - first computed before erase's first != last test, where main has it (subs).
        ptrdiff_t n = paths.end() - first;
        FAKE_ASSUME_NONNEG(n);
        paths.erase(first, paths.end());
        for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
            load(it->c_str());
        }
    };
    // The models the map's NPCs use.
    auto loadNpcModels = [load](CacheFile* file) {
        bool skip = false;
        {
            as::string stg("STG0_02");
            const char* s = stg.c_str();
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
            const wld::fld::data::ModelData* model = wld::fld::data::FindModelNpc(npc->model);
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
        std::sort(paths.begin(), paths.end());
        // On pointers: main calls std::unique<std::string*> (as the map preload), not the __wrap_iter one.
        std::string* last = std::unique(paths.data(), paths.data() + paths.size());
        std::vector<std::string>::iterator first = paths.begin() + (last - paths.data());
        // FAKE: keeps end - first computed before erase's first != last test, where main has it (subs).
        ptrdiff_t n = paths.end() - first;
        FAKE_ASSUME_NONNEG(n);
        paths.erase(first, paths.end());
        for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
            load(it->c_str());
        }
    };
    const size_t moduleCount = sizeof(s_DataModules) / sizeof(s_DataModules[0]);
    if (!dispos) {
        for (size_t i = 0; i < moduleCount; i++) {
            if (i >= DEBUG_MODULE_START) {
                load("contents:/data/dbg/%s/%s.elf", map->m_MapId, s_DataModules[i].name);
            } else {
                load("contents:/data/map/%s/%s.elf", map->m_MapId, s_DataModules[i].name);
            }
        }
        return;
    }
    for (size_t i = 0; i < moduleCount; i++) {
        const char* module = s_DataModules[i].name;
        if (strcmp(module, "data_Mobj") == 0) {
            loadThen(loadMobjModels, "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else if (strcmp(module, "data_Npc") == 0) {
            loadThen(loadNpcModels, "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else {
            if (i >= DEBUG_MODULE_START) {
                load("contents:/data/dbg/%s/%s.elf", map->m_MapId, module);
            } else {
                load("contents:/data/map/%s/%s.elf", map->m_MapId, module);
            }
        }
    }
}

// 0x7100305448
void Manager::autoPreLoad() {
    if (!m_AutoPreLoad) {
        return;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field->m_MapElf == nullptr || field->m_MapElf->m_File == nullptr) {
        return;
    }
    const wld::fld::maplink::MapLinkData* links = static_cast<const wld::fld::maplink::MapLinkData*>(
        field->m_MapElf->m_File->getSymbol("wld::fld::data::maplink::s_mapLink"));
    if (links == nullptr || links->m_Map == nullptr) {
        return;
    }

    std::vector<std::string> maps;
    for (s32 i = 0; i < links->m_Count; i++) {
        if (links->m_Links == nullptr) {
            continue;
        }
        const wld::fld::maplink::LinkData& link = links->m_Links[i];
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
    std::string* unique = std::unique(maps.data(), maps.data() + maps.size());
    maps.erase(maps.begin() + (unique - maps.data()), maps.end());
    // The maps of other courses first, the current course's last.
    std::sort(maps.begin(), maps.end(), [](const std::string& a, const std::string& b) {
        const char* course = wld::fld::g_Manager->m_MapData->m_CourseId;
        return a.compare(0, strlen(course), course) != 0 && b.compare(0, strlen(course), course) == 0;
    });

    // The map the player came from goes first.
    as::string last = field->m_MaplinkManager->m_LastMapId;
    size_t count = maps.size();
    for (size_t i = 1; i < count; i++) {
        if (maps[i].compare(last) == 0) {
            std::swap(maps[0], maps[i]);
            break;
        }
    }
    for (size_t i = 0; i < count; i++) {
        if (!m_AutoPreLoadLimit || count - m_AutoPreLoadLimitCount <= i) {
            preLoad(maps[i].c_str(), g_Manager->m_AutoPreLoadDispos, false, false);
        }
    }
}

}  // namespace fs
