// The battle's item manager (wld::btl::item::Manager).

#include "wld/btl/item/manager.h"

#include <stdio.h>

#include <new>
#include <string>

#include "wld/btl/item/item.h"

namespace wld {
namespace btl {
namespace item {

__attribute__((visibility("hidden"))) Manager* g_Manager = nullptr;

// Inlined into every entry: the item's members, then its link at the end of the manager's list.
inline Item::Item(Manager* manager) : Chr(reinterpret_cast<chr::Owner*>(manager), nullptr), m_StateManager(this) {
    m_Group = manager->m_Group;
    m_Manager = manager;
    m_GetOnLand = false;
    m_Landed = false;
    m_NextState = ITEM_STATE_MAIN;
    m_EntryFrame = 0.0f;
    m_EntryHeight = 0.0f;
    m_FirstBoundPos = math::Vec3::Zero();
    m_BoundCount = 0;
    m_Data = nullptr;
    m_MoveStartPosition = math::Vec3::Zero();
    m_MovePosition = math::Vec3::Zero();
    // TODO: the words at 0xff0-0xff8 and 0x1030-0x1038 are cleared too (not mapped).
}

namespace {

// The item's name: `name`, or "item<n>" from the manager's count for null.
inline std::string MakeName(Manager* manager, const char* name) {
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        char buf[16];
        sprintf(buf, "item%d", manager->m_EntryCount++);
        label = buf;
    }
    return label;
}

}  // namespace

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
    std::string label = MakeName(this, name);
    item->setup(time, 0.0f, 100.0f, label.c_str(), id);
    return ItemHandle(item);
}

// 0x710079c740
ItemHandle Manager::entryBound(f32 time, f32 speed, f32 height, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    std::string label = MakeName(this, name);
    item->setup(time, speed, height, label.c_str(), id);
    item->m_GetOnLand = true;
    item->m_NextState = ITEM_STATE_BOUND;
    return ItemHandle(item);
}

// 0x710079ca5c
ItemHandle Manager::entryFallGet(f32 time, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    std::string label = MakeName(this, name);
    item->setup(time, 0.0f, 100.0f, label.c_str(), id);
    item->m_GetOnLand = true;
    item->m_NextState = ITEM_STATE_FALL;
    return ItemHandle(item);
}

// 0x710079cd6c
ItemHandle Manager::entryFall(f32 time, const char* name, const char* id) {
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    m_ChrList.push_back(*item);
    std::string label = MakeName(this, name);
    item->setup(time, 0.0f, 100.0f, label.c_str(), id);
    item->m_NextState = ITEM_STATE_FALL;
    return ItemHandle(item);
}

}  // namespace item
}  // namespace btl
}  // namespace wld

namespace wld {
namespace chr {
// 0x710079bf30
template <>
btl::item::Item* DynamicCast<btl::item::Item>(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = btl::item::Item::GetStaticType();
    for (; type != nullptr; type = type->m_Parent) {
        if (type == target) {
            return static_cast<btl::item::Item*>(chr);
        }
    }
    return nullptr;
}
}  // namespace chr
}  // namespace wld

// The manager's pool set-up, out of line here; BattleWork::init calls it (0x710079d2fc).
template void util::FastAllocBase<wld::btl::item::Item, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
