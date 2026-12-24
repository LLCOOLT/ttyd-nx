#pragma once

// The effect resource files the manager has loaded (the object at eft::Manager + 0x70). The class has no
// RTTI; its name and member names are invented.

#include "mem/manager.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace fs {
class File;
}

namespace eft {

class Manager;
struct EffectData;

/** One loaded resource file (by index in the effect data). */
struct Resource : public nn::util::IntrusiveListBaseNode<Resource> {
    /** A pending resource (on its own until it is linked into a list). */
    explicit Resource(s32 index) : m_Index(index), m_Files{nullptr, nullptr} {
        m_IsLoaded = false;
        m_IsReleasable = false;
        m_IsOpened = false;
    }
    // FAKE: the global operator new written out as one of the class (see eft::Emitter::operator new).
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

    /**
     * Opens the particle file (.ptcl) and the model file (.bfres) of the resource once the start-up textures
     * and the effect data are there, then waits for both; true once they are loaded (a file whose data did
     * not come is dropped). loadAsync queues the files for the loading thread, loadNow reads them on the
     * calling thread.
     */
    bool loadAsync();
    bool loadNow();

    s32 m_Index;          // 0x10
    u8 pad_14[0x18 - 0x14];
    // The particle file (.ptcl; a fs::GfxFile) and the model file (.bfres; a fs::ResFile).
    fs::File* m_Files[2];  // 0x18
    bool m_IsLoaded;      // 0x28
    // Set once no effect needs the file; the next request releases it.
    bool m_IsReleasable;  // 0x29
    bool m_IsOpened;      // 0x2a: the files are open
};
static_assert(sizeof(Resource) == 0x30, "Resource layout");
static_assert(offsetof(Resource, m_Index) == 0x10, "Resource layout");
static_assert(offsetof(Resource, m_IsOpened) == 0x2a, "Resource layout");

typedef nn::util::IntrusiveList<Resource, nn::util::IntrusiveListBaseNodeTraits<Resource> >
    ResourceList;

/** Loads and releases the resource files of the effects, one pair of files per category of the effect data. */
class ResourceManager {
public:
    /** Makes resource `index` loaded and kept, and releases the releasable others. */
    void request(s32 index);
    /** Destroys all effects and loads the effect data and the loaded resources anew. */
    void loadStartup();

    /** The loaded resource `index`, or null. */
    Resource* find(s32 index) {
        for (Resource& resource : m_Resources) {
            if (resource.m_Index == index) {
                return &resource;
            }
        }
        return nullptr;
    }

    /**
     * The file of the first needed resource that has a model called `data->m_ModelName`, or null (also when a
     * needed resource is about to be released).
     */
    fs::File* findModelFile(const EffectData* data);

    static const s32 RESIDENT_MAX = 64;

    /** A manager with nothing loaded. */
    explicit ResourceManager(Manager* manager)
        : m_Manager(manager), m_RegisteredResources{}, m_StartupRequested(false),
          m_ReloadState(RELOAD_NONE), m_ReloadCount(0), m_ReloadIndices(nullptr) {
        for (s32 i = 0; i < RESIDENT_MAX; i++) {
            m_ResidentIndices[i] = -1;
        }
    }
    ~ResourceManager() {
        clear();
        s32* indices = m_ReloadIndices;
        m_ReloadIndices = nullptr;
        delete[] indices;
    }

    /** Releases every loaded resource once nothing is pending, after killing what uses each. */
    void clear();
    /**
     * Once a frame: requests the start-up categories once the data is there, registers the pending resources
     * that have loaded and steps a reload.
     */
    void update();
    /**
     * Queues the category `name` for loading, unless it is pending already; a loaded one is kept, and the
     * releasable others are released (the script's eft::LoadCategory).
     */
    void load(const char* name);
    /** Steps the reload of the effect data and the resources. */
    void updateReload();

    /** Registers a loaded resource with the vfx system. */
    void registerResource(Resource* resource);
    /** Unregisters a resource from the vfx system, unlinks it, releases its files and frees it. */
    void releaseResource(Resource* resource);
    /**
     * Releases the releasable resources; false (and nothing more to do) once resource `index` is found
     * loaded, which is kept then.
     */
    bool releaseOthers(s32 index);

    /** The steps of a reload (m_ReloadState): loadStartup starts it. */
    enum ReloadState {
        RELOAD_NONE = 0,
        RELOAD_START = 1,
        RELOAD_RELEASE = 2,   // note the loaded resources and release them
        RELOAD_DATA = 3,      // reopen the effect data, then request the noted resources
        RELOAD_WAIT = 4,      // until nothing is pending
    };

    Manager* m_Manager;          // 0x00
    ResourceList m_Resources;    // 0x08: loaded
    ResourceList m_Pending;      // 0x18: requested, still loading
    // The vfx resources registered with the system, one bit per resource id (the bits of
    // EffectData::m_Resources an effect emitter picks its resource id from).
    u64 m_RegisteredResources[4];  // 0x28
    // The resources request loaded at once, -1 for a free slot.
    s32 m_ResidentIndices[RESIDENT_MAX];  // 0x48
    bool m_StartupRequested;  // 0x148: the start-up categories (CMN, MAR, NPC, EMY) are requested
    u8 pad_149[0x14c - 0x149];
    s32 m_ReloadState;        // 0x14c: a ReloadState
    u64 m_ReloadCount;        // 0x150: the resources noted for a reload
    s32* m_ReloadIndices;     // 0x158
};
static_assert(sizeof(ResourceManager) == 0x160, "ResourceManager layout");
static_assert(offsetof(ResourceManager, m_ReloadIndices) == 0x158, "ResourceManager layout");

}  // namespace eft
