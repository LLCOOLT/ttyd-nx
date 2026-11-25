// wld::res::Manager, the world's resources (0x71003f8850-0x71003f98e4), and its pool's members.

#include "wld/res/manager.h"

#include <string.h>

#include <algorithm>

namespace wld {
namespace res {

Manager::~Manager() {
    stop();
    m_Alloc.Finalize();
}

bool Manager::isLoaded() {
    for (u32 i = 0; i < CATEGORY_COUNT; i++) {
        for (Res& res : m_Lists[i]) {
            if (!res.isLoaded()) {
                return false;
            }
        }
    }
    return true;
}

void Manager::release(const ResHandle& handle) {
    Res* res = handle.operator->();
    u32 category = res->m_Category == 0 ? m_Category : res->m_Category;
    List& list = m_Lists[category];
    List::iterator it =
        std::find_if(list.begin(), list.end(), [res](Res& r) { return strcmp(res->m_Name, r.m_Name) == 0; });
    if (it == list.end()) {
        return;
    }
    if (--it->m_RefCount == 0) {
        Res* found = &*it;
        m_Lists[m_Category].erase(*found);
        found->~Res();
        m_Alloc.Free(found);
    }
}

void Manager::popCategory() {
    m_Category = m_CategoryStack.front();
    m_CategoryStack.pop_front();
}

void Manager::unloadCategory(u32 category, bool) {
    pushCategory(category);
    List& list = m_Lists[category];
    while (!list.empty()) {
        release(ResHandle(&list.front()));
    }
    popCategory();
}

void Manager::unloadCommon() {
    if (m_CommonLoaded) {
        pushCategory(8);
        unloadCategory(8, false);
        unloadCategory(3, false);
        unloadCategory(4, false);
        popCategory();
        m_CommonLoaded = false;
    }
}

}  // namespace res
}  // namespace wld

// FAKE: wld::Manager's initialisation (0x71002f179c, not written yet) constructs the pool and
// calls Pool::Initialize; until it is written, explicit instantiations emit the pool's members
// here, where main has them.
template class util::FastAllocLite<wld::res::Res, 64>;
template class util::FastAllocBase<wld::res::Res, 64, u16>;

