#pragma once

// wld::res::Manager: the world's resources, made by wld::Manager::initialize. Each resource sits in one of
// twelve lists, chosen by the current category: loading code pushes a category, loads, and pops it again. So
// everything of one category can be let go at once.

#include <string.h>

#include <algorithm>
#include <list>
#include <new>

#include "collision/fast_alloc.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

/**
 * The categories in use: the lists of Manager::m_Lists, each released as a whole with unloadCategory. The names
 * are invented. Nothing is loaded into 2, 7 and 11.
 */
enum Category : u32 {
    // The manager's category before anything is pushed.
    RES_CATEGORY_NONE = 0,
    // What a battle loads; released when it ends.
    RES_CATEGORY_BATTLE = 1,
    // The common data (Manager::loadCommon): data modules, then scripts.
    RES_CATEGORY_COMMON_DATA = 3,
    RES_CATEGORY_COMMON_SCRIPT = 4,
    // The map's resources, or those of a top-level scene without a map (scene::RES_CATEGORY_SCENE).
    RES_CATEGORY_MAP = 5,
    // The map's scripts (wld::fld::Manager::loadScripts).
    RES_CATEGORY_MAP_SCRIPT = 6,
    // The resource groups loaded by name (wld::btl::data::LoadResources) and the title's script.
    RES_CATEGORY_COMMON = 8,
    // The world's data modules (wld::Manager::loadData).
    RES_CATEGORY_WORLD_DATA = 9,
    // The data of maps loaded ahead of use (wld::fld::Manager::cacheLoad).
    RES_CATEGORY_MAP_CACHE = 10,
};

/** Loads the world's resources and lets go of them. Loading a path twice gives the same resource. */
class Manager {
public:
    static const u32 CATEGORY_COUNT = 12;

    typedef nn::util::IntrusiveList<Res, nn::util::IntrusiveListBaseNodeTraits<Res> > List;

    /** Empty lists; the owner still has to give m_Alloc its memory. */
    // FAKE: defined in src/wld/res/manager.cpp, not here, because the game has its code there.
    Manager();
    /** Stops, and frees the memory of the resources. */
    virtual ~Manager();

    /** Notes that the world has started. */
    void start() {
        if (!m_Enabled) {
            m_Enabled = true;
        }
    }
    /** Notes that the world has shut down. */
    void stop() {
        if (m_Enabled) {
            m_Enabled = false;
        }
    }

    /** Makes `category` the current one until popCategory. */
    void pushCategory(u32 category) {
        m_CategoryStack.push_front(m_Category);
        m_Category = category;
    }
    /** Makes the category that was current before the last pushCategory the current one again. */
    void popCategory();

    /**
     * The resource `path` of the current list, with one more reference; a new T is made, loaded (T::load with
     * `args`) and added when the list has none.
     */
    // FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
    template <class T, class... Args>
    __attribute__((noinline)) ResHandle load(const char* path, Args&&... args) {
        List& list = m_Lists[m_Category];
        List::iterator it =
            std::find_if(list.begin(), list.end(), [path](Res& r) { return strcmp(path, r.m_Name) == 0; });
        if (it != list.end()) {
            it->m_RefCount++;
            return ResHandle(&*it, util::Handle<Res>::DeferredTag{});
        }
        T* res = new (m_Alloc.Alloc()) T;
        res->load(path, static_cast<Args&&>(args)...);
        res->m_RefCount++;
        res->m_Category = m_Category;
        m_Lists[m_Category].push_back(*res);
        return ResHandle(res);
    }
    /** The same with T::loadNow in place of T::load: the file is read before it returns. */
    // FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
    template <class T, class... Args>
    __attribute__((noinline)) ResHandle loadNow(const char* path, Args&&... args) {
        List& list = m_Lists[m_Category];
        List::iterator it =
            std::find_if(list.begin(), list.end(), [path](Res& r) { return strcmp(path, r.m_Name) == 0; });
        if (it != list.end()) {
            it->m_RefCount++;
            return ResHandle(&*it, util::Handle<Res>::DeferredTag{});
        }
        T* res = new (m_Alloc.Alloc()) T;
        res->loadNow(path, static_cast<Args&&>(args)...);
        res->m_RefCount++;
        res->m_Category = m_Category;
        m_Lists[m_Category].push_back(*res);
        return ResHandle(res);
    }
    /** Loads the field's common resources once. */
    void loadCommon();
    /** True when every resource has loaded. */
    bool isLoaded();
    /** Drops the handle's reference and frees the resource with the last one. */
    void release(const ResHandle& handle);
    /** Drops one use of the resource loaded from `path` in the current list, and frees it with the last one. */
    void releasePath(const char* path);
    /** Releases every resource of `category`. The flag is passed but not read. */
    void unloadCategory(u32 category, bool);
    /** Frees what the common data loaded, if it is loaded. */
    void unloadCommon();

    List m_Lists[CATEGORY_COUNT];  // 0x08
    // Set once the world has started, cleared when it shuts down.
    bool m_Enabled;  // 0xc8
    // The list that loading adds to.
    u32 m_Category;  // 0xcc
    // The categories pushCategory replaced, the latest first.
    std::list<u32> m_CategoryStack;  // 0xd0
    // The memory of the resources.
    util::FastAllocLite<Res, 64> m_Alloc;  // 0xe8
    // The common data is loaded.
    bool m_CommonLoaded;  // 0x110
};
static_assert(sizeof(Manager) == 0x118, "wld::res::Manager layout");

// Two pointers to the one manager: wld::Manager deletes it through the first, everything else uses the second.
// Kept (possibly original): hidden visibility, as the game's code reaches the first one directly.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;
extern Manager* g_ResManager;

/** Manager::pushCategory of the one manager. */
inline void PushCategory(u32 category) {
    g_ResManager->m_CategoryStack.push_front(g_ResManager->m_Category);
    g_ResManager->m_Category = category;
}

/** Releases the resource of `handle`. */
// Kept (possibly original): the handle is passed by value, which gives each call's handle its own place on the
// stack, as in the game.
inline void ReleaseHandle(Manager* manager, ResHandle handle) {
    manager->release(handle);
}

}  // namespace res
}  // namespace wld
