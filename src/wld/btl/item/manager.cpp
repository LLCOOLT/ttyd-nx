// The battle's item manager (wld::btl::item::Manager).

#include "wld/btl/item/manager.h"

#include <stdio.h>

#include <new>
#include <string>

#include "wld/btl/item/item.h"

namespace wld {
namespace btl {
namespace item {

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) Manager* g_Manager = nullptr;

inline ItemHandle::ItemHandle(Item* object) : Handle<Item>(object) {}

// Inlined into every entry: the item's members, then its link at the end of the manager's list.
inline Item::Item(Manager* manager)
    : ItemBase(reinterpret_cast<chr::Owner*>(manager), nullptr), m_Group(manager->m_Group), m_Manager(manager),
      m_StateManager(this), m_NextState(ITEM_STATE_MAIN), m_GetOnLand(false), m_Landed(false), m_EntryFrame(0.0f),
      m_EntrySpeed(0.0f), m_EntryHeight(0.0f), m_FallGroundY(0.0f), m_FirstBoundPos(math::Vec3()),
      m_BoundCount(0), m_Count(0), m_Data(nullptr), m_MoveStartPosition(math::Vec3()),
      m_MovePosition(math::Vec3()), m_MoveTargetPosition(math::Vec3()), m_JumpStep(math::Vec3()) {}

Manager::Manager(void* group) : m_Group(group), m_EntryCount(0) {
    m_ItemAlloc.Initialize(0x400, 0x20);
}

// 0x710079c068
Manager::~Manager() {
    m_ItemAlloc.Finalize();
}

// 0x710079c288
void Manager::update() {
    if (m_Stopped) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateVisibility();
    }
    drawDebugName();
    drawDebugState();
}

// 0x710079c30c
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
    // Lets go of the items being removed (slot 2 hands them to their owner).
    for (auto it = m_ChrList.begin(); it != m_ChrList.end();) {
        chr::Chr& chr = *it++;
        if (chr.m_ExistState == chr::EXIST_STATE_REMOVED || (chr.m_StatusFlags & chr::STATUS_REMOVABLE) != 0) {
            chr.attach();
        }
    }
}

// 0x710079c3ac
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(m_ChrList.iterator_to(*chr));
    Item* item = chr::DynamicCast<Item>(chr);
    item->~Item();
    m_ItemAlloc.Free(item);
}

// 0x710079c440
ItemHandle Manager::entry(f32 time, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "item%d", m_EntryCount++);
        label = std::string(buf);
    }
    item->setup(label.c_str(), id, time, 0.0f, 80.0f);
    return ItemHandle(item);
}

// 0x710079c740
ItemHandle Manager::entryBound(const char* name, const char* id, f32 time, f32 speed, f32 height) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "item%d", m_EntryCount++);
        label = std::string(buf);
    }
    item->setup(label.c_str(), id, time, speed, height);
    item->m_GetOnLand = true;
    item->m_NextState = ITEM_STATE_BOUND;
    return ItemHandle(item);
}

// 0x710079ca5c
ItemHandle Manager::entryFallGet(f32 time, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "item%d", m_EntryCount++);
        label = std::string(buf);
    }
    item->setup(label.c_str(), id, time, 0.0f, 80.0f);
    item->m_GetOnLand = true;
    item->m_NextState = ITEM_STATE_FALL;
    return ItemHandle(item);
}

// 0x710079cd6c
ItemHandle Manager::entryFall(f32 time, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "item%d", m_EntryCount++);
        label = std::string(buf);
    }
    item->setup(label.c_str(), id, time, 0.0f, 80.0f);
    item->m_NextState = ITEM_STATE_FALL;
    return ItemHandle(item);
}

}  // namespace item
}  // namespace btl
}  // namespace wld

namespace wld {
namespace chr {
// `chr` as a battle item, or null if it is something else.
// 0x710079bf30
template <>
btl::item::Item* DynamicCast<btl::item::Item>(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = btl::item::Item::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
    }
    return static_cast<btl::item::Item*>(chr);
}
}  // namespace chr
}  // namespace wld

// The manager's pool set-up, out of line here; BattleWork::init calls it (0x710079d2fc).
template void util::FastAllocBase<wld::btl::item::Item, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
// Kept (possibly original): explicit instantiation, the counterpart of the extern template in the field object unit.
template class util::FastAllocLite<wld::btl::item::Item, 0>;
