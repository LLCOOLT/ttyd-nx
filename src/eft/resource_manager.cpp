#include "eft/manager.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "eft/sound_signal.h"
#include "eft/vfx_heap.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "nn/g3d/g3d_ResFile.h"
#include "gfx/camera.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/effect_model_obj.h"
#include "nn/g3d/g3d_AnimObj.h"
#include "nn/vfx/vfx_Emitter.h"
#include "pouch/pouch.h"

namespace eft {

/** Defined with the manager. */
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData);
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData);

// The effect resources. They are laid out after the script natives' unit, but they use this
// file's descriptor callbacks.

namespace {

/** The names of the effect data's categories (the resource files, by index). */
inline const char* GetCategoryName(const DataTable* table, s32 index) {
    return static_cast<const char* const*>(table->m_Categories)[index];
}

/** Whether the start-up textures and the effect data are there, which a resource needs to load. */
inline bool CanLoadResources() {
    gfx::TextureLibrary* library = gfx::g_Manager->m_TextureLibrary;
    if (library->m_Entries.empty()) {
        return false;
    }
    if (!std::all_of(library->m_Entries.begin(), library->m_Entries.end(),
                     [](const gfx::TextureLibrary::Entry& entry) { return entry.m_IsLoaded; })) {
        return false;
    }
    return g_Manager->m_DataTable->m_Data != nullptr;
}

/** Drops the files of a resource whose data did not come, once both are done. */
inline bool FinishLoad(Resource* resource) {
    if ((resource->m_Files[0] != nullptr && !resource->m_Files[0]->isFlag(fs::File::FLAG_READY)) ||
        (resource->m_Files[1] != nullptr && !resource->m_Files[1]->isFlag(fs::File::FLAG_READY))) {
        return false;
    }
    if (resource->m_Files[1]->getData() == nullptr) {
        resource->m_Files[1]->m_Manager->release(resource->m_Files[1]);
        resource->m_Files[1] = nullptr;
    }
    if (resource->m_Files[0]->getData() == nullptr) {
        resource->m_Files[0]->m_Manager->release(resource->m_Files[0]);
        resource->m_Files[0] = nullptr;
    }
    resource->m_IsLoaded = true;
    return true;
}

}  // namespace

/** Registers a loaded resource with the vfx system. */
inline void ResourceManager::registerResource(Resource* resource) {
    m_RegisteredResources[resource->m_Index >> 6] |= 1ull << (resource->m_Index & 63);
    if (resource->m_Files[0] != nullptr && resource->m_Files[0]->getData() != nullptr) {
        Manager* mgr = m_Manager;
        s32 index = resource->m_Index;
        mgr->m_System->EntryResource(mgr->m_Heap, resource->m_Files[0]->getData(), index, false, nullptr);
        mgr->m_System->GetResource(index)->RegisterTextureViewToDescriptorPool(RegisterTextureView, nullptr);
    }
}

/** Takes `resource` out of the effect library and the list, releases its files and deletes it. */
// FAKE: always_inline forces inlining into clear/load/updateReload/request, matching the original.
__attribute__((always_inline)) inline void ResourceManager::releaseResource(Resource* resource) {
    if (resource->m_Files[0] != nullptr && resource->m_Files[0]->getData() != nullptr) {
        Manager* mgr = m_Manager;
        s32 index = resource->m_Index;
        mgr->m_System->GetResource(index)->UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        mgr->m_System->ClearResource(mgr->m_Heap, index);
    }
    s32 index = resource->m_Index;
    m_RegisteredResources[index >> 6] &= ~(1ull << (index & 63));
    m_Resources.erase(*resource);
    if (resource->m_Files[0] != nullptr) {
        resource->m_Files[0]->m_Manager->release(resource->m_Files[0]);
    }
    if (resource->m_Files[1] != nullptr) {
        resource->m_Files[1]->m_Manager->release(resource->m_Files[1]);
    }
    delete resource;
}

/**
 * Releases the releasable resources other than `index`. False when `index` itself is loaded already; it is
 * then kept.
 */
// FAKE: always_inline forces inlining into load/request, matching the original.
__attribute__((always_inline)) inline bool ResourceManager::releaseOthers(s32 index) {
    bool result = true;
    for (ResourceList::iterator it = m_Resources.begin(); it != m_Resources.end();) {
        Resource& resource = *it++;
        if (resource.m_Index == index) {
            result = false;
            resource.m_IsReleasable = false;
            continue;
        }
        if (resource.m_IsReleasable) {
            releaseResource(&resource);
        }
    }
    return result;
}

/**
 * Removes what is made from any loaded resource and releases them all. Does nothing while some are still
 * loading.
 */
// FAKE: noinline matches orig call from eft::Manager::initialize
__attribute__((noinline)) void ResourceManager::clear() {
    if (!m_Pending.empty()) {
        return;
    }
    if (!m_Resources.empty()) {
        for (Resource& resource : m_Resources) {
            s32 index = resource.m_Index;
            for (std::unique_ptr<Category>& category : m_Manager->m_Categories) {
                category->killResource(index);
            }
            resource.m_IsReleasable = true;
        }
    }
    for (s32 i = 0; i < RESIDENT_MAX; i++) {
        m_ResidentIndices[i] = -1;
    }
    while (!m_Resources.empty()) {
        Resource& resource = m_Resources.front();
        resource.m_IsReleasable = true;
        releaseResource(&resource);
    }
}

/**
 * Once a frame: requests the start-up categories once the data is there, registers the pending resources that
 * have loaded and steps a reload.
 */
void ResourceManager::update() {
    if (!m_StartupRequested && m_Manager->m_DataTable->m_Data != nullptr) {
        load("CMN");
        load("MAR");
        load("NPC");
        load("EMY");
        m_StartupRequested = true;
    }
    for (ResourceList::iterator it = m_Pending.begin(); it != m_Pending.end();) {
        Resource& resource = *it++;
        if (resource.loadAsync()) {
            registerResource(&resource);
            m_Pending.erase(resource);
            m_Resources.push_back(resource);
        }
    }
    updateReload();
}

/**
 * Queues the category `name` for loading, unless it is pending already; a loaded one is kept, and the
 * releasable others are released (the script's eft::LoadCategory).
 */
void ResourceManager::load(const char* name) {
    const DataTable* table = m_Manager->m_DataTable;
    s32 index = -1;
    for (s32 i = 0; i < static_cast<s32>(table->m_CategoryCount); i++) {
        if (strcmp(GetCategoryName(table, i), name) == 0) {
            index = i;
            // FAKE: hides that a found index is never negative, so the `index < 0` test stays (the original
            // keeps a tbnz on it after the search).
            FAKE_VALUE(index);
            break;
        }
    }
    if (index < 0) {
        return;
    }
    for (ResourceList::iterator it = m_Pending.begin(); it != m_Pending.end();) {
        Resource& resource = *it++;
        if (resource.m_Index == index) {
            return;
        }
    }
    if (!releaseOthers(index)) {
        return;
    }
    m_Pending.push_back(*new Resource(index));
}

/** Steps the reload of the effect data and the resources. */
void ResourceManager::updateReload() {
    switch (m_ReloadState) {
    case RELOAD_START:
        m_ReloadState = RELOAD_RELEASE;
        break;
    case RELOAD_RELEASE: {
        s32 count = 0;
        for (ResourceList::iterator it = m_Resources.begin(); it != m_Resources.end(); ++it) {
            count++;
        }
        m_ReloadCount = count;
        s32* indices = new s32[count]();
        s32* old = m_ReloadIndices;
        m_ReloadIndices = indices;
        delete[] old;
        s32 i = 0;
        for (ResourceList::iterator it = m_Resources.begin(); it != m_Resources.end();) {
            Resource& resource = *it++;
            m_ReloadIndices[i++] = resource.m_Index;
            releaseResource(&resource);
        }
        m_Resources.clear();
        m_ReloadState++;
        break;
    }
    case RELOAD_DATA: {
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return;
        }
        DataTable* table = m_Manager->m_DataTable;
        fs::g_Manager->release(table->m_File);
        table->m_File = nullptr;
        table->m_File = fs::g_Manager->openNow<fs::ElfFile>("contents:/data/data_effect.elf", &fs::g_Memory);
        table->m_Data = nullptr;
        table->load();
        for (s32 i = 0; i < m_ReloadCount; i++) {
            m_Pending.push_back(*new Resource(m_ReloadIndices[i]));
        }
        s32* old = m_ReloadIndices;
        m_ReloadIndices = nullptr;
        delete[] old;
        m_ReloadCount = 0;
        m_ReloadState++;
        break;
    }
    case RELOAD_WAIT:
        if (!m_Pending.empty()) {
            return;
        }
        m_ReloadState = RELOAD_NONE;
        break;
    default:
        break;
    }
}

/** Makes resource `index` loaded and kept, and releases the releasable others. */
void ResourceManager::request(s32 index) {
    for (ResourceList::iterator it = m_Pending.begin(); it != m_Pending.end();) {
        Resource& resource = *it++;
        if (resource.m_Index == index) {
            return;
        }
    }
    if (!releaseOthers(index)) {
        return;
    }
    Resource* resource = new Resource(index);
    if (!resource->loadNow()) {
        return;
    }
    registerResource(resource);
    m_Resources.insert(m_Resources.end(), *resource);
    for (s32 i = 0; i < RESIDENT_MAX; i++) {
        if (m_ResidentIndices[i] < 0) {
            m_ResidentIndices[i] = index;
            return;
        }
    }
}

/** Removes all effects and starts to load the resources anew. */
// FAKE: noinline: the original calls it out of line from A_Boot::exec, its only caller.
__attribute__((noinline)) void ResourceManager::loadStartup() {
    if (!m_Pending.empty() || m_ReloadState != RELOAD_NONE) {
        return;
    }
    for (std::unique_ptr<Category>& category : m_Manager->m_Categories) {
        category->clear();
    }
    m_ReloadState = RELOAD_START;
}

/**
 * The file of the first needed resource that has a model called `data->m_ModelName`, or null (also when a
 * needed resource is about to be released).
 */
fs::File* ResourceManager::findModelFile(const EffectData* data) {
    for (Resource& resource : m_Resources) {
        if (!data->needsResource(resource.m_Index)) {
            continue;
        }
        if (resource.m_IsReleasable) {
            return nullptr;
        }
        nn::g3d::ResFile* file = nn::g3d::ResFile::ResCast(resource.m_Files[1]->getData());
        const nn::g3d::ResDic* models = file->GetModelDic();
        if (models != nullptr && models->FindIndex(data->m_ModelName) != -1 &&
            file->GetModelArray() != nullptr) {
            return resource.m_Files[1];
        }
    }
    return nullptr;
}

/**
 * Opens the particle file (.ptcl) and the model file (.bfres) of the resource once the start-up textures and
 * the effect data are there, then waits for both; true once they are loaded (a file whose data did not come
 * is dropped). loadAsync queues the files for the loading thread, loadNow reads them on the calling thread.
 */
bool Resource::loadAsync() {
    if (m_IsLoaded || !CanLoadResources()) {
        return false;
    }
    if (!m_IsOpened) {
        char path[0x80];
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.ptcl",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[0] = fs::g_Manager->open<fs::GfxFile>(path, &fs::g_Memory);
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.bfres",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[1] = fs::g_Manager->open<fs::ResFile>(path, &fs::g_Memory);
        m_IsOpened = true;
    }
    return FinishLoad(this);
}

/**
 * Loads the category's particle and model files at once, without waiting for the file threads. False when
 * they are loaded already or can't be now.
 */
bool Resource::loadNow() {
    if (m_IsLoaded || !CanLoadResources()) {
        return false;
    }
    if (!m_IsOpened) {
        char path[0x80];
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.ptcl",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[0] = fs::g_Manager->openNow<fs::GfxFile>(path, &fs::g_Memory);
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.bfres",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[1] = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
        m_IsOpened = true;
    }
    return FinishLoad(this);
}

}  // namespace eft
