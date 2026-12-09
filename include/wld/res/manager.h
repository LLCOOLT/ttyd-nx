#pragma once

// wld::res::Manager (RTTI): the world's resources, 0x118 bytes, made by wld::Manager's
// initialisation (0x71002f179c), which inlines the constructor and gives the pool 0x400 slots
// aligned to 0x20. Its code is at 0x71003f8850-0x71003f98e4 (src/wld/res/manager.cpp).
//
// Each resource sits in one of twelve lists, chosen by the current category: loading code pushes
// a category, loads, and pops it again. Which loader uses which category is not mapped yet (the
// field's common data uses 3, 4 and 8, the field script native CacheUnload 10).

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

class Manager {
public:
    static const u32 CATEGORY_COUNT = 12;

    typedef nn::util::IntrusiveList<Res, nn::util::IntrusiveListBaseNodeTraits<Res> > List;

    // FAKE: out of line in src/wld/res/manager.cpp: nothing of main outside the destructors stores the
    // pool's or the manager's vtable (wld::Manager's initialisation is not written), and a constructor
    // inlined into it would make them external, reached through the GOT by the destructors.
    Manager();
    virtual ~Manager();  // 0x71003f8850

    void start() {
        if (!m_Enabled) {
            m_Enabled = true;
        }
    }
    void stop() {
        if (m_Enabled) {
            m_Enabled = false;
        }
    }

    // Makes `category` the current one until popCategory.
    void pushCategory(u32 category) {
        m_CategoryStack.push_front(m_Category);
        m_Category = category;
    }
    void popCategory();

    // The resource `path` of the current list, with one more reference; a new T is made, loaded
    // (T::load with `args`) and added when the list has none. Instances: ResModel 0x71003ebcc4,
    // ResTexture 0x71003ebf98, ResFile 0x71003ec26c, ResElf 0x71003ec540, ResLight 0x71003ec814,
    // ResScript 0x71003e91ac, ResScript with the two script flags 0x71003f906c.
    // FAKE: noinline (docs/FAKES.md): main keeps Manager::load<T> instantiations out of line in callers (B_Title::exec, ModelSet::load, etc.) while ThinLTO inlines them.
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
    // load() with T::loadNow in place of T::load: the resource is read at once. Instance:
    // ResTexture 0x71004ac838 (emitted in ui/hud_3; name invented in its drafting).
    // FAKE: noinline (docs/FAKES.md): main keeps Manager::loadNow<T> instantiations out of line in callers while ThinLTO inlines them.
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
    // Loads the field's common resources once (0x71003f8f64).
    void loadCommon();
    // True when every resource has loaded (0x71003f8a60).
    bool isLoaded();
    // Drops the handle's reference and frees the resource with the last one (0x71003f8cd8).
    void release(const ResHandle& handle);
    // The same for the resource loaded from `path` in the current list.
    void releasePath(const char* path);
    // Releases every resource of `category` (0x71003f8dfc). The flag is passed but not read.
    void unloadCategory(u32 category, bool);
    // Frees what the common data loaded, if it is loaded (0x71003f93cc).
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
    // The common data (0x71003f8f64) is loaded.
    bool m_CommonLoaded;  // 0x110
};
static_assert(sizeof(Manager) == 0x118, "wld::res::Manager layout");

// The resources (0x7102546908).
// FAKE: hidden until wld::Manager's initialisation (0x71002f179c) defines it; data/lto_symbols.txt
// gives it a stand-in, so the destructor reaches it directly as in main.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;
// The resources as the scenes and the common loader reach them (0x71025250a0).
extern Manager* g_ResManager;

// Manager::pushCategory as the callers outside the manager have it: the stack and the current
// category are each reached through g_ResManager again.
inline void PushCategory(u32 category) {
    g_ResManager->m_CategoryStack.push_front(g_ResManager->m_Category);
    g_ResManager->m_Category = category;
}

// Releases the resource of a handle passed by value (the callers that release two resources one
// after the other give each temporary handle its own stack slot: an argument passed by value has
// no lifetime markers, so the two slots are not shared).
inline void ReleaseHandle(Manager* manager, ResHandle handle) {
    manager->release(handle);
}

}  // namespace res
}  // namespace wld
