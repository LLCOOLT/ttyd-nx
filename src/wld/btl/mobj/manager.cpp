// The battle's map object manager (wld::btl::mobj::Manager).

#include "wld/btl/mobj/manager.h"

#include <stdio.h>

#include <new>
#include <string>

#include "wld/btl/mobj/mobj.h"

namespace wld {
namespace btl {
namespace mobj {

// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) Manager* g_Manager = nullptr;

inline MobjHandle::MobjHandle(Mobj* object) : Handle<Mobj>(object) {}

/** Sets the members of a new object of `manager`. */
inline Mobj::Mobj(Manager* manager)
    : MobjBase(reinterpret_cast<chr::Owner*>(manager), nullptr), m_BattleWork(manager->m_BattleWork), m_Manager(manager),
      m_StateManager(this), m_NextState(MOBJ_STATE_MAIN), m_ModelData(nullptr), m_RideRotate(math::Vec3()),
      m_RideOffset(math::Vec3()), m_MoveStart(math::Vec3()), m_MovePos(math::Vec3()),
      m_MoveTarget(math::Vec3()), m_JumpStep(math::Vec3()) {}

Manager::Manager(BattleWork* work) : m_BattleWork(work), m_EntryCount(0) {
    m_MobjAlloc.Initialize(0x200, 0x20);
}

Manager::~Manager() {
    m_MobjAlloc.Finalize();
}

void Manager::update() {
    if (m_Stopped) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.update();
    }
    drawDebugName();
    drawDebugState();
}

void Manager::updateBefore() {
    if (m_Stopped) {
        return;
    }
    if (m_ChrList.empty()) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateBefore();
    }
    for (auto it = m_ChrList.begin(); it != m_ChrList.end();) {
        chr::Chr& chr = *it++;
        if (chr.m_ExistState == chr::EXIST_STATE_REMOVED || (chr.m_StatusFlags & chr::STATUS_REMOVABLE) != 0) {
            chr.remove();
        }
    }
}

void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(m_ChrList.iterator_to(*chr));
    Mobj* mobj = chr::DynamicCast<Mobj>(chr);
    mobj->~Mobj();
    m_MobjAlloc.Free(mobj);
}

MobjHandle Manager::entry(const char* name, const char* modelId) {
    Mobj* mobj = new (m_MobjAlloc.Alloc()) Mobj(this);
    m_ChrList.push_back(*mobj);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "mobj%d", m_EntryCount++);
        label = std::string(buf);
    }
    mobj->init(label.c_str(), modelId);
    return MobjHandle(mobj);
}

}  // namespace mobj
}  // namespace btl
}  // namespace wld

/** The manager's pool set-up, out of line here; BattleWork::init calls it. */
template void util::FastAllocBase<wld::btl::mobj::Mobj, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
// Kept (possibly original): explicit instantiation, the counterpart of the extern template in the field object unit.
template class util::FastAllocLite<wld::btl::mobj::Mobj, 0>;
