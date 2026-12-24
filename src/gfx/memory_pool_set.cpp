// gfx::MemoryPoolSet's pools and the start-up data (scene::StartupData), with the static initialiser that both
// share.

#include <cstring>
#include <string>

#include "fs/archive_property_file.h"
#include "fs/manager.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "mem/manager.h"
#include "scene/startup_data.h"
#include "fs/memory.h"


namespace fs {
/** The start-up data's file list: this copy ignores its memory argument and allocates from fs::g_Memory. */
template <>
ArchivePropertyFile* Manager::open<ArchivePropertyFile>(const char* name, nn::MemoryResource*) {
    nn::MemoryResource* memory = &g_Memory;
    std::lock_guard<nn::os::Mutex> lock(m_FileMutex);
    u64 hash = crc32(0, name, strlen(name));
    FileList::iterator it = lowerBound(hash);
    File* file;
    if (it == m_Files.end() || it->m_Path.m_Hash != hash ||
        (file = &*it)->isFlag(File::FLAG_PRELOAD | File::FLAG_DISCARD)) {
        file = new (memory->allocate(sizeof(ArchivePropertyFile), 0x10)) ArchivePropertyFile(this, name, memory);
        file->m_RefCount++;
        m_Files.insert(it, *file);
        nn::os::SendLightMessageQueue(&m_LoadQueue, reinterpret_cast<uintptr_t>(file));
    } else {
        file->m_RefCount++;
        file->offFlag(File::FLAG_DISCARD);
    }
    return static_cast<ArchivePropertyFile*>(file);
}
}  // namespace fs

namespace gfx {

/** Adds the one pool of `arg` and names the set after it (mode 1). */
void MemoryPoolSet::addPool(const GpuMemory::InitArg& arg) {
    Manager* manager = m_Manager;
    GpuMemory* memory = new GpuMemory(manager, arg);
    manager->addGpuMemory(memory);
    m_Pools.push_back(memory);
    m_Name = arg.m_Name;
    m_Mode = 1;
}

/** Adds a pool of `size` bytes, named after the set and the pool's index. */
void MemoryPoolSet::addPool(size_t size) {
    std::string name = m_Name + std::to_string(m_Pools.size());
    GpuMemory::InitArg arg;
    arg.m_Name = name.c_str();
    arg.m_PoolProperty = 0x22;
    arg.m_Size = size;
    Manager* manager = m_Manager;
    GpuMemory* memory = new GpuMemory(manager, arg);
    manager->addGpuMemory(memory);
    m_Pools.push_back(memory);
}

/** Takes `size` bytes from a pool. With mode 2 a new pool is added when none has room. */
// FAKE: noinline: the original calls it out of line from UniformBuffer::initialize and DefaultObj::C2.
__attribute__((noinline)) MemoryPoolSet::Allocation MemoryPoolSet::allocate(size_t size, size_t alignment) {
    Allocation result;
    result.m_IsValid = false;
    result.m_Pool = nullptr;
    result.m_Offset = 0;
    GpuMemory* memory;
    ptrdiff_t offset;
    if (m_Mode == 1) {
        memory = m_Pools[0];
        offset = (memory->m_Offset + alignment - 1) & -alignment;
        result.m_IsValid = static_cast<size_t>(offset + size) <= memory->m_Size;
        if (!result.m_IsValid) {
            return result;
        }
    } else {
        if (m_Mode != 2) {
            return result;
        }
        // The pools in order; a new one when none has room.
        size_t i = 0;
        while (!result.m_IsValid) {
            memory = m_Pools[i];
            offset = (alignment - 1 + memory->m_Offset) & -alignment;
            result.m_IsValid = static_cast<size_t>(offset + size) <= memory->m_Size;
            // FAKE: branch weight: the original falls through to the latch, the fit's tail out of line.
            if (__builtin_expect_with_probability(result.m_IsValid, 0, 0.9)) {
                break;
            }
            i++;
            if (i >= m_Pools.size()) {
                addPool(0x2000000);
            }
        }
    }
    result.m_Pool = &memory->m_Pool;
    memory->m_Offset = offset + size;
    result.m_Offset = offset;
    return result;
}

}  // namespace gfx

namespace scene {

// Kept (possibly original): hidden: the boot scene reaches the variable directly, this file through a pointer.
__attribute__((visibility("hidden"))) StartupData g_StartupDataInstance;

StartupData::~StartupData() {
    release();
    g_StartupData = nullptr;
}

/** Releases the setting files. */
void StartupData::release() {
    for (s32 i = 0; i < KIND_COUNT; i++) {
        if (m_Files[i] != nullptr) {
            m_Files[i]->m_Manager->release(m_Files[i]);
            m_Files[i] = nullptr;
        }
    }
}

/** How the names of each kind are looked up. */
const StartupData::Kind StartupData::s_Kinds[KIND_COUNT] = {
    {"contents:/graphics/settings/render_params.data", "contents:/graphics/settings/render_params/%s.set", nullptr,
     nullptr, nullptr},
    {"contents:/graphics/settings/sub_render_params.data", "contents:/graphics/settings/render_params/%s.set",
     nullptr, "_Sub", nullptr},
    {"contents:/graphics/settings/chara.data", "contents:/graphics/settings/chara/%s.prop", "P_", nullptr, "Default"},
    {"contents:/graphics/settings/capt.data", "contents:/graphics/settings/capt/%s.prop", nullptr, nullptr, nullptr},
    {"contents:/graphics/settings/effect.data", "contents:/graphics/settings/effect/%s.prop", nullptr, nullptr,
     nullptr},
    {"contents:/graphics/settings/item.data", "contents:/graphics/settings/item/%s.prop", nullptr, nullptr,
     "O_Global"},
    {"contents:/graphics/settings/wave.data", "contents:/graphics/settings/wave/%s.prop", nullptr, nullptr, nullptr},
    {"contents:/graphics/settings/other.data", "contents:/graphics/settings/other/%s.prop", nullptr, nullptr,
     nullptr},
};

/** Asks for the setting files, after releasing the old ones. */
void StartupData::load() {
    static const char* const s_Paths[KIND_COUNT] = {
        "contents:/graphics/settings/render_params.data",
        "contents:/graphics/settings/sub_render_params.data",
        "contents:/graphics/settings/chara.data",
        "contents:/graphics/settings/capt.data",
        "contents:/graphics/settings/effect.data",
        "contents:/graphics/settings/item.data",
        "contents:/graphics/settings/wave.data",
        "contents:/graphics/settings/other.data",
    };
    release();
    for (s32 i = 0; i < KIND_COUNT; i++) {
        m_Files[i] = fs::g_Manager->exists(s_Paths[i])
                         ? fs::g_Manager->open<fs::ArchivePropertyFile>(s_Paths[i], &fs::g_Memory)
                         : nullptr;
    }
}

/** Whether every setting file is loaded. */
bool StartupData::IsLoaded() {
    // Written out one file at a time: each failing test returns on its own.
    StartupData& data = g_StartupDataInstance;
    if (data.m_Files[0] != nullptr && !data.m_Files[0]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[1] != nullptr && !data.m_Files[1]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[2] != nullptr && !data.m_Files[2]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[3] != nullptr && !data.m_Files[3]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[4] != nullptr && !data.m_Files[4]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[5] != nullptr && !data.m_Files[5]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[6] != nullptr && !data.m_Files[6]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (data.m_Files[7] != nullptr && !data.m_Files[7]->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    return true;
}

namespace {

/** The name of a set of `kind`: the name with the kind's prefix (kind 2) or suffix (kind 1). */
std::string MakeSetName(s32 kind, const char* name, size_t length) {
    std::string key;
    if (kind == 2) {
        key.assign(StartupData::s_Kinds[kind].m_Prefix);
        key.append(name, length);
    } else if (kind == 1) {
        key.assign(name, length);
        key.append(StartupData::s_Kinds[kind].m_Suffix);
    } else {
        key.assign(name, length);
    }
    return key;
}

/** The set of `file` whose key is the CRC-32 of `key`, or null. */
fs::ArchiveProperties::Property* FindSet(fs::ArchivePropertyFile* file, const char* key) {
    if (file == nullptr) {
        return nullptr;
    }
    u32 hash = crc32(0, key, strlen(key));
    std::map<u32, std::unique_ptr<fs::ArchiveProperties::Property> >::iterator it = file->m_Properties.find(hash);
    if (it == file->m_Properties.end()) {
        return nullptr;
    }
    return it->second.get();
}

}  // namespace

/**
 * The property set `name` of the settings of `kind`; for the characters and items, with `withDefault`, the
 * default set when there is none.
 */
StartupData::PropertyRef StartupData::getProperty(s32 kind, const char* name, size_t length,
                                                  bool withDefault) const {
    PropertyRef ref;
    const Kind& k = s_Kinds[kind];
    const char* fallback = nullptr;
    size_t fallbackLen = 0;
    if (kind == 5 || kind == 2) {
        fallback = k.m_Default;
        fallbackLen = strlen(fallback);
        // FAKE: prioritizes fallbackLen in callee-saved register allocation
        FAKE_VALUE(fallbackLen);
    }
    struct Candidate {
        const char* name;
        size_t length;
    };
    Candidate candidates[2] = {
        {name, length},
        {fallback, fallbackLen},
    };
    const char* const& suffix = k.m_Suffix;
    const char* const& prefix = k.m_Prefix;
    for (const Candidate& c : candidates) {
        const char* cname = c.name;
        size_t clen = c.length;
        if (clen != 0) {
            const char* keyPtr = cname;
            std::string key;
            if (kind == 2) {
                key.assign(prefix);
                key.append(cname, clen);
                keyPtr = key.c_str();
            } else if (kind == 1) {
                key.assign(cname, clen);
                key.append(suffix);
                keyPtr = key.c_str();
            }
            if (withDefault) {
                ref.m_Property = FindSet(m_Files[kind], keyPtr);
                if (ref.m_Property != nullptr) {
                    ref.m_Name = cname;
                    break;
                }
            } else {
                ref.m_Property = nullptr;
            }
        }
    }
    return ref;
}

/** Whether the settings of `kind` have a property set `name`. */
bool StartupData::hasProperty(s32 kind, const char* name, size_t length) const {
    const char* keyPtr = name;
    std::string key;
    const Kind& k = s_Kinds[kind];
    if (kind == 2) {
        key.assign(k.m_Prefix);
        key.append(name, length);
        keyPtr = key.c_str();
    } else if (kind == 1) {
        const Kind* pk = &k;
        key.assign(name, length);
        // FAKE: keeps &s_Kinds[kind] live in a callee-saved register across assign
        FAKE_VALUE(pk);
        key.append(pk->m_Suffix);
        keyPtr = key.c_str();
    }
    fs::ArchivePropertyFile* file = m_Files[kind];
    bool found = false;
    if (file != nullptr) {
        u32 hash = crc32(0, keyPtr, strlen(keyPtr));
        std::map<u32, std::unique_ptr<fs::ArchiveProperties::Property> >::iterator it = file->m_Properties.find(hash);
        found = it != file->m_Properties.end() && it->second.get() != nullptr;
        // FAKE: keeps the lookup's result merge apart from the null-file path
        FAKE_VALUE(file);
    }
    return found;
}

}  // namespace scene
