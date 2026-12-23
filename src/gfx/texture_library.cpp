// gfx::TextureLibrary: the texture archives of the start-up data, of the map and of the display
// positions, and the lookup of their textures by group and name.

#include "fs/manager.h"
#include "gfx/darkness_filter.h"
#include "gfx/manager.h"
#include "fs/memory.h"
#include "nn/g3d/g3d_ResFile.h"

namespace gfx {

/** The texture `name` of the archive of `entry`, or null. */
static nn::gfx::ResTexture* FindInEntry(const TextureLibrary::Entry& entry, const char* name) {
    s32 index = entry.m_Archive->GetTextureDic()->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    return entry.m_Archive->GetResTexture(index);
}

/** The descriptor slot of `texture`, invalid for none. */
static nn::gfx::DescriptorSlot SlotOf(const nn::gfx::ResTexture* texture) {
    return texture != nullptr ? texture->GetUserDescriptorSlot() : nn::gfx::DescriptorSlot();
}

/** The view and descriptor slot of `texture`. */
static nn::g3d::TextureRef RefOf(const nn::gfx::ResTexture* texture) {
    nn::g3d::TextureRef ref;
    ref.pTextureView = texture->GetTextureView();
    ref.descriptorSlot = texture->GetUserDescriptorSlot();
    return ref;
}

/**
 * Whether every start-up archive is loaded (and there is one): the flag of the first archive not loaded ends
 * the walk.
 */
static bool IsStartupLoaded(const TextureLibrary& library) {
    if (library.m_Entries.empty()) {
        return false;
    }
    bool loaded = true;
    for (const TextureLibrary::Entry& entry : library.m_Entries) {
        loaded = entry.m_IsLoaded;
        if (!loaded) {
            break;
        }
    }
    return loaded;
}

/** Loads the start-up textures. */
void TextureLibrary::loadStartup() {
    static const struct {
        const char* m_Path;
        s32 m_Group;
    } s_Archives[] = {
        {"contents:/graphics/textures/common/default.bntx", 0},
        {"contents:/graphics/textures/ibl/Common.bntx", 1},
        {"contents:/graphics/textures/gobj.bntx", 2},
        {"contents:/graphics/textures/event.bntx", 3},
        {"contents:/graphics/textures/default.bntx", 8},
    };
    for (const auto& archive : s_Archives) {
        Entry entry;
        entry.m_File = fs::g_Manager->open<fs::BntxFile>(archive.m_Path, &fs::g_Memory);
        entry.m_Path = archive.m_Path;
        entry.m_Group = archive.m_Group;
        entry.m_IsLoaded = false;
        m_Entries.emplace_back(entry);
    }
}

/**
 * Opens the archive `path` into group `group` of the map's or the display positions' textures unless it is
 * there already.
 */
void TextureLibrary::loadMap(s32 group, const char* path) {
    if (!fs::g_Manager->exists(path)) {
        return;
    }
    for (const Entry& entry : m_MapEntries) {
        if (entry.m_Group == group && entry.m_Path == path) {
            return;
        }
    }
    Entry entry;
    entry.m_File = fs::g_Manager->open<fs::BntxFile>(path, &fs::g_Memory);
    entry.m_Path = path;
    entry.m_Group = group;
    entry.m_IsLoaded = false;
    m_MapEntries.emplace_back(entry);
}

/**
 * Starts loading the texture file of a display position set for `group`. A file that is missing or already in
 * that group is skipped.
 */
void TextureLibrary::loadDispos(s32 group, const char* path) {
    if (!fs::g_Manager->exists(path)) {
        return;
    }
    for (const Entry& entry : m_DisposEntries) {
        if (entry.m_Group == group && entry.m_Path == path) {
            return;
        }
    }
    Entry entry;
    entry.m_File = fs::g_Manager->open<fs::BntxFile>(path, &fs::g_Memory);
    entry.m_Path = path;
    entry.m_Group = group;
    entry.m_IsLoaded = false;
    m_DisposEntries.emplace_back(entry);
}

/** Takes the archive of each entry whose file has become ready. */
void TextureLibrary::update() {
    std::vector<Entry>* lists[] = {&m_Entries, &m_MapEntries, &m_DisposEntries};
    for (std::vector<Entry>* list : lists) {
        for (Entry& entry : *list) {
            if (entry.m_File->isFlag(fs::File::FLAG_READY) && !entry.m_IsLoaded) {
                entry.m_Archive = nn::gfx::ResTextureFile::ResCast(entry.m_File->getData());
                entry.m_IsLoaded = true;
            }
        }
    }
}

/** The descriptor slot of texture `name` in group `group`, invalid if none. */
nn::gfx::DescriptorSlot TextureLibrary::findTexture(s32 group, const char* name) {
    nn::gfx::ResTextureFile* archive;
    s64 index;  // FAKE: FindIndex returns an int; the wide local gives the original's -1 test and merged index
    if (IsStartupLoaded(*this)) {
        for (const Entry& entry : m_Entries) {
            if (entry.m_Group == group) {
                archive = entry.m_Archive;
                index = archive->GetTextureDic()->FindIndex(name);
                if (index != -1) {
                    goto found;
                }
            }
        }
        for (const Entry& entry : m_MapEntries) {
            if (entry.m_IsLoaded && entry.m_Group == group) {
                archive = entry.m_Archive;
                index = archive->GetTextureDic()->FindIndex(name);
                if (index != -1) {
                    goto found;
                }
            }
        }
        for (const Entry& entry : m_DisposEntries) {
            if (entry.m_IsLoaded && entry.m_Group == group) {
                archive = entry.m_Archive;
                index = archive->GetTextureDic()->FindIndex(name);
                if (index != -1) {
                    goto found;
                }
            }
        }
    }
    return nn::gfx::DescriptorSlot();
found:
    return SlotOf(archive->GetResTexture(index));
}

/** The same, or the first default texture (group 8) when there is none. */
nn::g3d::TextureRef TextureLibrary::findTextureOrDefault(s32 group, const char* name) {
    nn::g3d::TextureRef ref = {};
    if (!IsStartupLoaded(*this)) {
        return ref;
    }
    // The first texture of the default archive.
    auto defaults = m_Entries.begin();
    for (; defaults != m_Entries.end(); ++defaults) {
        if (defaults->m_Group == 8) {
            break;
        }
    }
    nn::gfx::ResTexture* fallback = defaults->m_Archive->GetResTexture(0);

    for (const Entry& entry : m_Entries) {
        if (entry.m_Group == group) {
            s32 index = entry.m_Archive->GetTextureDic()->FindIndex(name);
            if (index != -1) {
                return RefOf(entry.m_Archive->GetResTexture(index));
            }
        }
    }
    for (const Entry& entry : m_MapEntries) {
        if (entry.m_IsLoaded && entry.m_Group == group) {
            s32 index = entry.m_Archive->GetTextureDic()->FindIndex(name);
            if (index != -1) {
                return RefOf(entry.m_Archive->GetResTexture(index));
            }
        }
    }
    for (const Entry& entry : m_DisposEntries) {
        if (entry.m_IsLoaded && entry.m_Group == group) {
            s32 index = entry.m_Archive->GetTextureDic()->FindIndex(name);
            if (index != -1) {
                return RefOf(entry.m_Archive->GetResTexture(index));
            }
        }
    }
    return RefOf(fallback);
}

/** The texture `arg` asks for among the loaded entries of [begin, end), or null. */
nn::gfx::ResTexture* TextureLibrary::find(const FindArg& arg, const Entry* begin, const Entry* end) {
    nn::gfx::ResTexture* result;
    for (const Entry* entry = begin; entry != end; ++entry) {
        if (!entry->m_IsLoaded || entry->m_Group != *arg.m_Group) {
            continue;
        }
        nn::gfx::ResTextureFile* archive = entry->m_Archive;
        std::string key = *arg.m_Prefix + *arg.m_Name;
        const nn::g3d::ResDic* dic = archive->GetTextureDic();
        s32 count = dic->GetCount();
        for (s32 i = 0; i < count; ++i) {
            std::string_view texName = dic->GetKey(i);
            const char* keyStr = key.c_str();
            size_t keyLen = keyStr != nullptr ? std::strlen(keyStr) : 0;
            size_t len = std::min(texName.length(), keyLen);
            int cmp = len != 0 ? std::memcmp(texName.data(), keyStr, len) : 0;
            if (cmp == 0 && keyLen >= texName.length() && keyLen <= texName.length()) {
                s32 index = dic->FindIndex(texName);
                if (index != -1) {
                    result = archive->GetResTexture(index);
                    goto done;
                }
            }
        }
        if (!arg.m_Name->empty()) {
            for (s32 i = 0; i < count; ++i) {
                std::string_view texName = dic->GetKey(i);
                const char* prefix = arg.m_Prefix->c_str();
                size_t prefixLen = prefix != nullptr ? std::strlen(prefix) : 0;
                if (texName.length() >= prefixLen &&
                    (prefixLen == 0 || std::memcmp(texName.data(), prefix, prefixLen) == 0)) {
                    const char* name = arg.m_Name->c_str();
                    size_t nameLen = name != nullptr ? std::strlen(name) : 0;
                    if (texName.length() >= nameLen &&
                        (nameLen == 0 || std::memcmp(texName.data() + texName.length() - nameLen, name, nameLen) == 0)) {
                        s32 index = dic->FindIndex(texName);
                        if (index != -1) {
                            result = archive->GetResTexture(index);
                            goto done;
                        }
                    }
                }
            }
        }
    }
    result = nullptr;
done:
    return result;
}

/** Texture `prefix + name` of group `group`, or no texture. */
nn::g3d::TextureRef TextureLibrary::findTexture(s32 group, const std::string& prefix, const std::string& name) {
    nn::g3d::TextureRef ref = {};
    if (!IsStartupLoaded(*this)) {
        return ref;
    }
    FindArg arg = {&group, &prefix, &name};
    nn::gfx::ResTexture* texture = find(arg, m_Entries.data(), m_Entries.data() + m_Entries.size());
    if (texture == nullptr) {
        texture = find(arg, m_MapEntries.data(), m_MapEntries.data() + m_MapEntries.size());
    }
    if (texture == nullptr) {
        texture = find(arg, m_DisposEntries.data(), m_DisposEntries.data() + m_DisposEntries.size());
    }
    if (texture != nullptr) {
        ref.descriptorSlot = texture->GetUserDescriptorSlot();
        ref.pTextureView = texture->GetTextureView();
    }
    return ref;
}

/** Whether `index` lies within `count` textures. The count itself passes too. */
bool DarknessFilter::LoadedFile::isInRange(size_t count, size_t index) { return count >= index; }

}  // namespace gfx
